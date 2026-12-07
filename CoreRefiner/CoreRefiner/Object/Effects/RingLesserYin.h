#pragma once
#include "EffectBase.h"
#include "EnemyBase.h"
#include "Ring_Shape.h"
#include "Ember.h"
#include "Fireball.h"
#include "ObjectCodex.h"
#include "Channels.h"
#include "RenderGraph.h"

#include <memory>
#include <vector>

// 少阴的特效 1。外圈黑、内圈白，带波浪。从脚下扩开再淡出。
// 外沿还在变大时，碰上有阴标记的敌人就清掉标记并放出特效 2。
// 环自己播完，并且这一轮火焰都到达后，在汇合点交出火球。环自己不扣血。
class RingLesserYin : public EffectBase
{
public:
	// gfx 和 rg 用来造环，也用来从池里取火焰。
	RingLesserYin(Graphics& gfx, Rgph::RenderGraph& rg)
		:
		EffectBase(effect_Ring_LesserYin),
		gfx_(gfx),
		rg_(rg)
	{
		ring_ = std::make_unique<Ring_Shape>(gfx);
		ring_->LinkTechniques(rg);
		// 内圈白，外圈黑。两边都有颜色。播放淡出写在整体透明度上。
		ring_->SetInnerColor({ 1.0f, 1.0f, 1.0f, 1.0f });
		ring_->SetOuterColor({ 0.0f, 0.0f, 0.0f, 1.0f });
		ring_->SetInnerWave(true);
		ring_->SetOuterWave(true);
		ring_->SetAmplitude(kAmplitude_);
	}

	// 不从这里开始播。调用方用 Play。
	void SpawnAt(XMFLOAT3 pos, bool flip) override
	{
		(void)pos;
		(void)flip;
	}

	// target 是这一轮要记住的受击敌人。radius 是要扩到的水平半径。damageRate 是结算时的倍率，这一步先存着。
	// 圆心取播放当时目标的脚下，之后不跟着他走。
	void Play(EnemyBase* target, float radius, float damageRate)
	{
		target_ = target;
		damageRate_ = damageRate;
		targetRadius_ = radius > 0.0f ? radius : 0.0f;
		age_ = 0.0f;
		outer_ = 0.0f;
		origin_ = { 0.0f, 0.0f, 0.0f };
		playing_ = false;
		if (target_ == nullptr || targetRadius_ <= 0.0f)
		{
			RequestDisable();
			return;
		}
		origin_ = target_->GetWorldPosition();
		lastSeen_ = origin_;
		gather_ = origin_;
		absorbed_ = 0;
		arrivedEmbers_ = 0;
		fired_ = false;
		touched_.clear();
		embers_.clear();
		SetPosition(origin_);
		playing_ = true;
	}

	// 出池时停掉上一轮，并忘掉旧目标。避免刚拿出来还没 Play 就按旧数据扩。
	void OnEnable(void) override
	{
		playing_ = false;
		age_ = 0.0f;
		outer_ = 0.0f;
		target_ = nullptr;
		damageRate_ = 0.0f;
		targetRadius_ = 0.0f;
		origin_ = { 0.0f, 0.0f, 0.0f };
		lastSeen_ = { 0.0f, 0.0f, 0.0f };
		gather_ = { 0.0f, 0.0f, 0.0f };
		absorbed_ = 0;
		arrivedEmbers_ = 0;
		fired_ = false;
		touched_.clear();
		embers_.clear();
	}

	// 不走角色碰撞。检测写在 Sweep_ 里。
	void OnCollide(CharacterBase* other) override
	{
		(void)other;
	}

	// 播放中推进半径。外沿还在变大时才检测。目标死了也继续扩，火焰改飞死亡位置。
	// 画面停了之后仍盯着汇合点，直到火焰到齐并交出火球。
	void Update(float dt) override
	{
		if (playing_)
		{
			const float prevOuter = outer_;
			age_ += dt;
			outer_ = OuterAt_(age_);
			if (age_ <= kExpandSeconds_ && outer_ > prevOuter)
			{
				Sweep_();
			}
			if (age_ >= kExpandSeconds_ + kFadeSeconds_)
			{
				playing_ = false;
			}
		}
		WatchTarget_();
		NoteArrivals_();
		if (!playing_ && EmbersSettled_() && (absorbed_ <= 0 || TrySpawnFireball_()))
		{
			RequestDisable();
		}
		ObjectBase::Update(dt);
	}

	// 还在播放就把环交出去画。
	void Submit(void) override
	{
		if (playing_ && ApplyRing_() && ring_ != nullptr)
		{
			ring_->Submit(Chan::main | Chan::shadow);
		}
		ObjectBase::Submit();
	}

private:
	// 目标还在就记下他现在的位置。关掉或死亡就停在最后这个点，并忘掉指针。环继续扩。
	void WatchTarget_()
	{
		if (target_ == nullptr)
		{
			return;
		}
		if (target_->IsActive() && !target_->GetIsDeath())
		{
			lastSeen_ = target_->GetWorldPosition();
			gather_ = lastSeen_;
			return;
		}
		if (target_->IsActive())
		{
			gather_ = target_->GetWorldPosition();
			lastSeen_ = gather_;
		}
		else
		{
			gather_ = lastSeen_;
		}
		target_ = nullptr;
	}

	// 外沿还在变大时，扫进当前半径的敌人。含圆心上的目标。淡出后不再扫。
	void Sweep_()
	{
		for (Object_Type_Tag tag : kCharacterTags)
		{
			for (EnemyBase* enemy : ObjectCodex::FindActiveObjectsByTag<EnemyBase>(tag))
			{
				if (enemy == nullptr || !enemy->IsActive() || enemy->GetIsDeath())
				{
					continue;
				}
				const XMFLOAT3 pos = enemy->GetWorldPosition();
				const float dx = pos.x - origin_.x;
				const float dz = pos.z - origin_.z;
				if (dx * dx + dz * dz <= outer_ * outer_)
				{
					TrySpawnEmber_(*enemy);
				}
			}
		}
	}

	// 有阴标记，而且这一轮还没为他放过火焰，就清掉阴标记并放出特效 2。
	void TrySpawnEmber_(EnemyBase& enemy)
	{
		if (Already_(enemy))
		{
			return;
		}
		const int marks = enemy.Marks().Get(AttackMark::Yin);
		if (marks <= 0)
		{
			return;
		}
		Ember* ember = ObjectCodex::SpawnPooled<Ember>(effect_Ember, gfx_, rg_);
		if (ember == nullptr)
		{
			return;
		}
		enemy.Marks().Trigger(AttackMark::Yin, marks);
		absorbed_ += marks;
		touched_.push_back(&enemy);
		const XMFLOAT3 from = enemy.GetWorldPosition();
		if (target_ != nullptr)
		{
			ember->FlyTo(from, target_, kFlySeconds_);
		}
		else
		{
			ember->FlyToPoint(from, gather_, kFlySeconds_);
		}
		if (ember->HasArrived())
		{
			++arrivedEmbers_;
			return;
		}
		ObjectCodex::Handoff(effect_Ember, ember);
		embers_.push_back(ember);
	}

	// 已经飞到或已经关掉的火焰记一笔，然后丢掉指针，避免池子复用后认错。
	void NoteArrivals_()
	{
		for (Ember*& ember : embers_)
		{
			if (ember == nullptr)
			{
				continue;
			}
			if (ember->HasArrived() || !ember->IsActive())
			{
				++arrivedEmbers_;
				ember = nullptr;
			}
		}
	}

	// 从环心取出火球，让它沿弧线飞向汇合点。标记数和倍率一起交给它。池里没有就返回 false，下一帧再试。
	bool TrySpawnFireball_()
	{
		if (fired_ || absorbed_ <= 0)
		{
			return fired_;
		}
		Fireball* fireball = ObjectCodex::SpawnPooled<Fireball>(attack_Fireball, gfx_, rg_);
		if (fireball == nullptr)
		{
			return false;
		}
		fireball->Play(origin_, gather_, absorbed_, damageRate_);
		ObjectCodex::Handoff(attack_Fireball, fireball);
		fired_ = true;
		return true;
	}

	// 名单里的火焰都已经记下到达。空名单也算齐。
	bool EmbersSettled_() const
	{
		for (Ember* ember : embers_)
		{
			if (ember != nullptr)
			{
				return false;
			}
		}
		return true;
	}

	// 这一轮是否已经为这个敌人放过火焰。
	bool Already_(const EnemyBase& enemy) const
	{
		for (EnemyBase* seen : touched_)
		{
			if (seen == &enemy)
			{
				return true;
			}
		}
		return false;
	}

	// age 对应的外沿世界半径。淡出阶段停在目标半径。
	float OuterAt_(float age) const
	{
		if (age <= 0.0f || targetRadius_ <= 0.0f)
		{
			return 0.0f;
		}
		if (age < kExpandSeconds_)
		{
			return targetRadius_ * (age / kExpandSeconds_);
		}
		return targetRadius_;
	}

	// 按年龄写下环的位置、缩放和播放透明度。还在播放返回 true。
	bool ApplyRing_()
	{
		if (ring_ == nullptr || age_ <= 0.0f)
		{
			return false;
		}
		float opacity = 0.0f;
		if (age_ < kExpandSeconds_)
		{
			opacity = 1.0f;
		}
		else if (age_ < kExpandSeconds_ + kFadeSeconds_)
		{
			const float fade = (age_ - kExpandSeconds_) / kFadeSeconds_;
			opacity = 1.0f - fade;
		}
		else
		{
			return false;
		}
		ring_->SetPosition(origin_);
		ring_->SetScale({ outer_, outer_, outer_ });
		ring_->SetOpacity(opacity);
		return true;
	}

	// 这一只环。内圈白、外圈黑写在构造里。
	std::unique_ptr<Ring_Shape> ring_;
	// 正在播这一轮。出池或播完都会清掉。
	bool playing_{ false };
	// 从 Play 起算的秒数。
	float age_{ 0.0f };
	// 这一帧外沿的世界半径。
	float outer_{ 0.0f };
	// 这次要扩到的世界半径。
	float targetRadius_{ 0.0f };
	// 播放当时目标脚下的圆心。之后不跟着目标移动。
	XMFLOAT3 origin_{ 0.0f, 0.0f, 0.0f };
	// 这一轮记住的受击敌人。关掉或死亡后变成空，汇合点留在 gather_。
	EnemyBase* target_{ nullptr };
	// 目标还活着时每帧抄下的位置。他被关掉后，汇合点用这个。
	XMFLOAT3 lastSeen_{ 0.0f, 0.0f, 0.0f };
	// 火焰要飞去的点。目标活着时是他的位置，死了就是最后记下的位置。
	XMFLOAT3 gather_{ 0.0f, 0.0f, 0.0f };
	// 这一轮吸到的阴标记个数。交给火球当持有标记。环自己不扣血。
	int absorbed_{ 0 };
	// 已经飞到并消失的火焰颗数。对象可以回池，这个数还在。
	int arrivedEmbers_{ 0 };
	// 这一轮的火球是否已经交出。到齐后只交一次。
	bool fired_{ false };
	// 交给火球的额外伤害倍率。环自己不扣血。
	float damageRate_{ 0.0f };
	// 这一轮已经放过火焰的敌人。同一只只放一次。
	std::vector<EnemyBase*> touched_;
	// 这一轮放出的火焰。下一步等它们到齐。
	std::vector<Ember*> embers_;
	// 造环和取火焰用。
	Graphics& gfx_;
	Rgph::RenderGraph& rg_;

	// 从 0 扩到目标半径用的秒数。
	static constexpr float kExpandSeconds_{ 0.35f };
	// 扩完之后淡出用的秒数。淡出时外沿不动。
	static constexpr float kFadeSeconds_{ 0.25f };
	// 波浪起伏的幅度。和阳环相同。
	static constexpr float kAmplitude_{ 0.5f };
	// 特效 2 从敌人飞到汇合点用的秒数。近处也只飞这么久。重合时直接算到达。
	static constexpr float kFlySeconds_{ 0.25f };
};
