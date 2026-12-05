#pragma once
#include "Graphics.h"
#include "ConstantBuffers.h"
#include "Framework/Window/ConditionalNoexcept.h"

// 一盏平行光。自己的像素常量缓冲绑在 b2。阴影矩阵在 b3，不放在这里。多盏点光源在 b4，可以同时绑定。
class DirectionalLight
{
public:
	DirectionalLight(Graphics& gfx);
	// 打开调试窗口，改俯仰、偏航、颜色、强度、环境光，并画出光线方向。
	void SpawnControlWindow() noexcept;
	// 颜色和强度回到构造时的值。俯仰回到 45，偏航回到 135。
	void Reset() noexcept;
	// 把方向、环境光、颜色和强度绑到像素 b2。
	void Bind(Graphics& gfx) const noexcept;
	// 光线前进方向。由俯仰和偏航算出来，给平行光阴影 pass 用。
	DirectX::XMFLOAT3 GetDirection() const noexcept;
	// 当前环境光。登记处上传点光源时抄进 ambientAll。
	DirectX::XMFLOAT3 GetAmbient() const noexcept
	{
		return cbData.ambient;
	}

private:
	// 和 Light.hlsli 里的 DirectionalLightCBuf 逐项对齐。
	struct DirectionalLightCBuf
	{
		// 光线前进方向，世界空间。由俯仰和偏航算出来，不在窗口里直接改。
		alignas(16) DirectX::XMFLOAT3 direction;
		// 环境光。
		alignas(16) DirectX::XMFLOAT3 ambient;
		// 光的颜色。
		alignas(16) DirectX::XMFLOAT3 diffuseColor;
		// 强度。
		float diffuseIntensity;
	};

	// 俯仰 0 朝正下，偏航 0 朝世界 -Z。得到光线前进方向。
	DirectX::XMFLOAT3 DirectionFromAngles_() const noexcept;
	// 在调试窗口里画一根三维箭头。箭头指向光线前进的方向。
	void DrawDirectionArrow_() const noexcept;

	// 构造时的方向、颜色和强度。
	DirectionalLightCBuf home;
	// 窗口里正在改的那一份。
	DirectionalLightCBuf cbData;
	// 像素 b2。Bind 是 const，上传时仍要改这份缓冲，所以是 mutable。
	mutable Bind::PixelConstantBuffer<DirectionalLightCBuf> cbuf;
	// 离开正下方的倾角，单位是度。0 朝正下，90 落到水平面。
	float pitch_{ 0.0f };
	// 水平朝向，单位是度。0 往世界 -Z，和战斗镜头同一侧。正值转向世界 +X，也就是画面右侧。
	float yaw_{ 0.0f };
};
