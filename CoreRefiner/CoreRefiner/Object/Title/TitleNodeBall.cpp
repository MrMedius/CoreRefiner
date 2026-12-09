#include "TitleNodeBall.h"

#include "BindableCommon.h"
#include "Canvas3D.h"
#include "CanvasTexture.h"
#include "Channels.h"
#include "Drawable.h"
#include "IconAtlas.h"
#include "Plane.h"
#include "Sphere.h"
#include "VisualComponent.h"

#include <memory>

// 单位球。世界半径由缩放决定。只进 lambertianTrans。不写阴影。
class TitleNodeBall::Glass : public Drawable
{
public:
	// 左右轮廓色。和 TitleNodeGlass_PS 的 b11 对齐，共 32 字节。w 不用。
	struct Colors
	{
		DirectX::XMFLOAT4 left{ 1.0f, 1.0f, 1.0f, 1.0f };
		DirectX::XMFLOAT4 right{ 1.0f, 1.0f, 1.0f, 1.0f };
	};

	explicit Glass(Graphics& gfx)
	{
		using namespace Bind;

		auto model = Sphere::Make();
		pVertices = VertexBuffer::Resolve(gfx, "$titleNodeGlass", model.vertices);
		pIndices = IndexBuffer::Resolve(gfx, "$titleNodeGlass", model.indices);
		pTopology = Topology::Resolve(gfx, D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

		Technique shade("Shade", Chan::main);
		{
			Step only("lambertianTrans");
			auto vs = VertexShader::Resolve(gfx, "TitleNodeGlass_VS.cso");
			only.AddBindable(InputLayout::Resolve(gfx, model.vertices.GetLayout(), *vs));
			only.AddBindable(std::move(vs));
			only.AddBindable(PixelShader::Resolve(gfx, "TitleNodeGlass_PS.cso"));
			only.AddBindable(std::make_shared<ColorCbuf>(gfx, this));
			only.AddBindable(std::make_shared<TransformCbuf>(gfx));
			// 背面剔除。镜头在球外，看得到朝外的那一面。
			only.AddBindable(Rasterizer::Resolve(gfx, false));
			only.AddBindable(Blender::Resolve(gfx, true));
			shade.AddStep(std::move(only));
		}
		AddTechnique(std::move(shade));
	}

	DirectX::XMMATRIX GetTransformXM() const noexcept override
	{
		return trans.GetTransformXM();
	}

	void SetColors(DirectX::XMFLOAT4 left, DirectX::XMFLOAT4 right) noexcept
	{
		colors_.left = left;
		colors_.right = right;
	}

	const Colors& GetColors() const noexcept
	{
		return colors_;
	}

private:
	// 每只球自己的 b11。绘制时写下当前左右颜色。
	class ColorCbuf : public Bind::Bindable
	{
	public:
		ColorCbuf(Graphics& gfx, const Glass* owner)
			:
			owner_(owner),
			buf_(gfx, Colors{}, 11u)
		{}

		void Bind(Graphics& gfx) noxnd override
		{
			buf_.Update(gfx, owner_->GetColors());
			buf_.Bind(gfx);
		}

	private:
		const Glass* owner_;
		Bind::PixelConstantBuffer<Colors> buf_;
	};

	Colors colors_{};
	static_assert(sizeof(Colors) == 32u);
};

// 球里的节点图标。和玻璃球共用一个物体的旋转。颜色进 lambertian，点阴影只留下图标形状。
class TitleNodeBall::Icon : public Canvas3D
{
public:
	// 节点图是 16×16。
	static constexpr unsigned kTexSize_{ 16u };

	explicit Icon(Graphics& gfx)
		:
		Canvas3D(gfx, kTexSize_, kTexSize_)
	{
		using namespace Bind;
		techniques.clear();
		Clear(Colors::None);

		auto model = Plane::Make();
		auto canvas = std::make_shared<CanvasTexture>(gfx);
		auto sampler = Sampler::Resolve(gfx, Sampler::Type::Point, Sampler::Address::Clamp);
		auto tcb = std::make_shared<TransformCbuf>(gfx);

		Technique shade("Shade", Chan::main);
		{
			Step only("lambertian");
			auto vs = VertexShader::Resolve(gfx, "TitleIcon_VS.cso");
			only.AddBindable(canvas);
			only.AddBindable(sampler);
			only.AddBindable(InputLayout::Resolve(gfx, model.vertices.GetLayout(), *vs));
			only.AddBindable(std::move(vs));
			only.AddBindable(PixelShader::Resolve(gfx, "TitleIcon_PS.cso"));
			// 双面。转到镜头背面时也能看见。
			only.AddBindable(Rasterizer::Resolve(gfx, true));
			only.AddBindable(tcb);
			shade.AddStep(std::move(only));
		}
		AddTechnique(std::move(shade));

		Technique map("ShadowMap", Chan::shadow, true);
		{
			Step draw("pointShadow");
			auto vs = VertexShader::Resolve(gfx, "Marker_VS.cso");
			draw.AddBindable(canvas);
			draw.AddBindable(sampler);
			draw.AddBindable(InputLayout::Resolve(gfx, model.vertices.GetLayout(), *vs));
			draw.AddBindable(std::move(vs));
			// 透明像素不写深度，影子是图标形状，不是一块方板。
			draw.AddBindable(PixelShader::Resolve(gfx, "ShadowClipTex_PS.cso"));
			draw.AddBindable(tcb);
			draw.AddBindable(Rasterizer::Resolve(gfx, true));
			map.AddStep(std::move(draw));
		}
		AddTechnique(std::move(map));
	}

	// fused 为假时整张画 primary。为真时左半 primary、右半 material。颜色用各自的种类色。
	void Show(ModuleNodeLabel primary, ModuleNodeLabel material, bool fused)
	{
		Clear(Colors::None);
		if (!fused)
		{
			IconAtlas::BlitIcon(*this, NodeIconAtlas::Get(primary), KindColor(primary));
			return;
		}
		IconAtlas::BlitIcon(*this, NodeIconAtlas::Get(primary), KindColor(primary), 0u, 8u);
		IconAtlas::BlitIcon(*this, NodeIconAtlas::Get(material), KindColor(material), 8u, 16u);
	}

	// 种类色。玻璃球的左右轮廓用同一份。
	static Color KindColor(ModuleNodeLabel label)
	{
		const std::size_t index = ToIndex(KindOf(label));
		if (index < ModuleNodeKindCount())
		{
			return ModuleNodeKindFill::kFill[index];
		}
		return ModuleNodeKindFill::kFill[ToIndex(ModuleNodeKind::Other)];
	}
};

TitleNodeBall::TitleNodeBall(Graphics& gfx, Rgph::RenderGraph& rg, Object_Type_Tag tag)
	:
	ObjectBase(tag)
{
	{
		auto glass = std::make_unique<Glass>(gfx);
		glass->LinkTechniques(rg);
		glass_ = glass.get();
		AddComponent<VisualComponent>(std::move(glass), Chan::main, false, true);
	}
	{
		auto icon = std::make_unique<Icon>(gfx);
		icon->LinkTechniques(rg);
		icon_ = icon.get();
		// 不跟着物体缩放。半宽要接近球半径，平面得单独放大。
		AddComponent<VisualComponent>(std::move(icon), Chan::main | Chan::shadow, false, false);
	}
	SetRadius(radius_);
}

void TitleNodeBall::SetRadius(float radius) noexcept
{
	radius_ = radius;
	SetSize({ radius, radius, radius });
	if (icon_ != nullptr)
	{
		const float width = radius * kIconScale_;
		icon_->SetScale({ width, width, 1.0f });
	}
}

void TitleNodeBall::Show(ModuleNodeLabel primary, ModuleNodeLabel material, bool fused)
{
	if (icon_ != nullptr)
	{
		icon_->Show(primary, material, fused);
	}
	if (glass_ == nullptr)
	{
		return;
	}
	const DirectX::XMFLOAT4 left = Icon::KindColor(primary).ToFloat4();
	const DirectX::XMFLOAT4 right = fused
		? Icon::KindColor(material).ToFloat4()
		: left;
	glass_->SetColors(left, right);
}

void TitleNodeBall::Update(float dt)
{
	yaw_ += kSpin_ * dt;
	SetRotation({ 0.0f, yaw_, 0.0f });
	ObjectBase::Update(dt);
}

void TitleNodeBall::Submit(void)
{
	ObjectBase::Submit();
}
