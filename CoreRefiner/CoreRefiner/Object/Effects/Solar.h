#pragma once
#include "EffectBase.h"
#include "EnemyBase.h"
#include "RenderGraph.h"

#include <vector>

// 太阳的控制对象。这一步不显示。固定等 0.5 秒，再对记下的敌人扣血。
class Solar : public EffectBase
{
public:
	Solar(Graphics& gfx, Rgph::RenderGraph& rg)
		:
		EffectBase(effect_Solar)
	{
		(void)gfx;
		(void)rg;
	}

	// 不从这里开始。调用方用 Play。
	void SpawnAt(XMFLOAT3 pos, bool flip) override
	{
		(void)pos;
		(void)flip;
	}

	// origin 是这一轮的位置，这一步只记下。enemies 是到点后要扣血的敌人。
	// damage 是每个还在的敌人要扣的血。
	void Play(XMFLOAT3 origin, const std::vector<EnemyBase*>& enemies, float damage)
	{
		origin_ = origin;
		SetPosition(origin_);
		targets_ = enemies;
		damage_ = damage;
		age_ = 0.0f;
		struck_ = false;
		playing_ = true;
	}

	// 取出时清掉上一轮的等待和敌人。
	void OnEnable(void) override
	{
		playing_ = false;
		struck_ = false;
		age_ = 0.0f;
		damage_ = 0.0f;
		targets_.clear();
	}

	// 这个对象不挡碰撞。
	void OnCollide(CharacterBase* other) override
	{
		(void)other;
	}

	void Update(float dt) override
	{
		if (playing_ && !struck_)
		{
			age_ += dt;
			if (age_ >= kDelay_)
			{
				Strike_();
			}
		}
		ObjectBase::Update(dt);
	}

	// 这一步没有画面。
	void Submit(void) override
	{
		ObjectBase::Submit();
	}

private:
	// 对仍然激活、未死亡、血还大于 0 的敌人扣 damage_。扣完就关掉。
	void Strike_()
	{
		struck_ = true;
		playing_ = false;
		if (damage_ > 0.0f)
		{
			for (EnemyBase* enemy : targets_)
			{
				if (enemy == nullptr || !enemy->IsActive() || enemy->GetIsDeath() || enemy->GetHpCurrent() <= 0.0f)
				{
					continue;
				}
				enemy->SetIsHurt(true);
				enemy->CalculateHpCurrent(-damage_);
				enemy->AddHop(kHop_);
			}
		}
		targets_.clear();
		RequestDisable();
	}

	// 到点后要检查的敌人。取出时清空。
	std::vector<EnemyBase*> targets_;
	// 这一轮的位置。这一步不拿它显示。
	XMFLOAT3 origin_{ 0.0f, 0.0f, 0.0f };
	// 每个还在的敌人要扣的血。
	float damage_{ 0.0f };
	// 已经等待的秒数。
	float age_{ 0.0f };
	// 为真时还在等延迟。
	bool playing_{ false };
	// 为真时这一轮已经扣过血。
	bool struck_{ false };
	// 固定等待的秒数。到点才扣血。
	static constexpr float kDelay_{ 0.5f };
	// 受击时向上的一跳。
	static constexpr float kHop_{ 0.1f };
};
