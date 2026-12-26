#include "TitleRefineFlash.h"

#include "BindableCommon.h"
#include "Channels.h"
#include "Drawable.h"
#include "Light/LightSourceCodex.h"
#include "RenderGraph.h"
#include "Sphere.h"
#include "VisualComponent.h"

// 单位球。世界半径由物体缩放决定。只进 lambertianTrans。不写阴影。
class TitleRefineFlash::Glow : public Drawable
{
public:
	// 和 TitleRefineGlow_PS 的 b11 对齐，共 32 字节。inner 的 w 是强度。
	struct Color
	{
		DirectX::XMFLOAT4 inner{ 1.0f, 1.0f, 1.0f, 0.0f };
		DirectX::XMFLOAT4 outer{ 1.0f, 1.0f, 1.0f, 0.0f };
	};

	explicit Glow(Graphics& gfx)
	{
		using namespace Bind;

		auto model = Sphere::Make();
		// 单位球半径 1。世界半径由物体缩放写入，世界盒跟着缩放走。
		SetLocalBounds({ -1.0f, -1.0f, -1.0f }, { 1.0f, 1.0f, 1.0f });
		pVertices = VertexBuffer::Resolve(gfx, "$titleRefineGlow", model.vertices);
		pIndices = IndexBuffer::Resolve(gfx, "$titleRefineGlow", model.indices);
		pTopology = Topology::Resolve(gfx, D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

		Technique shade("Shade", Chan::main);
		{
			Step only("lambertianTrans");
			auto vs = VertexShader::Resolve(gfx, "ExecuteSphere_VS.cso");
			only.AddBindable(InputLayout::Resolve(gfx, model.vertices.GetLayout(), *vs));
			only.AddBindable(std::move(vs));
			only.AddBindable(PixelShader::Resolve(gfx, "TitleRefineGlow_PS.cso"));
			only.AddBindable(std::make_shared<ColorCbuf>(gfx, this));
			only.AddBindable(std::make_shared<TransformCbuf>(gfx));
			// 背面剔除。镜头在发光球外面。
			only.AddBindable(Rasterizer::Resolve(gfx, false));
			only.AddBindable(Blender::Resolve(gfx, Blender::Mode::Additive));
			shade.AddStep(std::move(only));
		}
		AddTechnique(std::move(shade));
	}

	DirectX::XMMATRIX GetTransformXM() const noexcept override
	{
		return trans.GetTransformXM();
	}

	void SetGlow(DirectX::XMFLOAT4 inner, DirectX::XMFLOAT4 outer) noexcept
	{
		color_.inner = inner;
		color_.outer = outer;
	}

	const Color& GetColor() const noexcept
	{
		return color_;
	}

private:
	// 这一只光自己的 b11。绘制时写下当前颜色和强度。
	class ColorCbuf : public Bind::Bindable
	{
	public:
		ColorCbuf(Graphics& gfx, const Glow* owner)
			:
			owner_(owner),
			buf_(gfx, Color{}, 11u)
		{}

		void Bind(Graphics& gfx) noxnd override
		{
			buf_.Update(gfx, owner_->GetColor());
			buf_.Bind(gfx);
		}

	private:
		const Glow* owner_;
		Bind::PixelConstantBuffer<Color> buf_;
	};

	Color color_{};
	static_assert(sizeof(Color) == 32u);
};

TitleRefineFlash::TitleRefineFlash(Graphics& gfx, Rgph::RenderGraph& rg, Object_Type_Tag tag)
	:
	ObjectBase(tag)
{
	auto glow = std::make_unique<Glow>(gfx);
	glow->LinkTechniques(rg);
	glow_ = glow.get();
	// 只画颜色。没有阴影步骤，通道里也不含 shadow。
	AddComponent<VisualComponent>(std::move(glow), Chan::main, false, true);
}

TitleRefineFlash::~TitleRefineFlash()
{
	ReleaseLight_();
}

void TitleRefineFlash::OnEnable(void)
{
	age_ = 0.0f;
	playing_ = false;
	peakArmed_ = false;
	peakPending_ = false;
	coverRadius_ = 0.0f;
	ReleaseLight_();
}

void TitleRefineFlash::Play(DirectX::XMFLOAT3 center, float coverRadius, DirectX::XMFLOAT4 inner, DirectX::XMFLOAT4 outer)
{
	center_ = center;
	coverRadius_ = coverRadius;
	innerColor_ = inner;
	outerColor_ = outer;
	age_ = 0.0f;
	peakArmed_ = false;
	peakPending_ = false;
	if (coverRadius_ <= 0.0f)
	{
		playing_ = false;
		ReleaseLight_();
		RequestDisable();
		return;
	}
	playing_ = true;
	SetPosition(center_);
	SetSize({ coverRadius_, coverRadius_, coverRadius_ });
	if (!light_.has_value())
	{
		light_ = LightSourceCodex::Get().Points().Acquire();
	}
}

bool TitleRefineFlash::ConsumePeak() noexcept
{
	if (!peakPending_)
	{
		return false;
	}
	peakPending_ = false;
	return true;
}

void TitleRefineFlash::ReleaseLight_() noexcept
{
	if (!light_.has_value())
	{
		return;
	}
	LightSourceCodex::Get().Points().Release(*light_);
	light_.reset();
}

void TitleRefineFlash::SyncLight_(float intensity) noexcept
{
	// 没借到灯也继续发光。炼成灯只照亮，不投影，不占立方体阴影名额。
	if (!light_.has_value())
	{
		return;
	}
	LightSourceCodex::Get().Points().Set(
		*light_,
		center_,
		{ 1.0f, 1.0f, 1.0f },
		intensity,
		kLightRadius_,
		kAttConst_,
		kAttLin_,
		kAttQuad_,
		false);
}

void TitleRefineFlash::Update(float dt)
{
	if (!playing_)
	{
		ObjectBase::Update(dt);
		return;
	}
	age_ += dt;
	// 过了上升段就准备报告一次峰值。淡出还要继续。
	if (!peakArmed_ && age_ >= kRise_)
	{
		peakArmed_ = true;
		peakPending_ = true;
	}
	if (age_ >= kRise_ + kFade_)
	{
		playing_ = false;
		ReleaseLight_();
		RequestDisable();
		ObjectBase::Update(dt);
		return;
	}
	float glow = kGlowPeak_;
	if (age_ < kRise_)
	{
		glow *= age_ / kRise_;
	}
	else
	{
		glow *= 1.0f - (age_ - kRise_) / kFade_;
	}
	SetPosition(center_);
	SetSize({ coverRadius_, coverRadius_, coverRadius_ });
	if (glow_ != nullptr)
	{
		// 强度写在主体色的 w。外圈只提供素材色。
		DirectX::XMFLOAT4 inner = innerColor_;
		inner.w = glow;
		DirectX::XMFLOAT4 outer = outerColor_;
		outer.w = 0.0f;
		glow_->SetGlow(inner, outer);
	}
	const float lightIntensity = kGlowPeak_ > 0.0f ? glow / kGlowPeak_ * kLightPeak_ : 0.0f;
	SyncLight_(lightIntensity);
	ObjectBase::Update(dt);
}

void TitleRefineFlash::Submit(void)
{
	if (!playing_)
	{
		return;
	}
	ObjectBase::Submit();
}

void TitleRefineFlash::Deactivate()
{
	playing_ = false;
	ReleaseLight_();
	ObjectBase::Deactivate();
}
