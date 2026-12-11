#pragma once
#include "ObjectBase.h"

#include <optional>

namespace Rgph
{
	class RenderGraph;
}

// 炼成时罩在两颗球上的发光球。只进 lambertianTrans，加法混合，不写阴影。
// 灯是借来的。播完或 Deactivate 时归还。发起的球负责等到峰值。
// 峰值之后两颗旧球会关掉，光留在开始页的对象表里把淡出播完。
class TitleRefineFlash : public ObjectBase
{
public:
	TitleRefineFlash(Graphics& gfx, Rgph::RenderGraph& rg, Object_Type_Tag tag = Title_RefineFlash);
	~TitleRefineFlash() override;

	void OnEnable(void) override;
	void Update(float dt) override;
	void Submit(void) override;
	void Deactivate() override;

	// center 是两颗球的中点。coverRadius 是罩住它们的世界半径。
	// inner 是主体色，outer 是素材色。亮度先升 0.35 秒，再降 0.6 秒。
	void Play(DirectX::XMFLOAT3 center, float coverRadius, DirectX::XMFLOAT4 inner, DirectX::XMFLOAT4 outer);
	// 升到峰值的那一次返回 true。之后再调是 false。
	bool ConsumePeak() noexcept;

private:
	class Glow;

	void ReleaseLight_() noexcept;
	void SyncLight_(float intensity) noexcept;

	Glow* glow_{ nullptr };
	DirectX::XMFLOAT3 center_{ 0.0f, 0.0f, 0.0f };
	// 主体色和素材色。播放时每帧只改强度。
	DirectX::XMFLOAT4 innerColor_{ 1.0f, 1.0f, 1.0f, 1.0f };
	DirectX::XMFLOAT4 outerColor_{ 1.0f, 1.0f, 1.0f, 1.0f };
	float coverRadius_{ 0.0f };
	float age_{ 0.0f };
	bool playing_{ false };
	// 已经过了上升段。峰值只报告一次。
	bool peakArmed_{ false };
	bool peakPending_{ false };
	std::optional<std::uint32_t> light_{};

	// 升到最亮的秒数，以及之后淡出的秒数。
	static constexpr float kRise_{ 0.35f };
	static constexpr float kFade_{ 0.6f };
	// 着色器 b11 的 w。加法混合加到画面上的亮度。
	static constexpr float kGlowPeak_{ 1.5f };
	// 借来的灯。半径停在点阴影远平面 100 里，近处的壳收得到光。
	static constexpr float kLightPeak_{ 8.0f };
	static constexpr float kLightRadius_{ 100.0f };
	static constexpr float kAttConst_{ 1.0f };
	static constexpr float kAttLin_{ 0.01f };
	static constexpr float kAttQuad_{ 0.0015f };

public:
	// 升到最亮的秒数。两颗球收到中心用同一段时间。
	[[nodiscard]] static constexpr float RiseSeconds() noexcept { return kRise_; }
};
