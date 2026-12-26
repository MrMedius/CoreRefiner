#pragma once
#include "EffectBase.h"
#include "EnemyBase.h"
#include "Flame_Shape.h"
#include "Framework/Helpers/Mathematics/ViewMath.h"
#include "Light/LightSourceCodex.h"
#include "ObjectCodex.h"
#include "Pillar.h"
#include "RenderGraph.h"
#include "Vortex.h"

#include <memory>
#include <optional>
#include <vector>

// 太阳的控制对象。自己不画。一开始放漩涡，并带着特效 2。
// 白火焰生出来就是大头朝上，蓄力时变大。漩涡收完后直接朝上加速飞出。
// 飞满一段高度后记下屏幕内的敌人。还在的人头顶落光柱，柱底落到时才扣血。
class Solar : public EffectBase
{
public:
	Solar(Graphics& gfx, Rgph::RenderGraph& rg)
		:
		EffectBase(effect_Solar),
		gfx_(gfx),
		rg_(rg)
	{
		// 不写两张深度图。颜色通道加法混合，火舌自己发亮。点光源仍由下面借。
		flame_ = std::make_unique<Flame_Shape>(gfx, false, true);
		flame_->LinkTechniques(rg);
		// 外侧和内侧都是白的。速度朝上，大头在上。
		flame_->SetBodyColor({ 1.0f, 1.0f, 1.0f, 0.75f });
		flame_->SetCoreColor({ 1.0f, 1.0f, 1.0f, 1.0f });
		flame_->SetMotion(origin_, { 0.0f, kSpeed0_, 0.0f });
		flame_->SetSize(kFlame0_);
	}

	// 不从这里开始。调用方用 Play。
	void SpawnAt(XMFLOAT3 pos, bool flip) override
	{
		(void)pos;
		(void)flip;
	}

	// origin 是漩涡中心，也是命中目标的位置。damage 先存着，特效 3 播放时才扣。
	// 调用时放出漩涡，白火焰从很小开始。
	void Play(XMFLOAT3 origin, float damage)
	{
		origin_ = origin;
		flamePos_ = origin_;
		SetPosition(origin_);
		damage_ = damage;
		targets_.clear();
		strikes_.clear();
		recorded_ = false;
		flying_ = false;
		playing_ = true;
		flySpeed_ = kSpeed0_;
		vortex_ = nullptr;
		ReleaseLight_();
		light_ = LightSourceCodex::Get().Points().Acquire();
		SpawnVortex_();
		PushFlame_(kFlame0_, { 0.0f, kSpeed0_, 0.0f });
	}

	// 为真时漩涡还在收，或白火焰还在往上飞。
	bool IsPlaying() const noexcept { return playing_; }
	// 为真时朝上已经飞满高度，targets_ 里是当时屏幕内的敌人。
	bool HasRecorded() const noexcept { return recorded_; }

	// 取出时清掉上一轮的漩涡、火焰和名单。
	void OnEnable(void) override
	{
		ReleaseLight_();
		playing_ = false;
		flying_ = false;
		recorded_ = false;
		flySpeed_ = kSpeed0_;
		damage_ = 0.0f;
		vortex_ = nullptr;
		targets_.clear();
		strikes_.clear();
	}

	// 这个对象不挡碰撞。
	void OnCollide(CharacterBase* other) override
	{
		(void)other;
	}

	// 关掉时归还白火焰借的灯。光柱还在收尾时，灯已经在记下目标时还过。
	void Deactivate() override
	{
		ReleaseLight_();
		EffectBase::Deactivate();
	}

	// 蓄力时火头停在原地、大头朝上并变大。漩涡收完后朝上飞，飞满记下敌人。之后等光柱落地再扣血。
	void Update(float dt) override
	{
		if (playing_ && vortex_ == nullptr)
		{
			SpawnVortex_();
		}
		ObjectBase::Update(dt);
		if (recorded_)
		{
			StrikeLanded_();
			return;
		}
		if (!playing_)
		{
			return;
		}
		if (!flying_)
		{
			const float progress = vortex_ != nullptr ? vortex_->Progress() : 0.0f;
			const float size = kFlame0_ + (kFlame1_ - kFlame0_) * progress;
			flamePos_ = origin_;
			PushFlame_(size, { 0.0f, kSpeed0_, 0.0f });
			if (vortex_ != nullptr && vortex_->IsFinished())
			{
				flying_ = true;
				flySpeed_ = kSpeed0_;
			}
		}
		if (flying_)
		{
			flySpeed_ += kAccel_ * dt;
			flamePos_.y += flySpeed_ * dt;
			PushFlame_(kFlame1_, { 0.0f, flySpeed_, 0.0f });
			if (flamePos_.y - origin_.y >= kExitHeight_)
			{
				RecordTargets_();
			}
		}
	}

	// 漩涡挂在自己下面，由基类提交。白火焰进主通道和阴影通道。飞出画面后不再画。
	void Submit(void) override
	{
		if (playing_ && flame_ != nullptr)
		{
			flame_->Submit(Chan::main | Chan::shadow);
		}
		ObjectBase::Submit();
	}

private:
	// 在 origin_ 取出一颗漩涡，挂到自己身上。由这次更新带着它走。池里没有就再造。
	void SpawnVortex_()
	{
		if (vortex_ != nullptr)
		{
			return;
		}
		Vortex* vortex = ObjectCodex::SpawnPooled<Vortex>(effect_Vortex, gfx_, rg_);
		if (vortex == nullptr)
		{
			return;
		}
		vortex->Play(origin_);
		vortex->SetParent(this);
		vortex_ = vortex;
	}

	// size 是这一帧的火团尺度。velocity 朝上时，火舌留在火头下面，所以大头在上。
	void PushFlame_(float size, DirectX::XMFLOAT3 velocity) noexcept
	{
		if (flame_ == nullptr)
		{
			return;
		}
		flame_->SetMotion(flamePos_, velocity);
		flame_->SetSize(size);
		SyncLight_(size);
	}

	// 白火焰这一帧的位置和尺度写到借来的灯上。没借到就跳过，火焰照常画。
	void SyncLight_(float size) noexcept
	{
		if (!light_.has_value())
		{
			return;
		}
		const float intensity = size / kFlame1_ * kLightIntensity_;
		LightSourceCodex::Get().Points().Set(
			*light_,
			flamePos_,
			{ 1.0f, 1.0f, 1.0f },
			intensity,
			kLightRadius_,
			kLightAttConst_,
			kLightAttLin_,
			kLightAttQuad_,
			true);
	}

	// 把借到的灯还回登记处。没有在借时什么也不做。
	void ReleaseLight_() noexcept
	{
		if (!light_.has_value())
		{
			return;
		}
		LightSourceCodex::Get().Points().Release(*light_);
		light_.reset();
	}

	// 朝上飞满高度时记下还活着、并且中心点在屏幕内的敌人，再给他们放光柱。
	void RecordTargets_()
	{
		ReleaseLight_();
		targets_.clear();
		for (Object_Type_Tag tag : kCharacterTags)
		{
			for (EnemyBase* enemy : ObjectCodex::FindActiveObjectsByTag<EnemyBase>(tag))
			{
				if (enemy == nullptr || !enemy->IsActive() || enemy->GetIsDeath() || enemy->GetHpCurrent() <= 0.0f)
				{
					continue;
				}
				const DirectX::XMFLOAT3 pos = enemy->GetWorldPosition();
				if (!ViewMath::IsInsideView(pos, gfx_.GetCamera(), gfx_.GetProjection()))
				{
					continue;
				}
				targets_.push_back(enemy);
			}
		}
		recorded_ = true;
		flying_ = false;
		playing_ = false;
		vortex_ = nullptr;
		SpawnPillars_();
	}

	// 名单里还活着的敌人才放光柱。已经关掉或死了的跳过，不报错。
	void SpawnPillars_()
	{
		strikes_.clear();
		for (EnemyBase* enemy : targets_)
		{
			if (enemy == nullptr || !enemy->IsActive() || enemy->GetIsDeath() || enemy->GetHpCurrent() <= 0.0f)
			{
				continue;
			}
			Pillar* pillar = ObjectCodex::SpawnPooled<Pillar>(effect_YangPillar, gfx_, rg_);
			if (pillar == nullptr)
			{
				continue;
			}
			pillar->Play(enemy);
			ObjectCodex::Handoff(effect_YangPillar, pillar);
			strikes_.push_back({ pillar, enemy, false });
		}
	}

	// 柱底落到头顶时扣血，每个敌人只扣一次。人已经不在就跳过。全部处理完就关掉。
	void StrikeLanded_()
	{
		bool pending = false;
		for (Strike_& strike : strikes_)
		{
			if (strike.done)
			{
				continue;
			}
			if (strike.pillar == nullptr || !strike.pillar->HasLanded())
			{
				pending = true;
				continue;
			}
			strike.done = true;
			EnemyBase* enemy = strike.enemy;
			if (enemy == nullptr || !enemy->IsActive() || enemy->GetIsDeath() || enemy->GetHpCurrent() <= 0.0f)
			{
				continue;
			}
			enemy->SetIsHurt(true);
			enemy->CalculateHpCurrent(-damage_);
			enemy->AddHop(kHop_);
		}
		if (!pending)
		{
			RequestDisable();
		}
	}

	// 池不够时用来再造漩涡。
	Graphics& gfx_;
	// 池不够时用来再造漩涡。
	Rgph::RenderGraph& rg_;
	// 中心的白火焰。尺度随蓄力变大，然后整团向上飞。
	std::unique_ptr<Flame_Shape> flame_;
	// 这一轮借到的白光。没有值表示登记处已满，只画火焰。
	std::optional<std::uint32_t> light_;
	// 这一轮放出的漩涡。收完由它的 IsFinished 告诉这里。
	Vortex* vortex_{ nullptr };
	// 飞出画面时记下的敌人。还活着的才会放光柱。
	std::vector<EnemyBase*> targets_;
	// 一根光柱和它要打的敌人。done 为真表示落地已经处理过。
	struct Strike_
	{
		Pillar* pillar{ nullptr };
		EnemyBase* enemy{ nullptr };
		bool done{ false };
	};
	std::vector<Strike_> strikes_;
	// 漩涡中心，也是命中目标当时的位置。
	XMFLOAT3 origin_{ 0.0f, 0.0f, 0.0f };
	// 火头这一帧的世界坐标。蓄力时停在 origin_，收完后只往上加。
	XMFLOAT3 flamePos_{ 0.0f, 0.0f, 0.0f };
	// 柱底落到头顶时，这个敌人要扣的血。不吃攻击加成。
	float damage_{ 0.0f };
	// 为真时还在蓄力，或白火焰还在往上飞。
	bool playing_{ false };
	// 为真时漩涡已收完，白火焰正在朝上飞。
	bool flying_{ false };
	// 为真时名单已经记下。
	bool recorded_{ false };
	// 当前向上的速度，世界单位/秒。飞出期间按 kAccel_ 加大。蓄力时也用它让大头朝上。
	float flySpeed_{ 0.0f };
	// 白火焰开始和蓄力结束时的尺度。火舌的高低粗细都乘它。
	static constexpr float kFlame0_{ 0.01f };
	static constexpr float kFlame1_{ 0.6f };
	// 朝上飞的起始速度，以及每秒增加的速度。蓄力时用起始速度保持大头朝上。
	static constexpr float kSpeed0_{ 20.0f };
	static constexpr float kAccel_{ 55.0f };
	// 收完后朝上再飞的高度。足够让整团火离开画面。
	static constexpr float kExitHeight_{ 80.0f };
	// 受击时向上的速度，单位是每秒。特效 3 扣血时再用。
	static constexpr float kHop_{ 6.0f };
	// 火团到 kFlame1_ 时的强度。蓄力过程按尺度比例变亮。
	static constexpr float kLightIntensity_{ 15.0f };
	// 白光能照到的最远距离。
	static constexpr float kLightRadius_{ 30.0f };
	// 半径以内的衰减。常数、一次、二次。近处亮，远处很快暗下去。
	static constexpr float kLightAttConst_{ 1.0f };
	static constexpr float kLightAttLin_{ 0.3f };
	static constexpr float kLightAttQuad_{ 0.005f };
};
