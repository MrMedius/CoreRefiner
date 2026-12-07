#pragma once
#include "EffectBase.h"
#include "EnemyBase.h"
#include "Flame_Shape.h"
#include "Channels.h"
#include "RenderGraph.h"

#include <cmath>
#include <memory>

	// 一团火焰，沿竖直半圆飞向汇合点。火头的速度反向就是火舌长轴。
	// 飞到就关掉自己。预览用 ShowAt，停在原地，不走这条飞行。不扣血。
class Ember : public EffectBase
{
public:
	Ember(Graphics& gfx, Rgph::RenderGraph& rg)
		:
		EffectBase(effect_Ember)
	{
		flame_ = std::make_unique<Flame_Shape>(gfx);
		flame_->LinkTechniques(rg);
		// 外侧黑，内侧白。颜色按整团离中轴的远近分层，不按单颗自己的中心。
		flame_->SetBodyColor({ 0.0f, 0.0f, 0.0f, 0.5f });
		flame_->SetCoreColor({ 0.0f, 0.0f, 0.0f, 1.0f });
		flame_->SetSize(kCloudRadius_);
	}

	// 不从这里开始飞。调用方用 FlyTo。
	void SpawnAt(XMFLOAT3 pos, bool flip) override
	{
		(void)pos;
		(void)flip;
	}

	// pos 是展示点。不追敌人，一直停在这里，供预览看外形。
	void ShowAt(XMFLOAT3 pos)
	{
		from_ = pos;
		position_ = pos;
		gather_ = pos;
		lastSeen_ = pos;
		target_ = nullptr;
		seconds_ = 0.0f;
		age_ = 0.0f;
		arrived_ = true;
		playing_ = true;
		velocity_ = { 0.0f, 0.0f, 0.0f };
		SetPosition(position_);
	}

	// from 是起飞点。target 是要追的敌人。seconds 是飞完全程的秒数。
	// 飞行中每帧改看目标当前位置。时间为 0，或起飞点已经在目标身上，直接算到达。
	void FlyTo(XMFLOAT3 from, EnemyBase* target, float seconds)
	{
		from_ = from;
		position_ = from;
		target_ = target;
		seconds_ = seconds > 0.0f ? seconds : 0.0f;
		age_ = 0.0f;
		arrived_ = false;
		playing_ = true;
		gather_ = from_;
		lastSeen_ = from_;
		if (target_ != nullptr)
		{
			// 还能读到坐标就先记下。已经关掉或死亡就不再追指针，改飞向这个点。
			gather_ = target_->GetWorldPosition();
			lastSeen_ = gather_;
			if (!target_->IsActive() || target_->GetIsDeath())
			{
				target_ = nullptr;
			}
		}
		if (seconds_ <= 0.0f || Near_(position_, gather_))
		{
			Arrive_();
			return;
		}
		velocity_ = { 0.0f, 0.0f, 0.0f };
		SetPosition(position_);
	}

	// from 是起飞点。point 是固定汇合点。没有活着的目标时用这个。
	// 两点已经重合就直接算到达并消失。
	void FlyToPoint(XMFLOAT3 from, XMFLOAT3 point, float seconds)
	{
		from_ = from;
		position_ = from;
		target_ = nullptr;
		seconds_ = seconds > 0.0f ? seconds : 0.0f;
		age_ = 0.0f;
		arrived_ = false;
		playing_ = true;
		gather_ = point;
		lastSeen_ = point;
		if (seconds_ <= 0.0f || Near_(position_, gather_))
		{
			Arrive_();
			return;
		}
		velocity_ = { 0.0f, 0.0f, 0.0f };
		SetPosition(position_);
	}

	// 这一轮已经飞到汇合点。飞到的那一帧会把自己关掉。
	bool HasArrived() const noexcept
	{
		return arrived_;
	}

	// 出池时停掉上一轮，并忘掉旧目标。避免刚拿出来还没 FlyTo 就按旧路线飞。
	void OnEnable(void) override
	{
		playing_ = false;
		arrived_ = false;
		age_ = 0.0f;
		seconds_ = 0.0f;
		target_ = nullptr;
		from_ = { 0.0f, 0.0f, 0.0f };
		position_ = { 0.0f, 0.0f, 0.0f };
		gather_ = { 0.0f, 0.0f, 0.0f };
		lastSeen_ = { 0.0f, 0.0f, 0.0f };
		velocity_ = { 0.0f, 0.0f, 0.0f };
	}

	// 不走角色碰撞。
	void OnCollide(CharacterBase* other) override
	{
		(void)other;
	}

	// 还在飞就沿竖直半圆走一截。时间到了停在汇合点，记为到达并关掉。
	// 这一帧火头挪了多少，记成速度交给外形。停着时速度是 0，火舌朝上。
	void Update(float dt) override
	{
		const XMFLOAT3 before = position_;
		if (playing_ && !arrived_)
		{
			RefreshGather_();
			age_ += dt;
			const float t = seconds_ <= 0.0f ? 1.0f : age_ / seconds_;
			if (t >= 1.0f)
			{
				Arrive_();
			}
			else
			{
				PlaceOnArc_(t);
				SetPosition(position_);
			}
		}
		// 用这一帧的位移算出火头速度。没动就是 0。
		if (dt > 0.0f)
		{
			const DirectX::XMVECTOR delta = DirectX::XMVectorSubtract(
				DirectX::XMLoadFloat3(&position_),
				DirectX::XMLoadFloat3(&before));
			DirectX::XMStoreFloat3(&velocity_, DirectX::XMVectorScale(delta, 1.0f / dt));
		}
		ObjectBase::Update(dt);
	}

	// 还在飞就把火焰交出去画。飞到之后 playing_ 已清掉，不再画。
	void Submit(void) override
	{
		if (playing_ && flame_ != nullptr)
		{
			flame_->SetSize(kCloudRadius_);
			flame_->SetMotion(position_, velocity_);
			flame_->Submit(Chan::main | Chan::shadow);
		}
		ObjectBase::Submit();
	}

private:
	// 目标还在就改看他现在的位置。关掉或死亡就改用最后记下的位置，并忘掉指针。
	void RefreshGather_()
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

	// 飞到汇合点。记成到达，不再画，并请求关掉。预览的 ShowAt 不走这里。
	void Arrive_()
	{
		position_ = gather_;
		arrived_ = true;
		playing_ = false;
		target_ = nullptr;
		SetPosition(position_);
		RequestDisable();
	}

	// t 是 0 到 1。水平从起点走到终点，高度是这段水平距离上的半圆。两端高度差仍保留。
	void PlaceOnArc_(float t)
	{
		const DirectX::XMVECTOR start = DirectX::XMLoadFloat3(&from_);
		const DirectX::XMVECTOR end = DirectX::XMLoadFloat3(&gather_);
		DirectX::XMVECTOR flat = DirectX::XMVectorSubtract(end, start);
		flat = DirectX::XMVectorSetY(flat, 0.0f);
		const float horiz = DirectX::XMVectorGetX(DirectX::XMVector3Length(flat));
		DirectX::XMVECTOR pos = DirectX::XMVectorLerp(start, end, t);
		const float lift = std::sin(t * DirectX::XM_PI) * horiz * kArch_;
		pos = DirectX::XMVectorAdd(pos, DirectX::XMVectorSet(0.0f, lift, 0.0f, 0.0f));
		DirectX::XMStoreFloat3(&position_, pos);
	}

	// 两点已经叠在一起。用来判断起飞时是不是不用飞。
	static bool Near_(XMFLOAT3 a, XMFLOAT3 b)
	{
		const DirectX::XMVECTOR delta = DirectX::XMVectorSubtract(
			DirectX::XMLoadFloat3(&a),
			DirectX::XMLoadFloat3(&b));
		return DirectX::XMVectorGetX(DirectX::XMVector3LengthSq(delta)) <= kNearSq_;
	}

	// 这一团黑火焰。焰心在构造里关掉。
	std::unique_ptr<Flame_Shape> flame_;
	// 正在飞这一轮。出池时清掉，FlyTo 时打开。
	bool playing_{ false };
	// 这一轮已经落到汇合点。
	bool arrived_{ false };
	// 从 FlyTo 起算的秒数。
	float age_{ 0.0f };
	// 这一轮要用的秒数。到点就停。
	float seconds_{ 0.0f };
	// 起飞点。
	XMFLOAT3 from_{ 0.0f, 0.0f, 0.0f };
	// 这一帧火焰中心的世界坐标。
	XMFLOAT3 position_{ 0.0f, 0.0f, 0.0f };
	// 当前要飞去的点。目标活着时是他的位置，死了就是最后记下的位置。
	XMFLOAT3 gather_{ 0.0f, 0.0f, 0.0f };
	// 目标还活着时每帧抄下的位置。他被关掉、读不到坐标时用这个。
	XMFLOAT3 lastSeen_{ 0.0f, 0.0f, 0.0f };
	// 还在追的敌人。关掉或死亡后变成空。
	EnemyBase* target_{ nullptr };
	// 火头这一帧的速度。停着时是 0，外形就朝上烧。
	XMFLOAT3 velocity_{ 0.0f, 0.0f, 0.0f };

	// 整团的世界半径。单颗只占其中一截。
	static constexpr float kCloudRadius_{ 0.8f };
	// 半圆拱起高度 = 水平距离乘这个值。0.5 是以这段距离为直径的半圆。
	static constexpr float kArch_{ 0.5f };
	// 两点距离的平方不超过这个值，就当成已经在同一个点。
	static constexpr float kNearSq_{ 0.0001f };
};
