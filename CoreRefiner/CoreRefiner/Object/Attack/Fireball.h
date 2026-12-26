#pragma once
#include "AttackBase.h"
#include "Flame_Shape.h"
#include "YinHalo.h"
#include "Channels.h"
#include "EnemyBase.h"
#include "ObjectCodex.h"
#include "RenderGraph.h"
#include "Framework/Helpers/Mathematics/ViewMath.h"

#include <cmath>
#include <memory>
#include <vector>

// 少阴火球。焰心白、外壳黑。大小等于当前还持有的阴标记数的一半。
// 沿竖直半圆飞向目标，飞到才扣血。没打死就把标记打完并消失。
// 打死了按击杀所需个数扣标记，还剩就从落点再拱一段，去追画面内离自己最远的敌人。
// 碰到敌人时，按当时标记数的一半放黑色环。
class Fireball : public AttackBase
{
public:
	Fireball(Graphics& gfx, Rgph::RenderGraph& rg)
		:
		AttackBase(attack_Fireball),
		gfx_(gfx),
		rg_(rg)
	{
		flame_ = std::make_unique<Flame_Shape>(gfx);
		flame_->LinkTechniques(rg);
		// 外壳黑，焰心白。和特效 2 的黑焰心分开。
		flame_->SetBodyColor({ 0.0f, 0.0f, 0.0f, 1.0f });
		flame_->SetCoreColor({ 1.0f, 1.0f, 1.0f, 1.0f });
	}

	// 不从这里开火。调用方用 Play。
	void SpawnAt(XMFLOAT3 pos, XMFLOAT3 dir) override
	{
		(void)dir;
		playing_ = false;
		arcing_ = false;
		marks_ = 0;
		damageRate_ = 0.0f;
		velocity_ = { 0.0f, 0.0f, 0.0f };
		goalEnemy_ = nullptr;
		haloed_.clear();
		SetPosition(pos);
		ResetMoveVelocity();
	}

	// from 是起飞点。fallback 是没有活人时飞去的点，通常是目标最后的位置。
	// marks 是这一轮持有的阴标记。damageRate 是额外伤害倍率。
	// 画面内有活人就拱向离自己最远的那个。没有就拱向 fallback。标记不是正数就直接关掉。
	void Play(XMFLOAT3 from, XMFLOAT3 fallback, int marks, float damageRate)
	{
		marks_ = marks > 0 ? marks : 0;
		damageRate_ = damageRate > 0.0f ? damageRate : 0.0f;
		velocity_ = { 0.0f, 0.0f, 0.0f };
		goalEnemy_ = nullptr;
		haloed_.clear();
		playing_ = marks_ > 0;
		fallback_ = fallback;
		SetPosition(from);
		ResetMoveVelocity();
		if (flame_ != nullptr)
		{
			flame_->SetSize(Radius_());
			flame_->SetMotion(from, velocity_);
		}
		if (!playing_)
		{
			arcing_ = false;
			RequestDisable();
			return;
		}
		if (EnemyBase* next = FarthestLiving_())
		{
			StartArc_(from, next);
		}
		else
		{
			StartArcToPoint_(from, fallback_);
		}
	}

	// 还在飞、还在画。预览用来避免每帧重新起飞。
	bool IsPlaying() const noexcept
	{
		return playing_;
	}

	void OnEnable(void) override
	{
		playing_ = false;
		arcing_ = false;
		marks_ = 0;
		damageRate_ = 0.0f;
		age_ = 0.0f;
		velocity_ = { 0.0f, 0.0f, 0.0f };
		goalEnemy_ = nullptr;
		haloed_.clear();
	}

	// 沿当前这段弧线飞。飞到才打。没有目标就停着，等下一只活人出现再拱过去。
	void Update(float dt) override
	{
		const XMFLOAT3 before = GetPosition();
		if (playing_ && marks_ > 0)
		{
			if (!arcing_)
			{
				if (EnemyBase* next = FarthestLiving_())
				{
					StartArc_(GetPosition(), next);
				}
			}
			if (arcing_)
			{
				Fly_(dt);
			}
		}
		if (dt > 0.0f)
		{
			const XMFLOAT3 now = GetPosition();
			velocity_ = {
				(now.x - before.x) / dt,
				(now.y - before.y) / dt,
				(now.z - before.z) / dt
			};
		}
		ObjectBase::Update(dt);
	}

	void Submit(void) override
	{
		if (playing_ && flame_ != nullptr && marks_ > 0)
		{
			flame_->SetSize(Radius_());
			flame_->SetMotion(GetPosition(), velocity_);
			flame_->Submit(Chan::main | Chan::shadow);
		}
		ObjectBase::Submit();
	}

protected:
	// 打这一下，并按打之前的标记数放黑环。没打死就标记清零并消失。打死了留下还没用来击杀的标记。
	void ApplyOwnHit(CharacterBase* other) override
	{
		auto* enemy = dynamic_cast<EnemyBase*>(other);
		if (!IsLiving_(enemy) || !playing_ || marks_ <= 0)
		{
			return;
		}
		SpawnHalos_(*enemy);
		const float hp = enemy->GetHpCurrent();
		const float damage = static_cast<float>(marks_) * damageRate_;
		enemy->SetIsHurt(true);
		enemy->CalculateHpCurrent(-damage);
		enemy->AddHop(kHop_);
		const bool killed = enemy->GetHpCurrent() <= 0.0f || enemy->GetIsDeath();
		if (!killed)
		{
			marks_ = 0;
			Finish_();
			return;
		}
		const int spent = MarksToKill_(hp);
		marks_ -= spent;
		if (marks_ < 0)
		{
			marks_ = 0;
		}
		if (marks_ <= 0)
		{
			Finish_();
		}
	}

private:
	// 从 from 拱向这只敌人。半路不扣血。
	void StartArc_(XMFLOAT3 from, EnemyBase* enemy)
	{
		from_ = from;
		age_ = 0.0f;
		arcing_ = true;
		goalEnemy_ = enemy;
		goal_ = enemy != nullptr ? enemy->GetWorldPosition() : from;
	}

	// 从 from 拱向一个固定点。落到时没有活人就不扣血。
	void StartArcToPoint_(XMFLOAT3 from, XMFLOAT3 point)
	{
		from_ = from;
		goal_ = point;
		age_ = 0.0f;
		arcing_ = true;
		goalEnemy_ = nullptr;
	}

	// 推进这一段弧。到点就停在终点，活人就打一下，还剩标记再找下一只。
	void Fly_(float dt)
	{
		RefreshGoal_();
		age_ += dt;
		const float t = kFlySeconds_ <= 0.0f ? 1.0f : age_ / kFlySeconds_;
		if (t >= 1.0f)
		{
			SetPosition(goal_);
			arcing_ = false;
			if (IsLiving_(goalEnemy_))
			{
				ApplyOwnHit(goalEnemy_);
			}
			if (playing_ && marks_ > 0)
			{
				if (EnemyBase* next = FarthestLiving_())
				{
					StartArc_(GetPosition(), next);
				}
			}
			return;
		}
		PlaceOnArc_(t);
	}

	// 目标还活着就改看他现在的位置。死了就停在最后这个点，并忘掉指针，落到时不扣血。
	void RefreshGoal_()
	{
		if (goalEnemy_ == nullptr)
		{
			return;
		}
		if (IsLiving_(goalEnemy_))
		{
			goal_ = goalEnemy_->GetWorldPosition();
			return;
		}
		if (goalEnemy_->IsActive())
		{
			goal_ = goalEnemy_->GetWorldPosition();
		}
		goalEnemy_ = nullptr;
	}

	// t 是 0 到 1。水平从起飞点走到终点，高度是这段水平距离上的半圆。
	// 水平距离太短时改用固定距离，避免人站在原地时弧线是平的。
	void PlaceOnArc_(float t)
	{
		const DirectX::XMVECTOR start = DirectX::XMLoadFloat3(&from_);
		const DirectX::XMVECTOR end = DirectX::XMLoadFloat3(&goal_);
		DirectX::XMVECTOR flat = DirectX::XMVectorSubtract(end, start);
		flat = DirectX::XMVectorSetY(flat, 0.0f);
		const float horiz = DirectX::XMVectorGetX(DirectX::XMVector3Length(flat));
		const float chord = std::max(horiz, kFlatChord_);
		DirectX::XMVECTOR pos = DirectX::XMVectorLerp(start, end, t);
		const float lift = std::sin(t * DirectX::XM_PI) * chord * kArch_;
		pos = DirectX::XMVectorAdd(pos, DirectX::XMVectorSet(0.0f, lift, 0.0f, 0.0f));
		XMFLOAT3 at{};
		DirectX::XMStoreFloat3(&at, pos);
		SetPosition(at);
	}

	// 按打之前的标记数放环。个数是标记数除以 2，余数丢掉。0 就不放。同一只这一发只放一次。
	void SpawnHalos_(EnemyBase& enemy)
	{
		if (AlreadyHalo_(enemy))
		{
			return;
		}
		const int count = marks_ / 2;
		if (count <= 0)
		{
			return;
		}
		haloed_.push_back(&enemy);
		const XMFLOAT3 pos = enemy.GetWorldPosition();
		for (int i = 0; i < count; ++i)
		{
			YinHalo* halo = ObjectCodex::SpawnPooled<YinHalo>(effect_YinHalo, gfx_, rg_);
			if (halo == nullptr)
			{
				continue;
			}
			halo->Play(pos, kHaloStep_ * static_cast<float>(i + 1));
			ObjectCodex::Handoff(effect_YinHalo, halo);
		}
	}

	// 这一发已经给这个敌人放过环。
	bool AlreadyHalo_(const EnemyBase& enemy) const
	{
		for (EnemyBase* seen : haloed_)
		{
			if (seen == &enemy)
			{
				return true;
			}
		}
		return false;
	}

	// 还活着、还开着、血还是正数。关掉或已经没血的跳过，同一个指针被复用成新敌人时靠这两项分辨。
	bool IsLiving_(const EnemyBase* enemy) const
	{
		return enemy != nullptr && enemy->IsActive() && !enemy->GetIsDeath() && enemy->GetHpCurrent() > 0.0f;
	}

	// 画面内离自己最远的活人。没有就返回空，火球停着，不报错。判断用敌人的中心点。
	EnemyBase* FarthestLiving_() const
	{
		EnemyBase* best = nullptr;
		float bestSq = 0.0f;
		const XMFLOAT3 at = GetPosition();
		for (Object_Type_Tag tag : kCharacterTags)
		{
			for (EnemyBase* enemy : ObjectCodex::FindActiveObjectsByTag<EnemyBase>(tag))
			{
				if (!IsLiving_(enemy))
				{
					continue;
				}
				const XMFLOAT3 pos = enemy->GetWorldPosition();
				if (!ViewMath::IsInsideView(pos, gfx_.GetCamera(), gfx_.GetProjection()))
				{
					continue;
				}
				const float dx = pos.x - at.x;
				const float dy = pos.y - at.y;
				const float dz = pos.z - at.z;
				const float distSq = dx * dx + dy * dy + dz * dz;
				if (best == nullptr || distSq > bestSq)
				{
					best = enemy;
					bestSq = distSq;
				}
			}
		}
		return best;
	}

	// 刚好把这次受击前的血量扣到 0 所需的标记个数。倍率不是正数时视为把持有的都用掉。
	int MarksToKill_(float hp) const
	{
		if (damageRate_ <= 0.0f || marks_ <= 0)
		{
			return marks_ > 0 ? marks_ : 0;
		}
		int spent = 1;
		while (spent < marks_ && static_cast<float>(spent) * damageRate_ < hp)
		{
			++spent;
		}
		return spent;
	}

	// 当前世界半径。标记数的一半。
	float Radius_() const
	{
		float m = static_cast<float>(marks_);
		return static_cast<float>(m > 0.0f ? m / 2.0f : 0.0f);
	}

	// 标记用完。不再画，并请求关掉。
	void Finish_()
	{
		playing_ = false;
		arcing_ = false;
		marks_ = 0;
		velocity_ = { 0.0f, 0.0f, 0.0f };
		goalEnemy_ = nullptr;
		RequestDisable();
	}

	// 这一团火焰。只负责画。
	std::unique_ptr<Flame_Shape> flame_;
	// 取黑环用。
	Graphics& gfx_;
	Rgph::RenderGraph& rg_;
	// 还在这一发里。关掉之后提交不再画。
	bool playing_{ false };
	// 正在走一段弧。落到终点才可能扣血。
	bool arcing_{ false };
	// 这一段已经飞了多久。
	float age_{ 0.0f };
	// 当前还持有的阴标记。半径、下一击伤害和黑环圈数都看它。
	int marks_{ 0 };
	// 额外伤害倍率。伤害 = 标记数 × 这个值，不吃攻击加成。
	float damageRate_{ 0.0f };
	// 这一段弧的起飞点。
	XMFLOAT3 from_{ 0.0f, 0.0f, 0.0f };
	// 这一段弧的终点。目标活着时每帧更新。
	XMFLOAT3 goal_{ 0.0f, 0.0f, 0.0f };
	// 没有活人时第一段弧飞去的点。
	XMFLOAT3 fallback_{ 0.0f, 0.0f, 0.0f };
	// 这一段要打的敌人。死了就清空，落到终点不扣血。
	EnemyBase* goalEnemy_{ nullptr };
	// 这一帧火头的速度。火舌沿它的反方向。停着时是 0，火舌朝上。
	XMFLOAT3 velocity_{ 0.0f, 0.0f, 0.0f };
	// 这一发已经放过黑环的敌人。同一只不再放。
	std::vector<EnemyBase*> haloed_;

	// 一段弧用的秒数。近处和远处都飞这么久。
	static constexpr float kFlySeconds_{ 0.35f };
	// 半圆拱起高度 = 水平距离乘这个值。0.5 是以这段距离为直径的半圆。
	static constexpr float kArch_{ 0.5f };
	// 水平距离短于这个值时，仍按这个距离拱起。拱高是它的一半。
	static constexpr float kFlatChord_{ 4.0f };
	// 黑环一圈比一圈大的步长。第 1 圈是 1 倍，第 2 圈是 2 倍。
	static constexpr float kHaloStep_{ 1.5f };
	// 打中时向上的速度，单位是每秒。不加水平速度。正在上升时不超过这一次。
	static constexpr float kHop_{ 6.0f };
};
