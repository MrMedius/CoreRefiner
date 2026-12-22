#include "ModuleFieldCanvas.h"
#include "Plane.h"
#include "BindableCommon.h"
#include "CanvasTexture.h"
#include "Channels.h"
#include "Framework/Helpers/Mathematics/XMath.h"

#include <algorithm>
#include <cassert>

// ------------------------------------------------------------------
// ParamsCbuf
// ------------------------------------------------------------------
class ModuleFieldCanvas::ParamsCbuf : public Bind::CloningBindable
{
public:
	// slot 是像素寄存器。默认 b11，和 ScanWaveFieldCombat_PS 一致。
	explicit ParamsCbuf(Graphics& gfx, UINT slot = 11u)
	{
		if (!pPcbuf_)
		{
			pPcbuf_ = std::make_unique<Bind::PixelConstantBuffer<ModuleFieldCanvas::Params>>(
				gfx, ModuleFieldCanvas::Params{}, slot);
		}
	}

	void Bind(Graphics& gfx) noxnd override
	{
		assert(pOwner_ != nullptr);
		pPcbuf_->Update(gfx, pOwner_->params_);
		pPcbuf_->Bind(gfx);
	}

	void InitializeParentReference(const Drawable& parent) noexcept override
	{
		pOwner_ = static_cast<const ModuleFieldCanvas*>(&parent);
	}

	std::unique_ptr<CloningBindable> Clone() const noexcept override
	{
		return std::make_unique<ParamsCbuf>(*this);
	}

private:
	static std::unique_ptr<Bind::PixelConstantBuffer<ModuleFieldCanvas::Params>> pPcbuf_;
	const ModuleFieldCanvas* pOwner_ = nullptr;
};

std::unique_ptr<Bind::PixelConstantBuffer<ModuleFieldCanvas::Params>>
	ModuleFieldCanvas::ParamsCbuf::pPcbuf_;

// ------------------------------------------------------------------
// ShopParamsCbuf
// ------------------------------------------------------------------
class ModuleFieldCanvas::ShopParamsCbuf : public Bind::CloningBindable
{
public:
	// slot 是像素寄存器。默认 b11，和 ScanWaveFieldShop_PS 一致。
	explicit ShopParamsCbuf(Graphics& gfx, UINT slot = 11u)
	{
		if (!pPcbuf_)
		{
			pPcbuf_ = std::make_unique<Bind::PixelConstantBuffer<ModuleFieldCanvas::ShopParams>>(
				gfx, ModuleFieldCanvas::ShopParams{}, slot);
		}
	}

	void Bind(Graphics& gfx) noxnd override
	{
		assert(pOwner_ != nullptr);
		pPcbuf_->Update(gfx, pOwner_->shopParams_);
		pPcbuf_->Bind(gfx);
	}

	void InitializeParentReference(const Drawable& parent) noexcept override
	{
		pOwner_ = static_cast<const ModuleFieldCanvas*>(&parent);
	}

	std::unique_ptr<CloningBindable> Clone() const noexcept override
	{
		return std::make_unique<ShopParamsCbuf>(*this);
	}

private:
	static std::unique_ptr<Bind::PixelConstantBuffer<ModuleFieldCanvas::ShopParams>> pPcbuf_;
	const ModuleFieldCanvas* pOwner_ = nullptr;
};

std::unique_ptr<Bind::PixelConstantBuffer<ModuleFieldCanvas::ShopParams>>
	ModuleFieldCanvas::ShopParamsCbuf::pPcbuf_;

// ------------------------------------------------------------------
// ModuleFieldCanvas
// ------------------------------------------------------------------
ModuleFieldCanvas::ModuleFieldCanvas(Graphics& gfx, unsigned width, unsigned height, Color bgColor)
	:
	Canvas(width, height),
	width_(width),
	height_(height)
{
	using namespace Bind;

	params_.aspect = (height_ == 0u)
		? 1.0f
		: static_cast<float>(width_) / static_cast<float>(height_);
	params_.ringCount = 0;
	shopParams_.aspect = params_.aspect;
	shopParams_.thickness = 1.0f / kDefaultFieldSide;

	Clear(bgColor);
	NotifyPixelsChanged();

	auto model = Plane::Make2D(1, 1);
	const auto geometryTag = std::string("$module_field.")
		+ std::to_string(width) + "x" + std::to_string(height);
	pVertices = VertexBuffer::Resolve(gfx, geometryTag, model.vertices);
	pIndices = IndexBuffer::Resolve(gfx, geometryTag, model.indices);
	pTopology = Topology::Resolve(gfx, D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

	auto tcb = std::make_shared<Transform2DCbuf>(gfx);
	auto canvasTex = std::make_shared<CanvasTexture>(gfx);
	auto paramCb = std::make_shared<ParamsCbuf>(gfx);
	auto shopParamCb = std::make_shared<ShopParamsCbuf>(gfx);
	auto sampler = Sampler::Resolve(gfx, Sampler::Type::Point, Sampler::Address::Clamp);

	auto pvs = VertexShader::Resolve(gfx, "ScanWaveField_VS.cso");
	auto inputLayout = InputLayout::Resolve(gfx, model.vertices.GetLayout(), *pvs);

	// 战斗 Technique。默认启用。
	Technique ui("UI", Chan::ui);
	{
		Step draw("ui");

		draw.AddBindable(canvasTex);
		draw.AddBindable(sampler);
		draw.AddBindable(inputLayout);
		draw.AddBindable(pvs);
		draw.AddBindable(PixelShader::Resolve(gfx, "ScanWaveFieldCombat_PS.cso"));
		draw.AddBindable(tcb);
		draw.AddBindable(paramCb);

		ui.AddStep(std::move(draw));
	}
	AddTechnique(std::move(ui));

	// 商店 Technique。默认停用，进入整理后再打开。
	Technique shop("UIShop", Chan::ui, false);
	{
		Step draw("ui");

		draw.AddBindable(canvasTex);
		draw.AddBindable(sampler);
		draw.AddBindable(inputLayout);
		draw.AddBindable(pvs);
		draw.AddBindable(PixelShader::Resolve(gfx, "ScanWaveFieldShop_PS.cso"));
		draw.AddBindable(tcb);
		draw.AddBindable(shopParamCb);

		shop.AddStep(std::move(draw));
	}
	AddTechnique(std::move(shop));
}

void ModuleFieldCanvas::ClearWaves() noexcept
{
	params_.ringCount = 0;
	for (unsigned i = 0u; i < kMaxRings; ++i)
	{
		params_.rings[i] = DirectX::XMFLOAT4{ 0.0f, 0.0f, 0.0f, 0.0f };
	}
}

void ModuleFieldCanvas::SetWavesLocal(
	const DirectX::XMFLOAT2* centers,
	const float* radii,
	unsigned count,
	float fieldSide) noexcept
{
	ClearWaves();
	if (centers == nullptr || radii == nullptr || fieldSide <= 0.0f)
	{
		return;
	}

	const unsigned n = std::min(count, kMaxRings);
	const float invSide = 1.0f / fieldSide;
	for (unsigned i = 0u; i < n; ++i)
	{
		const Vec2 uv = V(centers[i]) * invSide;
		params_.rings[i] = DirectX::XMFLOAT4{
			uv.x,
			uv.y,
			radii[i] * invSide,
			0.0f
		};
	}
	params_.ringCount = static_cast<int>(n);
}

void ModuleFieldCanvas::SetShopShader(bool shop) noexcept
{
	for (Technique& tech : techniques)
	{
		if (tech.GetName() == "UI")
		{
			tech.SetActiveState(!shop);
		}
		else if (tech.GetName() == "UIShop")
		{
			tech.SetActiveState(shop);
		}
	}
}

void ModuleFieldCanvas::ClearPreview() noexcept
{
	shopParams_.previewFill = DirectX::XMFLOAT4{ 0.0f, 0.0f, 0.0f, 0.0f };
	shopParams_.previewEdge = DirectX::XMFLOAT4{ 0.0f, 0.0f, 0.0f, 0.0f };
	shopParams_.previewCircle = DirectX::XMFLOAT4{ 0.0f, 0.0f, 0.0f, 0.0f };
}

void ModuleFieldCanvas::SetPreviewLocal(
	DirectX::XMFLOAT2 center,
	float maxRadius,
	float ringRadius,
	DirectX::XMFLOAT4 fill,
	DirectX::XMFLOAT4 edge,
	float fieldSide) noexcept
{
	if (fieldSide <= 0.0f || maxRadius <= 0.0f)
	{
		ClearPreview();
		return;
	}

	// 和扫描圈同一套换算：场内坐标除以边长，得到 UV。
	const float invSide = 1.0f / fieldSide;
	const Vec2 uv = V(center) * invSide;
	shopParams_.previewFill = fill;
	shopParams_.previewEdge = edge;
	shopParams_.previewCircle = DirectX::XMFLOAT4{
		uv.x,
		uv.y,
		maxRadius * invSide,
		(ringRadius > 0.0f) ? (ringRadius * invSide) : 0.0f
	};
}
