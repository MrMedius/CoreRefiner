#pragma once
#include "Light/SolidSphere.h"
#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <DirectXMath.h>

class Graphics;

namespace Rgph
{
	class RenderGraph;
}

namespace Bind
{
	template<typename C>
	class PixelConstantBuffer;
}

// --- 点光 ---
// 全部点光源。收成像素 b4。和旧的单盏 PointLight 不是同一个类。
class PointLights
{
public:
	// 最多这么多盏。和着色器里的数组一样长。
	static constexpr std::uint32_t kPointMax_{ 64u };
	// 同时投影的点光源最多这么多盏。
	static constexpr std::uint32_t kShadowCasterMax_{ 4u };
	// shadowSlot 等于这个值时，这盏灯只照亮，不投影。
	static constexpr std::uint32_t kNoShadow_{ 0xFFFFFFFFu };

	PointLights() = default;
	~PointLights();

	PointLights(const PointLights&) = delete;
	PointLights& operator=(const PointLights&) = delete;

	// 像素 b4 里的一盏。48 字节。viewLightPos 是观察空间。
	struct PointLightItem
	{
		DirectX::XMFLOAT3 viewLightPos{};
		float radius{ 1.0f };
		DirectX::XMFLOAT3 diffuseColor{ 1.0f, 1.0f, 1.0f };
		float diffuseIntensity{ 1.0f };
		float attConst{ 0.3f };
		float attLin{ 0.03f };
		float attQuad{ 0.00001f };
		std::uint32_t shadowSlot{ kNoShadow_ };
	};

	// 像素 b4 整块。开头 16 字节，共 3088 字节。ambientAll 不要在和平行光一起算时再加。
	struct PointLightsCBuf
	{
		std::uint32_t lightCount{ 0u };
		DirectX::XMFLOAT3 ambientAll{ 0.0f, 0.0f, 0.0f };
		PointLightItem lights[kPointMax_]{};
	};

	// 编号下拉框和选中那一盏的调节项。
	void DrawControls() noexcept;
	// 借一盏。满了返回空。默认原点、白色、强度 1、半径 1、不投影。
	std::optional<std::uint32_t> Acquire() noexcept;
	// 写入世界位置和光照。不改小球开关。
	void Set(
		std::uint32_t index,
		DirectX::XMFLOAT3 position,
		DirectX::XMFLOAT3 diffuseColor,
		float diffuseIntensity,
		float radius,
		float attConst,
		float attLin,
		float attQuad,
		bool castsShadow) noexcept;
	// 归还这一盏。
	void Release(std::uint32_t index) noexcept;
	// 归还全部。
	void Clear() noexcept;
	// 还借出的盏数。
	std::uint32_t Count() const noexcept;

	// 一盏要画立方体阴影的灯。
	struct ShadowCaster
	{
		// 世界坐标。立方体六个面的中心。
		DirectX::XMFLOAT3 position{};
		// 0 到 3。深度数组里的第几个立方体。
		std::uint32_t shadowSlot{ kNoShadow_ };
	};
	// 写出还在投影的灯。返回写出的个数。
	std::uint32_t CopyShadowCasters(ShadowCaster* out, std::uint32_t capacity) const noexcept;

	// 点光源阴影常数。和 LightShadow.hlsli 的 b5 逐项对齐，共 64 字节。
	struct PointShadowCBuf
	{
		// 立方体阴影的近平面。
		float pointNear{ 0.5f };
		// 立方体阴影的远平面。
		float pointFar{ 100.0f };
		// 沿光线让出的世界距离，单位米。着色器再按深度对距离的变化把它换成深度偏差。
		float pointDepthBias{ 0.15f };
		// 沿朝外法线挪开的世界距离。
		float pointNormalBias{ 0.04f };
		// 镜头世界位置。和右、上轴一起把 viewLightPos 变回世界坐标。不放进 48 字节的 PointLightItem。
		DirectX::XMFLOAT3 cameraPos{};
		float cameraPosPad{ 0.0f };
		// 镜头右轴。取自视图矩阵的第一列，和顶点变换里的 camRight 相同。
		DirectX::XMFLOAT3 cameraRight{ 1.0f, 0.0f, 0.0f };
		float cameraRightPad{ 0.0f };
		// 镜头上轴。取自视图矩阵的第二列。
		DirectX::XMFLOAT3 cameraUp{ 0.0f, 1.0f, 0.0f };
		float cameraUpPad{ 0.0f };
	};

	// 上传像素 b4，并绑定像素 b5。view 用摄像机的 GetMatrix()，不要传转置后的。
	void Bind(Graphics& gfx, DirectX::FXMMATRIX view, DirectX::XMFLOAT3 ambientAll) const noexcept;
	// 记下设备和渲染图。换了一张图就把已经建好的球丢掉，下次提交再链到新图的 lambertian。
	void LinkMarkers(Graphics& gfx, Rgph::RenderGraph& rg) noexcept;
	// 只提交勾了小球的灯。只进主画面。
	void SubmitMarkers(Graphics& gfx);

private:
	// 表里的一盏。位置是世界坐标。
	struct Slot
	{
		void DrawControls() noexcept;
		void Acquire() noexcept;
		void Release() noexcept;
		void Apply(
			DirectX::XMFLOAT3 position,
			DirectX::XMFLOAT3 diffuseColor,
			float diffuseIntensity,
			float radius,
			float attConst,
			float attLin,
			float attQuad,
			bool castsShadow) noexcept;

		DirectX::XMFLOAT3 Position() const noexcept { return position_; }
		DirectX::XMFLOAT3 DiffuseColor() const noexcept { return diffuseColor_; }
		float DiffuseIntensity() const noexcept { return diffuseIntensity_; }
		// 光照距离，不是小球半径。
		float Radius() const noexcept { return radius_; }
		float AttConst() const noexcept { return attConst_; }
		float AttLin() const noexcept { return attLin_; }
		float AttQuad() const noexcept { return attQuad_; }
		bool CastsShadow() const noexcept { return castsShadow_; }
		std::uint32_t ShadowSlot() const noexcept { return shadowSlot_; }
		void SetShadowSlot(std::uint32_t shadowSlot) noexcept { shadowSlot_ = shadowSlot; }
		bool IsUsed() const noexcept { return used_; }
		bool ShowSphere() const noexcept { return showSphere_; }

		bool used_{ false };
		bool castsShadow_{ false };
		bool showSphere_{ false };
		DirectX::XMFLOAT3 position_{ 0.0f, 0.0f, 0.0f };
		DirectX::XMFLOAT3 diffuseColor_{ 1.0f, 1.0f, 1.0f };
		float diffuseIntensity_{ 1.0f };
		float radius_{ 1.0f };
		float attConst_{ 0.3f };
		float attLin_{ 0.03f };
		float attQuad_{ 0.00001f };
		std::uint32_t shadowSlot_{ kNoShadow_ };
	};

	// 找一个空着的 0 到 3。都占着就保持 kNoShadow_。
	void AssignShadow_(Slot& slot) noexcept;
	void EnsureBuffer_(Graphics& gfx) const;
	// 第一次绑定时建好像素 b5。
	void EnsureShadow_(Graphics& gfx) const;
	void EnsureMarker_(std::uint32_t index);

	// 下标就是借出的编号。
	std::array<Slot, kPointMax_> lights_{};
	// 窗口当前选中的编号。
	std::optional<std::uint32_t> controlPoint_{};
	// 像素 b4。
	mutable std::unique_ptr<Bind::PixelConstantBuffer<PointLightsCBuf>> pointsCbuf_;
	// 像素 b5。近、远、深度偏差、法线偏差。
	mutable std::unique_ptr<Bind::PixelConstantBuffer<PointShadowCBuf>> shadowCbuf_;
	// 小球网格半径。只标位置，不是光照半径。
	static constexpr float kMarkerRadius_{ 0.5f };
	Graphics* markerGfx_{ nullptr };
	Rgph::RenderGraph* markerRg_{ nullptr };
	std::array<std::unique_ptr<SolidSphere>, kPointMax_> markers_{};
};
