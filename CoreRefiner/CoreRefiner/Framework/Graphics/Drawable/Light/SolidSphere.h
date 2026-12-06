#pragma once
#include "Drawable.h"
#include "ConstantBuffers.h"

class SolidSphere : public Drawable
{
public:
	// uniqueColor 为真时，颜色缓冲只属于这一颗球。改颜色不会改到别的球。
	SolidSphere(Graphics& gfx, float radius, bool uniqueColor = false);
	void SetPos(DirectX::XMFLOAT3 pos) noexcept;
	// 只对单独颜色的球有效。共用白色的球不改。
	void SetColor(Graphics& gfx, DirectX::XMFLOAT3 color) noexcept;
	DirectX::XMMATRIX GetTransformXM() const noexcept override;
private:
	// 像素 b0 的材质色。padding 用来补齐 16 字节。
	struct ColorConst
	{
		DirectX::XMFLOAT3 color{ 1.0f, 1.0f, 1.0f };
		float padding{ 0.0f };
	};

	// 球心的世界坐标。
	DirectX::XMFLOAT3 pos = { 1.0f, 1.0f, 1.0f };
	// 单独的颜色缓冲。共用白色时是空的。
	std::shared_ptr<Bind::PixelConstantBuffer<ColorConst>> colorBuf_;
};
