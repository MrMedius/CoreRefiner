#pragma once
#include "EffectBase.h"
#include "Ring_Shape.h"
#include "Channels.h"
#include "RenderGraph.h"

#include <array>
#include <memory>
#include <random>

// 阴的三重环。黑色，只做外浓内淡，错开出发。
class RingYin : public EffectBase
{
public:
	RingYin(Graphics& gfx, Rgph::RenderGraph& rg)
		:
		EffectBase(effect_Ring_Yin)
	{
		for (auto& ring : rings_)
		{
			ring = std::make_unique<Ring_Shape>(gfx);
			ring->LinkTechniques(rg);
			// 内沿空，外沿黑。播放淡出写在 opacity 上。
			ring->SetInnerColor({ 0.0f, 0.0f, 0.0f, 0.0f });
			ring->SetOuterColor({ 0.0f, 0.0f, 0.0f, 1.0f });
			ring->SetInnerWave(false);
			ring->SetOuterWave(false);
			ring->SetAmplitude(0.0f);
		}
	}

	// pos 是播放中心。flip 这只环不用。
	void SpawnAt(XMFLOAT3 pos, bool flip) override
	{
		// 环不看翻转。朝向只绕 forward 掀起。
		(void)flip;
		origin_ = pos;
		age_ = 0.0f;

		// tilt 是这次绕模型 +Z 掀起的角度，范围 -60 到 60 度。三只环共用这次抽出的范围，每只各自抽一次。
		static std::mt19937 rng{ std::random_device{}() };
		std::uniform_real_distribution<float> tilt(-kTiltDegrees_, kTiltDegrees_);
		for (auto& ring : rings_)
		{
			if (ring != nullptr)
			{
				const float roll = XMConvertToRadians(tilt(rng));
				// x 是 pitch，y 是 yaw，z 是绕 forward 的 roll。
				ring->SetRotationRad(0.0f, 0.0f, roll);
			}
		}
	}

	// 取出时把播放时间收回 0。
	void OnEnable(void) override
	{
		age_ = 0.0f;
	}

	// 环不挡碰撞。
	void OnCollide(CharacterBase* other) override
	{
		(void)other;
	}

	void Update(float dt) override
	{
		age_ += dt;
		for (std::size_t i = 0; i < rings_.size(); ++i)
		{
			(void)ApplyRing_(i);
		}

		// 最后一圈也扩完，就收回对象池。
		const float doneAt = kStagger_ * static_cast<float>(rings_.size() - 1u) + kExpandSeconds_;
		if (age_ >= doneAt)
		{
			RequestDisable();
		}
		ObjectBase::Update(dt);
	}

	void Submit(void) override
	{
		for (std::size_t i = 0; i < rings_.size(); ++i)
		{
			if (ApplyRing_(i) && rings_[i] != nullptr)
			{
				rings_[i]->Submit(Chan::main | Chan::shadow);
			}
		}
		ObjectBase::Submit();
	}

private:
	// index 是第几圈。按这一圈已经播放的时间写下缩放和透明度。还没开始或已经结束就返回 false。
	bool ApplyRing_(std::size_t index)
	{
		// local 是这一圈自己的播放秒数。还没出发时是负数。
		const float local = age_ - kStagger_ * static_cast<float>(index);
		auto& ring = rings_[index];
		if (ring == nullptr || local <= 0.0f || local >= kExpandSeconds_)
		{
			return false;
		}

		// progress 是 0 到 1 的放大进度。
		const float progress = local / kExpandSeconds_;
		const float radius = kRadius_ * progress;
		ring->SetPosition(origin_);
		ring->SetScale({ radius, radius, radius });
		ring->SetOpacity(1.0f - progress);
		return true;
	}

	// 三只环。下标越大，出发越晚。
	std::array<std::unique_ptr<Ring_Shape>, 3> rings_{};
	// 这一次播放的中心。
	XMFLOAT3 origin_{ 0.0f, 0.0f, 0.0f };
	// 从 SpawnAt 起算的秒数。
	float age_{ 0.0f };

	// 后一圈比前一圈晚出发的秒数。
	static constexpr float kStagger_{ 0.08f };
	// 一只环从 0 扩到目标半径用的秒数。
	static constexpr float kExpandSeconds_{ 0.5f };
	// 外沿扩到的世界半径。模型外径是 1，所以缩放就是这个半径。
	static constexpr float kRadius_{ 5.0f };
	// 绕 forward 掀起的最大角度。每次生成在正负这个值之间抽一个。
	static constexpr float kTiltDegrees_{ 60.0f };
};
