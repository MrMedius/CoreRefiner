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
	// 外壳绕序本来朝外。三个方向都取正，和攻击球一样。Y 取负会把球翻成里朝外。
	model_Head.Transform(dx::XMMatrixScaling(size.x / 3.0f, size.y / 3.0f, size.z / 3.0f) * dx::XMMatrixTranslation(0.0f, size.y, 0.0f));
	// 单位球半径 1，先按尺寸的三分之一缩小，再沿 Y 抬高一个身高。本地盒包住抬高后的球。外形缩放保持 1。
	const float headRadiusX = size.x / 3.0f;
	const float headRadiusY = size.y / 3.0f;
	const float headRadiusZ = size.z / 3.0f;
	SetLocalBounds(
		{ -headRadiusX, size.y - headRadiusY, -headRadiusZ },
		{ headRadiusX, size.y + headRadiusY, headRadiusZ });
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

		// 像素 b0。32 字节。着色器这一步只读前 12 字节的材质色。
		struct PSColorConstant
		{
			// 头的材质色。
			dx::XMFLOAT3 color = { 1.0f, 0.0f, 0.0f };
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
	// 单位金字塔底半径 0.5、高从 -0.5 到 0.5。绕 X 转 180 度后尖朝下，再按尺寸放大。本地盒用底半径，能包住十棱底面。外形缩放保持 1。
	SetLocalBounds(
		{ -size.x * 0.5f, -size.y * 0.5f, -size.z * 0.5f },
		{ size.x * 0.5f, size.y * 0.5f, size.z * 0.5f });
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

		// 像素 b0。32 字节。着色器这一步只读前 12 字节的材质色。
		struct PSColorConstant
		{
			// 身体的材质色。
			dx::XMFLOAT3 color = { 1.0f, 1.0f, 1.0f };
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
	{
		// 写入点光源阴影图。只画深度，不采样阴影。
		Technique map{ "PointShadow", Chan::shadow, true };
		Step draw("pointShadow");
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