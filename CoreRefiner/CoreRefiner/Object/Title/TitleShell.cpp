#include "TitleShell.h"

#include "BindableCommon.h"
#include "Channels.h"
#include "Lune.h"
#include "Framework/Helpers/Mathematics/Math.h"

namespace
{
	// 内半径。厚度是 1。跨度 60 度。
	constexpr float kInner = 20.0f;
	constexpr float kOuter = 21.0f;
	constexpr float kLonSpan = PI / 3.0f;
}

TitleShell_Shape::TitleShell_Shape(Graphics& gfx, float lonStart)
{
	using namespace Bind;

	// 经度 8 段，纬度 24 段。
	auto model = Lune::MakeShell(lonStart, kLonSpan, kInner, kOuter, 8, 24);
	const auto geometryTag = "$titleShell." + std::to_string(lonStart);
	pVertices = VertexBuffer::Resolve(gfx, geometryTag, model.vertices);
	pIndices = IndexBuffer::Resolve(gfx, geometryTag, model.indices);
	pTopology = Topology::Resolve(gfx, D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

	Technique shade("Shade", Chan::main);
	{
		Step only("titleLit");
		// 比实心顶点着色器多交出模型空间位置，合模线才能跟着瓣片转。
		auto vs = VertexShader::Resolve(gfx, "TitleShell_VS.cso");
		only.AddBindable(InputLayout::Resolve(gfx, model.vertices.GetLayout(), *vs));
		only.AddBindable(std::move(vs));
		only.AddBindable(PixelShader::Resolve(gfx, "TitleShell_PS.cso"));
		only.AddBindable(std::make_shared<TransformCbuf>(gfx));
		// 背面剔除。内壁从球心看是正面。
		only.AddBindable(Rasterizer::Resolve(gfx, false));
		shade.AddStep(std::move(only));
	}
	AddTechnique(std::move(shade));
}

DirectX::XMMATRIX TitleShell_Shape::GetTransformXM() const noexcept
{
	return trans.GetTransformXM();
}
