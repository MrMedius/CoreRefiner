#include "TitleText.h"

#include "BindableCommon.h"
#include "Canvas3D.h"
#include "Canvas3DRipples.h"
#include "CanvasTexture.h"
#include "Channels.h"
#include "Colors.h"
#include "UiCopy.h"
#include "Plane.h"
#include "RenderGraph.h"
#include "SpriteUVCbuf.h"
#include "TextCodex.h"
#include "VisualComponent.h"

#include <string>

namespace
{
	// 标题的平面大小。宽高比和屏幕一样。半径 50，厚度 1。
	constexpr float kBaseSize = 50.0f;
	constexpr float kWidth = 1.0f * (1.0f / 0.5f) * kBaseSize;
	constexpr float kHeight = 0.4f * ((9.0f / 16.0f) / 0.5f) * kBaseSize;
	// 往球心错开。先画后层，半透明的圈才能叠在实心字上。
	constexpr float kLayerGap = 0.2f;
	constexpr unsigned kTextWidth = SCREEN_WIDTH / 2u;
	constexpr unsigned kTextHeight = SCREEN_HEIGHT / 5u;

	void PaintBorder(Canvas& canvas)
	{
		const unsigned w = canvas.GetCanvasWidth();
		const unsigned h = canvas.GetCanvasHeight();
		if (w == 0u || h == 0u)
		{
			return;
		}
		for (unsigned x = 0u; x < w; ++x)
		{
			canvas.PutPixel(x, 0u, Colors::White);
			canvas.PutPixel(x, h - 1u, Colors::White);
		}
		for (unsigned y = 0u; y < h; ++y)
		{
			canvas.PutPixel(0u, y, Colors::White);
			canvas.PutPixel(w - 1u, y, Colors::White);
		}
	}

	void PaintText(Canvas& canvas, const std::string& text)
	{
		auto ctx = TextCodex::Get().BeginDraw();
		auto& rq = ctx.Request();
		rq.text = text;
		rq.canvasMode = Text::CanvasMode::Fixed;
		rq.clearMode = Text::ClearMode::Clear;
		rq.primaryFont = Text::FontSource::File(L"asset\\Fonts\\ZiKuXingQiuFeiYangTi-2.ttf");
		rq.style.fontSize = 100.0f;
		rq.style.paragraphAlign = DWRITE_PARAGRAPH_ALIGNMENT_CENTER;
		rq.style.textAlign = DWRITE_TEXT_ALIGNMENT_CENTER;
		rq.style.wordWrapEnabled = true;
		rq.maxWidthPx = static_cast<float>(canvas.GetCanvasWidth());
		rq.defaultColor = Colors::White;
		rq.backgroundColor = Colors::None;
		ctx.Render(canvas);
		// 字画完再描边。Clear 会先把画布清成透明。
		PaintBorder(canvas);
	}

	// techniques 是 protected。派生这一层才能清掉 Canvas3D 自带的 lambertian 和平行光阴影。
	class TitleSolidPlate : public Canvas3D
	{
	public:
		TitleSolidPlate(Graphics& gfx, unsigned width, unsigned height)
			:
			Canvas3D(gfx, width, height)
		{
			using namespace Bind;

			techniques.clear();

			auto model = Plane::Make();
			model.SetNormalsIndependentFlat();
			// 单位平面在 XY 上，从 -0.5 到 0.5。宽高由物体尺寸写入，世界盒跟着层的位置走。
			SetLocalBounds({ -0.5f, -0.5f, 0.0f }, { 0.5f, 0.5f, 0.0f });
			auto canvasTex = std::make_shared<CanvasTexture>(gfx);
			auto sampler = Sampler::Resolve(gfx, Sampler::Type::Point, Sampler::Address::Clamp);
			auto tcb = std::make_shared<TransformCbuf>(gfx);

			// 观赏走场景深度，准备才画到界面后面。一个步骤只能链一次，所以做成两套。
			auto addColor = [&](const char* techName, const char* passName, bool active, bool blend)
			{
				Technique tech(techName, Chan::main, active);
				Step only(passName);
				auto vs = VertexShader::Resolve(gfx, "Canvas3D_VS.cso");
				only.AddBindable(canvasTex);
				only.AddBindable(sampler);
				only.AddBindable(InputLayout::Resolve(gfx, model.vertices.GetLayout(), *vs));
				only.AddBindable(vs);
				only.AddBindable(PixelShader::Resolve(gfx, "TitleText_PS.cso"));
				// 平面法线朝 -Z。双面，朝向球心的那一面一定画得出来。
				only.AddBindable(Rasterizer::Resolve(gfx, true));
				only.AddBindable(tcb);
				// lambertian 默认不混合。字边还有一点透明，这里打开才和界面后的那一档一样。
				if (blend)
				{
					only.AddBindable(Blender::Resolve(gfx, true));
				}
				tech.AddStep(std::move(only));
				AddTechnique(std::move(tech));
			};
			addColor("Scene", "lambertian", true, true);
			addColor("Overlay", "titleText", false, false);

			// 实心字进点阴影。开始页没有平行光，不加 dirShadow。波纹用自己的阴影步骤。
			Technique map("ShadowMap", Chan::shadow, true);
			{
				Step draw("pointShadow");
				auto vs = VertexShader::Resolve(gfx, "ShadowAlpha_VS.cso");
				draw.AddBindable(InputLayout::Resolve(gfx, model.vertices.GetLayout(), *vs));
				draw.AddBindable(std::move(vs));
				draw.AddBindable(PixelShader::Resolve(gfx, "ShadowAlpha_PS.cso"));
				draw.AddBindable(canvasTex);
				draw.AddBindable(sampler);
				draw.AddBindable(tcb);
				draw.AddBindable(Rasterizer::Resolve(gfx, true));
				// b2 默认整张采样。不绑的话 uvScale 是 0，影子会采到同一个像素。
				draw.AddBindable(std::make_shared<SpriteUVCbuf>(gfx));
				map.AddStep(std::move(draw));
			}
			AddTechnique(std::move(map));
		}

		void SetAboveUi(bool above) noexcept
		{
			for (Technique& tech : techniques)
			{
				if (tech.GetName() == "Scene")
				{
					tech.SetActiveState(!above);
				}
				else if (tech.GetName() == "Overlay")
				{
					tech.SetActiveState(above);
				}
			}
		}
	};
}

TitleText::TitleText(Graphics& gfx, Rgph::RenderGraph& rg, Object_Type_Tag tag)
	:
	ObjectBase(tag)
{
	SetPosition({ 0.0f, 0.0f, 0.0f });
	SetSize({ kWidth, kHeight, 1.0f });

	{
		auto plate = std::make_unique<Canvas3DRipples>(gfx, kTextWidth, kTextHeight);
		// 单位平面在 XY 上，从 -0.5 到 0.5。宽高由物体尺寸写入，世界盒跟着层的位置走。
		plate->SetLocalBounds({ -0.5f, -0.5f, 0.0f }, { 0.5f, 0.5f, 0.0f });
		plate->LinkTechniques(rg);
		plate->GetParams().ringColor = (Colors::Kita - Color(0u, 0u, 0u, 50u)).ToFloat4();
		backRipple_ = plate.get();
		// 先加入的先提交。顺序是后、中、前。
		back_ = AddComponent<VisualComponent>(std::move(plate), Chan::main | Chan::shadow, false, true);
	}
	{
		auto plate = std::make_unique<TitleSolidPlate>(gfx, kTextWidth, kTextHeight);
		plate->LinkTechniques(rg);
		solidCanvas_ = plate.get();
		solid_ = AddComponent<VisualComponent>(std::move(plate), Chan::main | Chan::shadow, false, true);
	}
	{
		auto plate = std::make_unique<Canvas3DRipples>(gfx, kTextWidth, kTextHeight);
		// 单位平面在 XY 上，从 -0.5 到 0.5。宽高由物体尺寸写入，世界盒跟着层的位置走。
		plate->SetLocalBounds({ -0.5f, -0.5f, 0.0f }, { 0.5f, 0.5f, 0.0f });
		plate->LinkTechniques(rg);
		// 前层不改 ringColor，沿用默认绿色，和现在的 titleCanvasRipple 一样。
		frontCanvas_ = plate.get();
		front_ = AddComponent<VisualComponent>(std::move(plate), Chan::main | Chan::shadow, false, true);
	}

	RefreshText();
}

void TitleText::Update(float dt)
{
	ObjectBase::Update(dt);
	PlaceLayers_();
}

void TitleText::Submit(void)
{
	ObjectBase::Submit();
}

void TitleText::SetAboveUi(bool above) noexcept
{
	if (backRipple_ != nullptr)
	{
		backRipple_->SetAboveUi(above);
	}
	if (frontCanvas_ != nullptr)
	{
		static_cast<Canvas3DRipples*>(frontCanvas_)->SetAboveUi(above);
	}
	if (solid_ != nullptr)
	{
		if (TitleSolidPlate* plate = solid_->GetDrawableAs<TitleSolidPlate>())
		{
			plate->SetAboveUi(above);
		}
	}
}

void TitleText::RefreshText()
{
	if (solidCanvas_ == nullptr || frontCanvas_ == nullptr)
	{
		return;
	}
	const std::string text = GetUiCopy("title.name");
	PaintText(*solidCanvas_, text);
	PaintText(*frontCanvas_, text);
}

void TitleText::PlaceLayers_()
{
	using namespace DirectX;
	const XMFLOAT3 base = GetWorldPosition();
	const XMVECTOR baseV = XMLoadFloat3(&base);
	const float lenSq = XMVectorGetX(XMVector3LengthSq(baseV));
	const XMVECTOR towardOrigin = lenSq > 1e-8f
		? XMVectorNegate(XMVector3Normalize(baseV))
		: XMVectorSet(0.0f, 0.0f, -1.0f, 0.0f);

	VisualComponent* layers[3] = { back_, solid_, front_ };
	for (int i = 0; i < 3; ++i)
	{
		if (layers[i] == nullptr)
		{
			continue;
		}
		Drawable* plate = layers[i]->GetDrawable();
		if (plate == nullptr)
		{
			continue;
		}
		XMFLOAT3 pos{};
		XMStoreFloat3(&pos, XMVectorAdd(baseV, XMVectorScale(towardOrigin, kLayerGap * static_cast<float>(i))));
		plate->SetPosition(pos);
	}
}
