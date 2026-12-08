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
	// 挂在实壁本地 +Z 上。0° 瓣的中心就在模型空间 +Z，半径 8，还在内壁前面。
	constexpr float kRadius = 8.0f;
	// 家位置镜头半径 30。投影近平面 0.5 处宽 1、高 9/16。
	// 距离 38 时，半个画面宽、五分之一画面高，和二维标题占屏一样。
	constexpr float kHomeDistance = 30.0f + kRadius;
	constexpr float kWidth = 0.5f * (1.0f / 0.5f) * kHomeDistance;
	constexpr float kHeight = 0.2f * ((9.0f / 16.0f) / 0.5f) * kHomeDistance;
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
			auto canvasTex = std::make_shared<CanvasTexture>(gfx);
			auto sampler = Sampler::Resolve(gfx, Sampler::Type::Point, Sampler::Address::Clamp);
			auto tcb = std::make_shared<TransformCbuf>(gfx);

			Technique shade("Shade", Chan::main);
			{
				Step only("titleText");
				auto vs = VertexShader::Resolve(gfx, "Canvas3D_VS.cso");
				only.AddBindable(canvasTex);
				only.AddBindable(sampler);
				only.AddBindable(InputLayout::Resolve(gfx, model.vertices.GetLayout(), *vs));
				only.AddBindable(std::move(vs));
				only.AddBindable(PixelShader::Resolve(gfx, "TitleText_PS.cso"));
				// 平面法线朝 -Z。双面，朝向球心的那一面一定画得出来。
				only.AddBindable(Rasterizer::Resolve(gfx, true));
				only.AddBindable(tcb);
				shade.AddStep(std::move(only));
			}
			AddTechnique(std::move(shade));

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
	};
}

TitleText::TitleText(Graphics& gfx, Rgph::RenderGraph& rg, Object_Type_Tag tag)
	:
	ObjectBase(tag)
{
	// 本地 +Z 指向瓣心。平面法线是 -Z，正好朝向球心。
	SetPosition({ 0.0f, 0.0f, kRadius });
	SetSize({ kWidth, kHeight, 1.0f });

	{
		auto plate = std::make_unique<Canvas3DRipples>(gfx, kTextWidth, kTextHeight);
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
