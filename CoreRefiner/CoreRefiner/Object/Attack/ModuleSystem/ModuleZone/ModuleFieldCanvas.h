#pragma once

#include "Canvas.h"
#include "Colors.h"
#include "Graphics.h"

#include <DirectXMath.h>


class ModuleFieldCanvas : public Canvas
{
public:
	static constexpr unsigned kMaxRings = 8u;
	static constexpr float kDefaultFieldSide = 300.0f;

	// 战斗扫描圈参数。布局和 ScanWaveFieldCombat_PS 的 b11 一致。
	struct Params
	{
		DirectX::XMFLOAT4 ringColor{ 1.0f, 1.0f, 0.31f, 1.0f };
		float thickness{ 0.01f };
		int ringCount{ 0 };
		float aspect{ 1.0f };
		float pad0{ 0.0f };
		DirectX::XMFLOAT4 rings[kMaxRings]{};
	};

	// 商店预览参数。布局和 ScanWaveFieldShop_PS 的 b11 一致。
	struct ShopParams
	{
		// 圆盘内部颜色。
		DirectX::XMFLOAT4 previewFill{};
		// 圆盘边缘和扩散环的颜色。
		DirectX::XMFLOAT4 previewEdge{};
		// xy 圆心（UV），z 最大半径（UV），w 当前环半径（UV）。z <= 0 表示关闭。
		DirectX::XMFLOAT4 previewCircle{};
		// 画布宽高比。
		float aspect{ 1.0f };
		// 预览线宽，UV 半宽。场地边长 300 时约 1 像素。
		float thickness{ 1.0f / kDefaultFieldSide };
		float pad0{ 0.0f };
		float pad1{ 0.0f };
	};

	ModuleFieldCanvas(Graphics& gfx, unsigned width, unsigned height, Color bgColor = Color(100u, 150u, 50u, 150u));
	~ModuleFieldCanvas() override = default;

	void ClearWaves() noexcept;

	void SetWavesLocal(
		const DirectX::XMFLOAT2* centers,
		const float* radii,
		unsigned count,
		float fieldSide = kDefaultFieldSide) noexcept;

	void SetRingColor(DirectX::XMFLOAT4 color) noexcept { params_.ringColor = color; }
	void SetThickness(float uvThickness) noexcept { params_.thickness = uvThickness; }

	// shop 为真时启用商店 Technique，并停用战斗 Technique。为假时反过来。
	void SetShopShader(bool shop) noexcept;

	// 关掉预览圆盘。战斗扫描圈不受影响。
	void ClearPreview() noexcept;

	// 按场内坐标写入预览圆盘。center 是圆心，maxRadius 是最大半径，ringRadius 是当前环半径。
	// ringRadius <= 0 时只画圆盘和边缘。fill 是圆盘颜色，edge 是边缘和环的颜色。
	void SetPreviewLocal(
		DirectX::XMFLOAT2 center,
		float maxRadius,
		float ringRadius,
		DirectX::XMFLOAT4 fill,
		DirectX::XMFLOAT4 edge,
		float fieldSide = kDefaultFieldSide) noexcept;

	[[nodiscard]] Params& GetParams() noexcept { return params_; }
	[[nodiscard]] const Params& GetParams() const noexcept { return params_; }

private:
	class ParamsCbuf;
	class ShopParamsCbuf;

	// 战斗扫描圈参数。
	Params params_{};
	// 商店预览参数。
	ShopParams shopParams_{};
	unsigned width_{ 0u };
	unsigned height_{ 0u };
};

static_assert(sizeof(ModuleFieldCanvas::Params) == 160, "ModuleFieldCanvas::Params must match ScanWaveFieldCombat_PS cbuffer");
static_assert(sizeof(ModuleFieldCanvas::ShopParams) == 64, "ModuleFieldCanvas::ShopParams must match ScanWaveFieldShop_PS cbuffer");