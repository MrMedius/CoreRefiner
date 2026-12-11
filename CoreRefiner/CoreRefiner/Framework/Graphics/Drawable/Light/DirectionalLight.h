#pragma once
#include "Graphics.h"
#include "ConstantBuffers.h"
#include <cstddef>
#include <memory>

// --- 平行光 ---
// 全程序这一盏。像素 b2 在第一次 Bind 时创建。阴影矩阵在 b3，不放在这里。
class DirectionalLight
{
public:
	DirectionalLight();
	// 俯仰、偏航、箭头、颜色、强度、环境光、重置。不自己开窗口。
	void DrawControls() noexcept;
	// 颜色和强度回到初始值。俯仰和偏航都回到 -45。
	void Reset() noexcept;
	// 只改环境光强度。Reset 会回到初始的 0.15。
	void SetAmbientIntensity(float intensity) noexcept;
	// 上传方向、环境光颜色和强度、漫反射颜色和强度到像素 b2。
	void Bind(Graphics& gfx) const noexcept;
	// 光线前进方向。由俯仰和偏航算出来。
	DirectX::XMFLOAT3 GetDirection() const noexcept;
	// 当前环境光，已经乘过强度。点光源上传时抄进 ambientAll，着色器不再加一次。
	DirectX::XMFLOAT3 GetAmbient() const noexcept
	{
		return {
			cbData.ambient.x * cbData.ambientIntensity,
			cbData.ambient.y * cbData.ambientIntensity,
			cbData.ambient.z * cbData.ambientIntensity,
		};
	}

private:
	// 和 Light.hlsli 里的 DirectionalLightCBuf 逐项对齐。
	struct DirectionalLightCBuf
	{
		// 光线前进方向，世界空间。
		alignas(16) DirectX::XMFLOAT3 direction;
		// 环境光颜色。
		alignas(16) DirectX::XMFLOAT3 ambient;
		// 环境光强度。乘在颜色上，占 ambient 后面空着的 4 字节。
		float ambientIntensity;
		// 光的颜色。
		alignas(16) DirectX::XMFLOAT3 diffuseColor;
		// 强度。
		float diffuseIntensity;
	};

	static_assert(sizeof(DirectionalLightCBuf) == 48u);
	static_assert(offsetof(DirectionalLightCBuf, ambientIntensity) == 28u);
	static_assert(offsetof(DirectionalLightCBuf, diffuseIntensity) == 44u);

	// 俯仰 0 朝正下，偏航 0 朝世界 -Z。
	DirectX::XMFLOAT3 DirectionFromAngles_() const noexcept;
	// 箭头指向光线前进的方向。
	void DrawDirectionArrow_() const noexcept;

	// 初始的方向、颜色和强度。
	DirectionalLightCBuf home;
	// 窗口里正在改的那一份。
	DirectionalLightCBuf cbData;
	// 像素 b2。第一次 Bind 时创建。
	mutable std::unique_ptr<Bind::PixelConstantBuffer<DirectionalLightCBuf>> cbuf_;
	// 离开正下方的倾角，单位是度。0 朝正下。
	float pitch_{ 0.0f };
	// 水平朝向，单位是度。0 往世界 -Z。正值转向世界 +X。
	float yaw_{ 0.0f };
};
