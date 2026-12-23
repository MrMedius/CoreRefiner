#include "TitleShell.h"

#include "BindableCommon.h"
#include "Channels.h"
#include "Lune.h"
#include "Framework/Helpers/Mathematics/Math.h"

namespace
{
	// 跨度 60 度。内外半径由构造传入。
	constexpr float kLonSpan = PI / 3.0f;
	// 这张不读时间。其余像素着色器当成天空，绑上 b1。
	const char* kLitShader = "TitleShell_PS.cso";

	// 侧面黑边要知道这一瓣的内外半径。补齐到 16 字节。
	struct ShellRadius
	{
		float inner;
		float outer;
		float pad[2];
	};
	static_assert(sizeof(ShellRadius) == 16u);
}

TitleShell_Shape::TitleShell_Shape(Graphics& gfx, float lonStart, float inner, float outer, const std::string& shaderName)
{
	using namespace Bind;

	// 经度 8 段，纬度 24 段。
	auto model = Lune::MakeShell(lonStart, kLonSpan, inner, outer, 8, 24);
	// 经度和半径已经烤进网格。用全部顶点收成本地盒，壳转动后世界盒再跟着转。
	{
		using Type = Dvtx::VertexLayout::ElementType;
		DirectX::XMFLOAT3 localMin = model.vertices[0].Attr<Type::Position3D>();
		DirectX::XMFLOAT3 localMax = localMin;
		for (size_t i = 1; i < model.vertices.Size(); ++i)
		{
			const DirectX::XMFLOAT3 p = model.vertices[i].Attr<Type::Position3D>();
			localMin.x = p.x < localMin.x ? p.x : localMin.x;
			localMin.y = p.y < localMin.y ? p.y : localMin.y;
			localMin.z = p.z < localMin.z ? p.z : localMin.z;
			localMax.x = p.x > localMax.x ? p.x : localMax.x;
			localMax.y = p.y > localMax.y ? p.y : localMax.y;
			localMax.z = p.z > localMax.z ? p.z : localMax.z;
		}
		SetLocalBounds(localMin, localMax);
	}
	// 同一条经度、两套半径不能共用一块网格。
	const auto geometryTag = "$titleShell." + std::to_string(lonStart) + "." + std::to_string(inner) + "." + std::to_string(outer);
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
		// 天空着色器读累计时间。实壁着色器改绑内外半径，侧面黑边用 b6。
		if (shaderName != kLitShader)
		{
			only.AddBindable(std::make_shared<TimeCbuf_PS>(gfx));
		}
		else
		{
			ShellRadius radii{};
			radii.inner = inner;
			radii.outer = outer;
			const std::string radiusTag = std::to_string(inner) + "." + std::to_string(outer);
			only.AddBindable(PixelConstantBuffer<ShellRadius>::Resolve(gfx, radii, 11u, radiusTag));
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
