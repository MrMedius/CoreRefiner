#include "Canvas3DRipples.h"
#include "Plane.h"
#include "BindableCommon.h"
#include "CanvasTexture.h"
#include "Channels.h"

static_assert(sizeof(Canvas3DRipples::Params) == 48u);

// 像素 b11。布局和 Canvas2DRipples_PS 的 UiBackgroundParamsCBuf 一致。
class Canvas3DRipples::ParamsCbuf : public Bind::CloningBindable
{
public:
	explicit ParamsCbuf(Graphics& gfx, UINT slot = 11u)
	{
		if (!pPcbuf_)
			pPcbuf_ = std::make_unique<Bind::PixelConstantBuffer<Canvas3DRipples::Params>>(gfx, Canvas3DRipples::Params{}, slot);
	}
	void Bind(Graphics& gfx) noxnd override
	{
		assert(pOwner_ != nullptr);
		pPcbuf_->Update(gfx, pOwner_->params_);
		pPcbuf_->Bind(gfx);
	}
	void InitializeParentReference(const Drawable& parent) noexcept override
	{
		pOwner_ = static_cast<const Canvas3DRipples*>(&parent);
	}
	std::unique_ptr<CloningBindable> Clone() const noexcept override
	{
		return std::make_unique<ParamsCbuf>(*this);
	}
private:
	static std::unique_ptr<Bind::PixelConstantBuffer<Canvas3DRipples::Params>> pPcbuf_;
	const Canvas3DRipples* pOwner_ = nullptr;
};

std::unique_ptr<Bind::PixelConstantBuffer<Canvas3DRipples::Params>> Canvas3DRipples::ParamsCbuf::pPcbuf_;

Canvas3DRipples::Canvas3DRipples(Graphics& gfx, unsigned width, unsigned height)
	:
	Canvas(width, height)
{
	using namespace Bind;

	params_ = MakeDefaultParams(width, height);

	auto model = Plane::Make();
	const auto geometryTag = std::string("$canvas3d.ripples.") + std::to_string(width) + "x" + std::to_string(height);
	pVertices = VertexBuffer::Resolve(gfx, geometryTag, model.vertices);
	pIndices = IndexBuffer::Resolve(gfx, geometryTag, model.indices);
	pTopology = Topology::Resolve(gfx, D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

	auto tcb = std::make_shared<TransformCbuf>(gfx);
	auto canvasTex = std::make_shared<CanvasTexture>(gfx);
	auto timeCb = std::make_shared<TimeCbuf_PS>(gfx);
	auto paramCb = std::make_shared<ParamsCbuf>(gfx);

	// 颜色进 titleText。点阴影另一步，用同一套波纹丢弃，圈才会落在实壁上。
	Technique ripples("Ripples", Chan::main);
	{
		Step draw("titleText");

		draw.AddBindable(canvasTex);
		draw.AddBindable(Sampler::Resolve(gfx, Sampler::Type::Point, Sampler::Address::Clamp));

		auto pvs = VertexShader::Resolve(gfx, "Canvas3DRipples_VS.cso");
		draw.AddBindable(InputLayout::Resolve(gfx, model.vertices.GetLayout(), *pvs));
		draw.AddBindable(std::move(pvs));

		// 沿用二维波纹。没扫到的像素在那里 discard，深度写入时不会留下。
		draw.AddBindable(PixelShader::Resolve(gfx, "Canvas2DRipples_PS.cso"));

		draw.AddBindable(tcb);
		draw.AddBindable(timeCb);
		draw.AddBindable(paramCb);

		// Plane::Make 的法线朝 -Z。双面，哪一面朝向镜头都能看见。
		draw.AddBindable(Rasterizer::Resolve(gfx, true));

		ripples.AddStep(std::move(draw));
	}
	AddTechnique(std::move(ripples));

	// ShadowAlpha 只看贴图透明度。波纹底是白矩形，那样会投出整块板。
	// 这里改用波纹阴影着色器：没扫到的像素丢掉。前层还有字形遮罩，字外不写。
	Technique map("ShadowMap", Chan::shadow, true);
	{
		Step draw("pointShadow");
		auto pvs = VertexShader::Resolve(gfx, "Canvas3DRipples_VS.cso");
		draw.AddBindable(InputLayout::Resolve(gfx, model.vertices.GetLayout(), *pvs));
		draw.AddBindable(std::move(pvs));
		draw.AddBindable(PixelShader::Resolve(gfx, "Canvas3DRipples_Shadow_PS.cso"));
		draw.AddBindable(canvasTex);
		draw.AddBindable(Sampler::Resolve(gfx, Sampler::Type::Point, Sampler::Address::Clamp));
		draw.AddBindable(tcb);
		draw.AddBindable(timeCb);
		draw.AddBindable(paramCb);
		draw.AddBindable(Rasterizer::Resolve(gfx, true));
		map.AddStep(std::move(draw));
	}
	AddTechnique(std::move(map));
}

Canvas3DRipples::Params Canvas3DRipples::MakeDefaultParams(const unsigned width, const unsigned height) noexcept
{
	Params p{};
	if (width == 0u || height == 0u)
		return p;
	p.aspect = static_cast<float>(width) / static_cast<float>(height);
	return p;
}
