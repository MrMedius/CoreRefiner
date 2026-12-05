#pragma once
#include "Graphics.h"
#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <DirectXMath.h>

class DirectionalLight;

namespace Bind
{
	template<typename C>
	class PixelConstantBuffer;
}

// 光源登记处。平行光、点光源、以后的聚光灯都从这里提交。
// 平行光在像素 b2，多盏点光源在像素 b4，可以同时绑定。旧的单盏 PointLight 仍占 b2。
class LightSourceCodex
{
public:
	// --- 通用 ---

	static LightSourceCodex& Get() noexcept;
	~LightSourceCodex();

	LightSourceCodex(const LightSourceCodex&) = delete;
	LightSourceCodex& operator=(const LightSourceCodex&) = delete;

	// 点光源最多这么多盏。
	static constexpr std::uint32_t kPointMax_{ 64u };
	// 同时投影的点光源最多这么多盏。
	static constexpr std::uint32_t kShadowCasterMax_{ 4u };
	// shadowSlot 等于这个值时，这盏灯只照亮，不投影。
	static constexpr std::uint32_t kNoShadow_{ 0xFFFFFFFFu };

	// --- 平行光 ---

	// 把登记处自己的平行光绑到像素 b2。第一次调用时把它造出来。离开场景也不删。
	void BindDirectional(Graphics& gfx) const noexcept;
	// 登记处这盏灯的光线前进方向，给平行光阴影 pass 用。不是像素 b2 的缓冲本身。
	DirectX::XMFLOAT3 GetDirection() const noexcept;
	// 打开调试窗口，改登记处这盏灯的俯仰、偏航、颜色、强度、环境光。
	void SpawnControlWindow() noexcept;

	// --- 点光 ---

	// 和 Light.hlsli 里的 PointLightItem 逐项对齐。48 字节，没有空位。位置在上传时改成观察空间。
	struct PointLightItem
	{
		// 观察空间位置。
		DirectX::XMFLOAT3 viewLightPos{};
		// 最远距离。超出的像素这盏灯不算。
		float radius{ 1.0f };
		// 光的颜色。高光也用它。
		DirectX::XMFLOAT3 diffuseColor{ 1.0f, 1.0f, 1.0f };
		// 强度。高光也用它。
		float diffuseIntensity{ 1.0f };
		// 半径以内的衰减：常数项、一次项、二次项。
		float attConst{ 0.3f };
		float attLin{ 0.03f };
		float attQuad{ 0.00001f };
		// 阴影编号。0 到 3 是投影的那一盏，kNoShadow_ 表示只照亮。
		std::uint32_t shadowSlot{ kNoShadow_ };
	};

	// 上传给像素 b4 的整块缓冲。开头 16 字节，64 盏共 3088 字节。
	struct PointLightsCBuf
	{
		// 这一帧还在用的盏数。后面的数组只读到这里。
		std::uint32_t lightCount{ 0u };
		// 平行光环境光的备份。和 b2 一起算时不要再加一次。
		DirectX::XMFLOAT3 ambientAll{ 0.0f, 0.0f, 0.0f };
		PointLightItem lights[kPointMax_]{};
	};

	// 借一盏点光源。满了返回空。新灯在原点，白色，强度 1，半径 1，不投影，衰减 0.3、0.03、0.00001。
	std::optional<std::uint32_t> AcquirePoint() noexcept;
	// index 是 AcquirePoint 返回的编号。position 是世界坐标。castsShadow 为真时尽量分一个 0 到 3 的阴影编号。
	void SetPoint(
		std::uint32_t index,
		DirectX::XMFLOAT3 position,
		DirectX::XMFLOAT3 diffuseColor,
		float diffuseIntensity,
		float radius,
		float attConst,
		float attLin,
		float attQuad,
		bool castsShadow) noexcept;
	// 归还这一盏，连同它的阴影编号。
	void ReleasePoint(std::uint32_t index) noexcept;
	// 归还全部点光源。平行光留着。
	void ClearPoints() noexcept;
	// 这一帧还借出的盏数。
	std::uint32_t PointCount() const noexcept;

	// 把还在用的点光源写进像素 b4。view 是画面摄像机的 GetMatrix()，不要传转置后的矩阵。
	// 和 BindDirectional 可以在同一次绘制里先后调用，槽不同，不会互相盖掉。
	void BindPoints(Graphics& gfx, DirectX::FXMMATRIX view) const noexcept;

private:
	LightSourceCodex() = default;

	// --- 平行光 ---

	// 第一次需要 Graphics 时造出登记处自己的平行光。
	void EnsureDirectional_(Graphics& gfx) const;

	// 登记处自己的平行光。场景不拥有它，离开场景也不删。
	mutable std::unique_ptr<DirectionalLight> ownedDirectional_;

	// --- 点光 ---

	// 点光源表里的一格。used 为真表示已经借出。位置保持世界坐标。
	struct Slot
	{
		bool used{ false };
		bool castsShadow{ false };
		DirectX::XMFLOAT3 position{ 0.0f, 0.0f, 0.0f };
		DirectX::XMFLOAT3 diffuseColor{ 1.0f, 1.0f, 1.0f };
		float diffuseIntensity{ 1.0f };
		float radius{ 1.0f };
		float attConst{ 0.3f };
		float attLin{ 0.03f };
		float attQuad{ 0.00001f };
		std::uint32_t shadowSlot{ kNoShadow_ };
	};

	// 给这一格找一个空着的阴影编号。四个都占着就保持 kNoShadow_。
	void AssignShadow_(Slot& slot) noexcept;
	// 第一次绑定前建好像素 b4 的点光源缓冲。
	void EnsurePoints_(Graphics& gfx) const;

	// 点光源表。下标就是借出的编号。
	std::array<Slot, kPointMax_> points_{};
	// 点光源的像素 b4。和平行光的 b2 不是同一块。
	mutable std::unique_ptr<Bind::PixelConstantBuffer<PointLightsCBuf>> pointsCbuf_;
};
