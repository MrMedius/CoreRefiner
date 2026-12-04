#pragma once
#include "EffectBase.h"
#include "Ring_Shape.h"
#include "Channels.h"
#include "RenderGraph.h"

#include <memory>
#include <random>

// 一只黑色环。xyz 三个轴各自随机转一个角度，从小放大再淡出。不扣血。
class YinHalo : public EffectBase
{
public:
	YinHalo(Graphics& gfx, Rgph::RenderGraph& rg)
		:
		EffectBase(effect_YinHalo)
	{
		ring_ = std::make_unique<Ring_Shape>(gfx);
		ring_->LinkTechniques(rg);
		// 内沿空，外沿黑。不走波浪。淡出写在整体透明度上。
		ring_->SetInnerColor({ 0.0f, 0.0f, 0.0f, 0.0f });
		ring_->SetOuterColor({ 0.0f, 0.0f, 0.0f, 1.0f });
		ring_->SetInnerWave(false);
		ring_->SetOuterWave(false);
		ring_->SetAmplitude(0.0f);
	}

	// 不从这里开始播。调用方用 Play。
	void SpawnAt(XMFLOAT3 pos, bool flip) override
	{
		(void)pos;
		(void)flip;
	}

	// pos 是环心。radius 是要扩到的世界半径。三个轴各自抽一个随机角度。
	void Play(XMFLOAT3 pos, float radius)
	{
		origin_ = pos;
		targetRadius_ = radius > 0.0f ? radius : 0.0f;
		age_ = 0.0f;
		playing_ = targetRadius_ > 0.0f;
		SetPosition(origin_);
		if (ring_ != nullptr)
		{
			static std::mt19937 rng{ std::random_device{}() };
			std::uniform_real_distribution<float> angle(0.0f, DirectX::XM_2PI);
			ring_->SetRotationRad(angle(rng), angle(rng), angle(rng));
		}
		if (!playing_)
		{
			RequestDisable();
		}
	}

	void OnEnable(void) override
	{
		playing_ = false;
		age_ = 0.0f;
		targetRadius_ = 0.0f;
	}

	void OnCollide(CharacterBase* other) override
	{
		(void)other;
	}

	void Update(float dt) override
	{
		if (playing_)
		{
			age_ += dt;
			if (age_ >= kExpandSeconds_ + kFadeSeconds_)
			{
				playing_ = false;
				RequestDisable();
			}
		}
		ObjectBase::Update(dt);
	}

	void Submit(void) override
	{
		if (playing_ && ApplyRing_() && ring_ != nullptr)
		{
			ring_->Submit(Chan::main | Chan::shadow);
		}
		ObjectBase::Submit();
	}

private:
	// 按年龄写下缩放和透明度。还在播放返回 true。
	bool ApplyRing_()
	{
		if (ring_ == nullptr || age_ <= 0.0f || targetRadius_ <= 0.0f)
		{
			return false;
		}
		float radius = 0.0f;
		float opacity = 0.0f;
		if (age_ < kExpandSeconds_)
		{
			radius = targetRadius_ * (age_ / kExpandSeconds_);
			opacity = 1.0f;
		}
		else if (age_ < kExpandSeconds_ + kFadeSeconds_)
		{
			const float fade = (age_ - kExpandSeconds_) / kFadeSeconds_;
			radius = targetRadius_;
			opacity = 1.0f - fade;
		}
		else
		{
			return false;
		}
		ring_->SetPosition(origin_);
		ring_->SetScale({ radius, radius, radius });
		ring_->SetOpacity(opacity);
		return true;
	}

	// 这一只环。颜色写在构造里。
	std::unique_ptr<Ring_Shape> ring_;
	// 正在播这一圈。播完清掉。
	bool playing_{ false };
	// 从 Play 起算的秒数。
	float age_{ 0.0f };
	// 这次要扩到的世界半径。
	float targetRadius_{ 0.0f };
	// 环心。播放期间不移动。
	XMFLOAT3 origin_{ 0.0f, 0.0f, 0.0f };

	// 从 0 扩到目标半径用的秒数。
	static constexpr float kExpandSeconds_{ 0.4f };
	// 扩完之后淡出用的秒数。淡出时半径不动。
	static constexpr float kFadeSeconds_{ 0.2f };
};
