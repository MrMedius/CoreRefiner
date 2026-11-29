#pragma once
#include "AttackBase.h"
#include "Flame_Shape.h"
#include "Channels.h"
#include "EnemyBase.h"
#include "ObjectCodex.h"
#include "RenderGraph.h"

#include <cmath>
#include <memory>

// 少阴火球。焰心白、外壳黑。大小等于当前还持有的阴标记数。
// 只打活着的敌人。没打死就把标记打完并消失。打死了按击杀所需个数扣标记，还剩就再追最近的敌人。
// 这一步还不由特效生成，也不放黑环。
class Fireball : public AttackBase
{
public:
	Fireball(Graphics& gfx, Rgph::RenderGraph& rg)
		:
		AttackBase(attack_Fireball)
	{
		(void)rg;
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
		marks_ = 0;
		damageRate_ = 0.0f;
		velocity_ = { 0.0f, 0.0f, 0.0f };
		SetPosition(pos);
		ResetMoveVelocity();
	}

	// pos 是出现位置。marks 是这一轮持有的阴标记。damageRate 是额外伤害倍率。
	// 伤害 = 当前标记数 × 倍率，不读攻击数值袋。标记不是正数就直接关掉。
	void Play(XMFLOAT3 pos, int marks, float damageRate)
	{
		marks_ = marks > 0 ? marks : 0;
		damageRate_ = damageRate > 0.0f ? damageRate : 0.0f;
		velocity_ = { 0.0f, 0.0f, 0.0f };
		playing_ = marks_ > 0;
		SetPosition(pos);
		ResetMoveVelocity();
		if (flame_ != nullptr)
		{
			flame_->SetSize(Radius_());
			flame_->SetMotion(pos, velocity_);
		}
		if (!playing_)
		{
			RequestDisable();
		}
	}

	void OnEnable(void) override
	{
		playing_ = false;
		marks_ = 0;
		damageRate_ = 0.0f;
		velocity_ = { 0.0f, 0.0f, 0.0f };
	}

	// 每帧追当前最近的活人。已经进到自己的半径里就打一下。没有人就停在原地等。
	void Update(float dt) override
	{
		if (playing_ && marks_ > 0)
		{
			Chase_(dt);
		}
		ObjectBase::Update(dt);
	}

	void Submit(void) override
	{
		if (playing_ && flame_ != nullptr && marks_ > 0)
		{
			flame_->SetSize(Radius_());
			flame_->SetMotion(GetPosition(), velocity_);
			flame_->Submit(Chan::main);
		}
		ObjectBase::Submit();
	}

protected:
	// 打这一下。没打死就标记清零并消失。打死了留下还没用来击杀的标记。
	void ApplyOwnHit(CharacterBase* other) override
	{
		auto* enemy = dynamic_cast<EnemyBase*>(other);
		if (!IsLiving_(enemy) || !playing_ || marks_ <= 0)
		{
			return;
		}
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
		velocity_ = { 0.0f, 0.0f, 0.0f };
		if (marks_ <= 0)
		{
			Finish_();
		}
	}

private:
	// 朝最近的活人移动。这一帧能碰到就打他，一帧只打一个。
	void Chase_(float dt)
	{
		EnemyBase* target = NearestLiving_();
		if (target == nullptr)
		{
			velocity_ = { 0.0f, 0.0f, 0.0f };
			return;
		}
		const XMFLOAT3 goal = target->GetWorldPosition();
		const XMFLOAT3 at = GetPosition();
		const float dx = goal.x - at.x;
		const float dy = goal.y - at.y;
		const float dz = goal.z - at.z;
		const float dist = std::sqrt(dx * dx + dy * dy + dz * dz);
		const float reach = Radius_();
		if (dist <= reach)
		{
			velocity_ = { 0.0f, 0.0f, 0.0f };
			ApplyOwnHit(target);
			return;
		}
		const float gap = dist - reach;
		const float step = dt > 0.0f ? kChaseSpeed_ * dt : 0.0f;
		if (step >= gap)
		{
			const float scale = gap / dist;
			SetPosition({ at.x + dx * scale, at.y + dy * scale, at.z + dz * scale });
			velocity_ = dt > 0.0f
				? XMFLOAT3{ dx / dist * (gap / dt), dy / dist * (gap / dt), dz / dist * (gap / dt) }
				: XMFLOAT3{ 0.0f, 0.0f, 0.0f };
			ApplyOwnHit(target);
			return;
		}
		const float scale = step / dist;
		SetPosition({ at.x + dx * scale, at.y + dy * scale, at.z + dz * scale });
		velocity_ = { dx / dist * kChaseSpeed_, dy / dist * kChaseSpeed_, dz / dist * kChaseSpeed_ };
	}

	// 还活着、还开着、血还是正数。关掉或已经没血的跳过，同一个指针被复用成新敌人时靠这两项分辨。
	bool IsLiving_(const EnemyBase* enemy) const
	{
		return enemy != nullptr && enemy->IsActive() && !enemy->GetIsDeath() && enemy->GetHpCurrent() > 0.0f;
	}

	// 离自己最近的活人。没有就返回空，火球停着，不报错。
	EnemyBase* NearestLiving_() const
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
				const float dx = pos.x - at.x;
				const float dy = pos.y - at.y;
				const float dz = pos.z - at.z;
				const float distSq = dx * dx + dy * dy + dz * dz;
				if (best == nullptr || distSq < bestSq)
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

	// 当前世界半径。1 个标记就是半径 1。
	float Radius_() const
	{
		return static_cast<float>(marks_ > 0 ? marks_ : 0);
	}

	// 标记用完。不再画，并请求关掉。
	void Finish_()
	{
		playing_ = false;
		marks_ = 0;
		velocity_ = { 0.0f, 0.0f, 0.0f };
		RequestDisable();
	}

	// 这一团火焰。只负责画。
	std::unique_ptr<Flame_Shape> flame_;
	// 还在追、还在画。关掉之后提交不再画。
	bool playing_{ false };
	// 当前还持有的阴标记。半径和下一击伤害都看它。
	int marks_{ 0 };
	// 额外伤害倍率。伤害 = 标记数 × 这个值，不吃攻击加成。
	float damageRate_{ 0.0f };
	// 这一帧火头的速度。火舌沿它的反方向。停着时是 0，火舌朝上。
	XMFLOAT3 velocity_{ 0.0f, 0.0f, 0.0f };

	// 追向目标的速度，单位是世界距离/秒。
	static constexpr float kChaseSpeed_{ 16.0f };
	// 打中时向上的速度。不加水平速度。正在上升时不超过这一次。
	static constexpr float kHop_{ 0.1f };
};
