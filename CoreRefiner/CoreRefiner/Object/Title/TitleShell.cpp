#include "TitleShell.h"

#include "BindableCommon.h"
#include "Channels.h"
#include "Lune.h"
#include "Framework/Helpers/Mathematics/Math.h"

namespace
{
	// 内半径 95，外半径 100。跨度 60 度。
	constexpr float kInner = 80.0f;
	constexpr float kOuter = 100.0f;
	constexpr float kLonSpan = PI / 3.0f;
	// 这张不读时间。其余像素着色器当成天空，绑上 b1。
	const char* kLitShader = "TitleShell_PS.cso";
}

TitleShell_Shape::TitleShell_Shape(Graphics& gfx, float lonStart, const std::string& shaderName)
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
		only.AddBindable(PixelShader::Resolve(gfx, shaderName));
		// 天空着色器读累计时间。实壁着色器不读这一槽。
		if (shaderName != kLitShader)
		{
			only.AddBindable(std::make_shared<TimeCbuf_PS>(gfx));
		}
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
