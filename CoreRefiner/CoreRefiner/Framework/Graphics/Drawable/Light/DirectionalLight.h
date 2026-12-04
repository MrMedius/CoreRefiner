#pragma once
#include "Graphics.h"
#include "ConstantBuffers.h"
#include "Framework/Window/ConditionalNoexcept.h"

// 一盏平行光。自己的像素常量缓冲绑在 b2，和点光源不会同时绑定。
class DirectionalLight
{
public:
	DirectionalLight(Graphics& gfx);
	// 打开调试窗口，改俯仰、偏航、颜色、强度、环境光、焦点和覆盖半径，并画出光线方向。
	void SpawnControlWindow() noexcept;
	// 俯仰和偏航回到 0，颜色和强度回到构造时的值。焦点回到原点，覆盖半径回到 40。
	void Reset() noexcept;
	// 算出正交投影，把这一份缓冲绑到像素 b2。
	void Bind(Graphics& gfx) const noexcept;
	// focus 是正交投影对准的世界坐标。
	void SetFocus(DirectX::XMFLOAT3 focus) noexcept;

private:
	// 和 DirectionalLight.hlsli 逐项对齐。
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
		// 正交视图投影。
		DirectX::XMMATRIX lightViewProj;
	};

	// 用当前方向、焦点和覆盖半径做正交的视图投影。
	DirectX::XMMATRIX ViewProj_() const noexcept;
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
	// 正交投影的中心。
	DirectX::XMFLOAT3 focus_{ 0.0f, 0.0f, 0.0f };
	// 覆盖范围的一半。视野宽高都是它的两倍。
	float radius_{ 40.0f };
	// 离开正下方的倾角，单位是度。0 朝正下，90 落到水平面。
	float pitch_{ 0.0f };
	// 水平朝向，单位是度。0 往世界 -Z，和战斗镜头同一侧。正值转向世界 +X，也就是画面右侧。
	float yaw_{ 0.0f };
};
