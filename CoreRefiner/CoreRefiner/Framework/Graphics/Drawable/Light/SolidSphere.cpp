#include "SolidSphere.h"
#include "BindableCommon.h"
#include "GraphicsThrowMacros.h"
#include "DynamicVertex.h"
#include "Sphere.h"
#include "Stencil.h"
#include "Channels.h"

SolidSphere::SolidSphere(Graphics& gfx, float radius, bool uniqueColor)
{
	using namespace Bind;
	namespace dx = DirectX;

	auto model = Sphere::Make();
	model.Transform(dx::XMMatrixScaling(radius, radius, radius));
	// 半径烤进网格。这只球的变换只有平移，世界盒跟着球心走。
	SetLocalBounds({ -radius, -radius, -radius }, { radius, radius, radius });
	const auto geometryTag = "$sphere." + std::to_string(radius);
	pVertices = VertexBuffer::Resolve(gfx, geometryTag, model.vertices);
	pIndices = IndexBuffer::Resolve(gfx, geometryTag, model.indices);
	pTopology = Topology::Resolve(gfx, D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

	{
		Technique solid{ Chan::main };
		Step only("lambertian");

		auto pvs = VertexShader::Resolve(gfx, "Solid_VS.cso");
		only.AddBindable(InputLayout::Resolve(gfx, model.vertices.GetLayout(), *pvs));
		only.AddBindable(std::move(pvs));

		only.AddBindable(PixelShader::Resolve(gfx, "Solid_PS.cso"));

		ColorConst colorConst{};
		// 像素 b0，材质色。单独颜色不进 Resolve，避免同半径的球共用一份缓冲。
		if (uniqueColor)
		{
			colorBuf_ = std::make_shared<PixelConstantBuffer<ColorConst>>(gfx, colorConst, 0u);
			only.AddBindable(colorBuf_);
		}
		else
		{
			only.AddBindable(PixelConstantBuffer<ColorConst>::Resolve(gfx, colorConst, 0u));
		}

		only.AddBindable(std::make_shared<TransformCbuf>(gfx));

		only.AddBindable(Rasterizer::Resolve(gfx, false));

		solid.AddStep(std::move(only));
		AddTechnique(std::move(solid));
	}
}

void SolidSphere::SetPos(DirectX::XMFLOAT3 pos) noexcept
{
	this->pos = pos;
}

void SolidSphere::SetColor(Graphics& gfx, DirectX::XMFLOAT3 color) noexcept
{
	if (colorBuf_ == nullptr)
	{
		return;
	}
	ColorConst colorConst{};
	colorConst.color = color;
	colorBuf_->Update(gfx, colorConst);
}

DirectX::XMMATRIX SolidSphere::GetTransformXM() const noexcept
{
	return DirectX::XMMatrixTranslation(pos.x, pos.y, pos.z);
}