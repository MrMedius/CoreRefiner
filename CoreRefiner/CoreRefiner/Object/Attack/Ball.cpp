#include "Ball.h"
#include "Sphere.h"
#include "BindableCommon.h"
#include "AttackShadeCbuf.h"
#include "Channels.h"

void Ball::AppendColorId(std::uint32_t colorId)
{
	// colorId 是这一条的颜色编号。只写这一发共用的那一份。
	if (shade_ != nullptr)
	{
		shade_->AppendColorId(colorId);
	}
}

std::shared_ptr<Bind::AttackShadeCbuf> Ball::MakeShade_(Graphics& gfx)
{
	// 这一发的颜色编号。外层和内层拿同一个指针去绑定。
	return std::make_shared<Bind::AttackShadeCbuf>(gfx);
}

Ball_Shape::Ball_Shape(Graphics& gfx, DirectX::XMFLOAT3 size, std::shared_ptr<Bind::AttackShadeCbuf> shade)
{
	using namespace Bind;
	namespace dx = DirectX;

	auto model_Head = Sphere::Make();
	model_Head.Transform(dx::XMMatrixScaling(size.x, size.y, size.z));
	// 单位球半径 1，尺寸烤进网格。本地盒按烤进去的半径写。外层之后还会再乘物体缩放，世界盒会跟着变。
	SetLocalBounds(
		{ -size.x, -size.y, -size.z },
		{ size.x, size.y, size.z });
	const auto geometryTag = "$sphere." + std::to_string(size.x);

	pVertices = VertexBuffer::Resolve(gfx, geometryTag, model_Head.vertices);
	pIndices = IndexBuffer::Resolve(gfx, geometryTag, model_Head.indices);
	pTopology = Topology::Resolve(gfx, D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

	{
		Technique head{ "Shade", Chan::main };
		Step only("lambertian");

		auto pvs = VertexShader::Resolve(gfx, "Attack_VS.cso");
		only.AddBindable(InputLayout::Resolve(gfx, model_Head.vertices.GetLayout(), *pvs));
		only.AddBindable(std::move(pvs));

		only.AddBindable(PixelShader::Resolve(gfx, "Attack_PS.cso"));

		// 像素时间。Attack_PS 用 totalTime 转动竖条，寄存器 b1。
		only.AddBindable(std::make_shared<TimeCbuf_PS>(gfx));

		// 编号是这一发共用的。透明度是这一颗外形自己的，默认不透明。
		shade_ = std::move(shade);
		opacity_ = std::make_shared<AttackOpacityCbuf>(gfx);
		only.AddBindable(shade_);
		only.AddBindable(opacity_);

		only.AddBindable(std::make_shared<TransformCbuf>(gfx));
		only.AddBindable(Rasterizer::Resolve(gfx, false));

		head.AddStep(std::move(only));
		AddTechnique(std::move(head));
	}
	{
		// 写入平行光阴影图。用攻击球自己的顶点着色器，深度和看见的球对齐。不采样阴影。
		Technique map{ "DirShadow", Chan::shadow, true };
		Step draw("dirShadow");
		auto pvs = VertexShader::Resolve(gfx, "Attack_VS.cso");
		draw.AddBindable(InputLayout::Resolve(gfx, model_Head.vertices.GetLayout(), *pvs));
		draw.AddBindable(std::move(pvs));
		draw.AddBindable(NullPixelShader::Resolve(gfx));
		draw.AddBindable(std::make_shared<TransformCbuf>(gfx));
		map.AddStep(std::move(draw));
		AddTechnique(std::move(map));
	}
	{
		// 写入点光源阴影图。用攻击球自己的顶点着色器，深度和看见的球对齐。不采样阴影。
		Technique map{ "PointShadow", Chan::shadow, true };
		Step draw("pointShadow");
		auto pvs = VertexShader::Resolve(gfx, "Attack_VS.cso");
		draw.AddBindable(InputLayout::Resolve(gfx, model_Head.vertices.GetLayout(), *pvs));
		draw.AddBindable(std::move(pvs));
		draw.AddBindable(NullPixelShader::Resolve(gfx));
		draw.AddBindable(std::make_shared<TransformCbuf>(gfx));
		map.AddStep(std::move(draw));
		AddTechnique(std::move(map));
	}

	{
		// 外层变淡时改走这条。默认关掉，避免没变淡的球进透明通道。
		Technique fade{ "ShadeFade", Chan::main, false };
		Step only("lambertianTrans");

		auto pvs = VertexShader::Resolve(gfx, "Attack_VS.cso");
		only.AddBindable(InputLayout::Resolve(gfx, model_Head.vertices.GetLayout(), *pvs));
		only.AddBindable(std::move(pvs));
		only.AddBindable(PixelShader::Resolve(gfx, "Attack_PS.cso"));
		only.AddBindable(std::make_shared<TimeCbuf_PS>(gfx));
		only.AddBindable(shade_);
		only.AddBindable(opacity_);
		only.AddBindable(std::make_shared<TransformCbuf>(gfx));
		only.AddBindable(Rasterizer::Resolve(gfx, false));
		only.AddBindable(Blender::Resolve(gfx, true));

		fade.AddStep(std::move(only));
		AddTechnique(std::move(fade));
	}

}

void Ball_Shape::ClearColorIds() noexcept
{
	// 外形还没接上颜色缓冲时跳过。透明度一并收回不透明，并回到原来的绘制通道。
	if (shade_ != nullptr)
	{
		shade_->ClearColorIds();
	}
	SetOuterOpacity(1.0f);
}

void Ball_Shape::AppendColorId(std::uint32_t colorId)
{
	// colorId 是这一条的颜色编号。缓冲还没接上时跳过。
	if (shade_ != nullptr)
	{
		shade_->AppendColorId(colorId);
	}
}

void Ball_Shape::SetOuterOpacity(float opacity) noexcept
{
	if (opacity_ != nullptr)
	{
		opacity_->SetOpacity(opacity);
	}
	// fade 为真时这颗球改走透明通道，中心按视线变透。别的球仍用原来的不透明通道。
	const bool fade = opacity < 1.0f;
	for (Technique& tech : techniques)
	{
		if (tech.GetName() == "Shade")
		{
			tech.SetActiveState(!fade);
		}
		else if (tech.GetName() == "ShadeFade")
		{
			tech.SetActiveState(fade);
		}
	}
}

DirectX::XMMATRIX Ball_Shape::GetTransformXM() const noexcept
{
	return trans.GetTransformXM();
}