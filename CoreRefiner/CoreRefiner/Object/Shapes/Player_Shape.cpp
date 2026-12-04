#include "Player_Shape.h"
#include "Sphere.h"
#include "Pyramid.h"
#include "BindableCommon.h"
#include "Channels.h"

// HEAD
Player_Head::Player_Head(Graphics& gfx, DirectX::XMFLOAT3 size)
{
	using namespace Bind;
	namespace dx = DirectX;

	auto model_Head = Sphere::Make();
	// 球从外侧看是逆时针。Y 取负才把外壳翻成正面，否则头会被剔掉。
	model_Head.Transform(dx::XMMatrixScaling(size.x / 3.0f, -size.y / 3.0f, size.z / 3.0f) * dx::XMMatrixTranslation(0.0f, size.y, 0.0f));
	const auto geometryTag = "$sphere." + std::to_string(size.x);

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

		struct PSColorConstant
		{
			dx::XMFLOAT3 color = { 1.0f,0.0f,0.0f };
			float padding;
		} colorConst;
		// 像素 b0，材质色。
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
}

void Player_Head::Update(float dt)
{
	trans.RotateDegreeToRad(1.0f, 1.0f, 1.0f);
}

DirectX::XMMATRIX Player_Head::GetTransformXM() const noexcept
{
	return trans.GetTransformXM();
}


// BODY
Player_Body::Player_Body(Graphics& gfx, DirectX::XMFLOAT3 size)
{
	using namespace Bind;
	namespace dx = DirectX;

	auto model_Body = Pyramid::Make(std::nullopt, 10);
	// 先绕 X 转 180 度，尖朝下、底面朝上。旋转不翻转绕序。再按尺寸放大。
	model_Body.Transform(dx::XMMatrixRotationX(dx::XM_PI) * dx::XMMatrixScaling(size.x, size.y, size.z));
	const auto geometryTag = "$pyramid." + std::to_string(size.x);
	
	pVertices = VertexBuffer::Resolve(gfx, geometryTag, model_Body.vertices);
	pIndices = IndexBuffer::Resolve(gfx, geometryTag, model_Body.indices);
	pTopology = Topology::Resolve(gfx, D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

	{
		Technique body{ "Shade", Chan::main };
		Step only("lambertian");

		// 受光实心。顶点交出世界坐标，像素按平行光算这一面的明暗。材质色仍是下面的 b0。
		auto pvs = VertexShader::Resolve(gfx, "SolidLit_VS.cso");
		only.AddBindable(InputLayout::Resolve(gfx, model_Body.vertices.GetLayout(), *pvs));
		only.AddBindable(std::move(pvs));

		// 受光并采样平行光阴影。
		only.AddBindable(PixelShader::Resolve(gfx, "SolidLitShadow_PS.cso"));

		struct PSColorConstant
		{
			dx::XMFLOAT3 color = { 1.0f,1.0f,1.0f };
			float padding;
		} colorConst;
		// 像素 b0，材质色。
		only.AddBindable(PixelConstantBuffer<PSColorConstant>::Resolve(gfx, colorConst, 0u));

		only.AddBindable(std::make_shared<TransformCbuf>(gfx));
		only.AddBindable(Rasterizer::Resolve(gfx, false));

		body.AddStep(std::move(only));
		AddTechnique(std::move(body));
	}
	{
		// 写入平行光阴影图。只画深度，不采样阴影。
		Technique map{ "DirShadow", Chan::shadow, true };
		Step draw("dirShadow");
		auto pvs = VertexShader::Resolve(gfx, "Shadow_VS.cso");
		draw.AddBindable(InputLayout::Resolve(gfx, model_Body.vertices.GetLayout(), *pvs));
		draw.AddBindable(std::move(pvs));
		draw.AddBindable(NullPixelShader::Resolve(gfx));
		draw.AddBindable(std::make_shared<TransformCbuf>(gfx));
		map.AddStep(std::move(draw));
		AddTechnique(std::move(map));
	}
}

void Player_Body::Update(float dt)
{
	trans.RotateDegreeToRad(1.0f, 1.0f, 1.0f);
}

DirectX::XMMATRIX Player_Body::GetTransformXM() const noexcept
{
	return trans.GetTransformXM();
}