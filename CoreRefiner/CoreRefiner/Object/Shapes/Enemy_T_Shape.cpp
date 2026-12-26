#include "Enemy_T_Shape.h"
#include "Cube.h"
#include "BindableCommon.h"
#include "Channels.h"

namespace
{
	// 这只外形的颜色。像素常量和 GetMaterialColor 用同一份。
	constexpr DirectX::XMFLOAT3 kBodyColor_{ 0.0f, 0.5f, 0.0f };
}

Enemy_T_Shape::Enemy_T_Shape(Graphics& gfx, DirectX::XMFLOAT3 size)
{
	using namespace Bind;
	namespace dx = DirectX;

	auto model_Head = Cube::Make();
	model_Head.Transform(dx::XMMatrixScaling(size.x, size.y, size.z));
	// 单位立方体从 -0.5 到 0.5，尺寸烤进网格后，本地盒是半边长。外形缩放保持 1，世界盒只跟位置和朝向走。
	SetLocalBounds(
		{ -size.x * 0.5f, -size.y * 0.5f, -size.z * 0.5f },
		{ size.x * 0.5f, size.y * 0.5f, size.z * 0.5f });
	const auto geometryTag = "$cube." + std::to_string(size.x);

	pVertices = VertexBuffer::Resolve(gfx, geometryTag, model_Head.vertices);
	pIndices = IndexBuffer::Resolve(gfx, geometryTag, model_Head.indices);
	pTopology = Topology::Resolve(gfx, D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

	{
		Technique head{ "Shade", Chan::main };
		Step only("lambertian");

		// 受光实心。顶点交出世界坐标，像素按平行光算这一面的明暗。材质色仍是下面的 b0。
		auto pvs = VertexShader::Resolve(gfx, "SolidLit_VS.cso");
		only.AddBindable(InputLayout::Resolve(gfx, model_Head.vertices.GetLayout(), *pvs));
		only.AddBindable(std::move(pvs));

		// 受光并采样平行光阴影。
		only.AddBindable(PixelShader::Resolve(gfx, "SolidLitShadow_PS.cso"));

		// 像素 b0。32 字节。着色器这一步只读前 12 字节的材质色。
		struct PSColorConstant
		{
			// 身体的材质色。
			dx::XMFLOAT3 color = kBodyColor_;
			// 光泽。越大亮斑越窄。
			float specularGloss = 16.0f;
			// 高光颜色。
			dx::XMFLOAT3 specularColor = { 1.0f, 1.0f, 1.0f };
			// 高光权重。
			float specularWeight = 0.5f;
		} colorConst;
		static_assert(sizeof(PSColorConstant) == 32u);
		only.AddBindable(PixelConstantBuffer<PSColorConstant>::Resolve(gfx, colorConst, 0u));

		only.AddBindable(std::make_shared<TransformCbuf>(gfx));
		only.AddBindable(Rasterizer::Resolve(gfx, false));

		head.AddStep(std::move(only));
		AddTechnique(std::move(head));
	}
	{
		// 写入平行光阴影图。只画深度，不采样阴影。
		Technique map{ "DirShadow", Chan::shadow, true };
		Step draw("dirShadow");
		auto pvs = VertexShader::Resolve(gfx, "Shadow_VS.cso");
		draw.AddBindable(InputLayout::Resolve(gfx, model_Head.vertices.GetLayout(), *pvs));
		draw.AddBindable(std::move(pvs));
		draw.AddBindable(NullPixelShader::Resolve(gfx));
		draw.AddBindable(std::make_shared<TransformCbuf>(gfx));
		map.AddStep(std::move(draw));
		AddTechnique(std::move(map));
	}
	{
		// 写入点光源阴影图。只画深度，不采样阴影。
		Technique map{ "PointShadow", Chan::shadow, true };
		Step draw("pointShadow");
		auto pvs = VertexShader::Resolve(gfx, "Shadow_VS.cso");
		draw.AddBindable(InputLayout::Resolve(gfx, model_Head.vertices.GetLayout(), *pvs));
		draw.AddBindable(std::move(pvs));
		draw.AddBindable(NullPixelShader::Resolve(gfx));
		draw.AddBindable(std::make_shared<TransformCbuf>(gfx));
		map.AddStep(std::move(draw));
		AddTechnique(std::move(map));
	}

}

void Enemy_T_Shape::Update(float dt)
{
	trans.RotateDegreeToRad(1.0f, 1.0f, 1.0f);
}

DirectX::XMMATRIX Enemy_T_Shape::GetTransformXM() const noexcept
{
	return trans.GetTransformXM();
}

bool Enemy_T_Shape::GetMaterialColor(DirectX::XMFLOAT4& out) const noexcept
{
	out = { kBodyColor_.x, kBodyColor_.y, kBodyColor_.z, 1.0f };
	return true;
}