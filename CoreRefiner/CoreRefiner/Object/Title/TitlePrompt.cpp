#include "TitlePrompt.h"

#include "BindableCommon.h"
#include "Canvas3D.h"
#include "CanvasTexture.h"
#include "Channels.h"
#include "Colors.h"
#include "Plane.h"
#include "RenderGraph.h"
#include "SpriteUVCbuf.h"
#include "TextCodex.h"
#include "UiCopy.h"
#include "VisualComponent.h"

#include <cmath>
#include <string>

namespace
{
	// 比标题窄一条。单位平面再乘这个缩放。
	constexpr float kWidth = 120.0f;
	constexpr float kHeight = 15.0f;
	constexpr unsigned kTextWidth = 1200u;
	constexpr unsigned kTextHeight = 180u;
	// sin(经过的秒数)。幅度别顶到标题下沿。
	constexpr float kBobAmp = 2.5f;

	void PaintText(Canvas& canvas, const std::string& text)
	{
		auto ctx = TextCodex::Get().BeginDraw();
		auto& rq = ctx.Request();
		rq.text = text;
		rq.canvasMode = Text::CanvasMode::Fixed;
		rq.clearMode = Text::ClearMode::Clear;
		rq.primaryFont = Text::FontSource::File(L"asset\\Fonts\\ZiKuXingQiuFeiYangTi-2.ttf");
		rq.style.fontSize = 60.0f;
		rq.style.paragraphAlign = DWRITE_PARAGRAPH_ALIGNMENT_CENTER;
		rq.style.textAlign = DWRITE_TEXT_ALIGNMENT_CENTER;
		rq.style.wordWrapEnabled = true;
		rq.maxWidthPx = static_cast<float>(canvas.GetCanvasWidth());
		rq.defaultColor = Colors::White;
		rq.backgroundColor = Colors::None;
		ctx.Render(canvas);
	}

	// techniques 是 protected。清掉 Canvas3D 自带的 lambertian 和平行光阴影。
	// 开始页没有 dirShadow，挂上去会在取队列时抛掉。
	class PromptPlate : public Canvas3D
	{
	public:
		PromptPlate(Graphics& gfx, unsigned width, unsigned height)
			:
			Canvas3D(gfx, width, height)
		{
			using namespace Bind;

			techniques.clear();

			auto model = Plane::Make();
			model.SetNormalsIndependentFlat();
			// 单位平面在 XY 上，从 -0.5 到 0.5。宽高由物体尺寸写入，上下浮动后世界盒跟着位置走。
			SetLocalBounds({ -0.5f, -0.5f, 0.0f }, { 0.5f, 0.5f, 0.0f });
			auto canvasTex = std::make_shared<CanvasTexture>(gfx);
			auto sampler = Sampler::Resolve(gfx, Sampler::Type::Point, Sampler::Address::Clamp);
			auto tcb = std::make_shared<TransformCbuf>(gfx);

			// 只在观赏阶段提交，和玻璃球共用场景深度。准备阶段不画，所以不进 titleText。
			Technique shade("Scene", Chan::main, true);
			{
				Step only("lambertian");
				auto vs = VertexShader::Resolve(gfx, "Canvas3D_VS.cso");
				only.AddBindable(canvasTex);
				only.AddBindable(sampler);
				only.AddBindable(InputLayout::Resolve(gfx, model.vertices.GetLayout(), *vs));
				only.AddBindable(std::move(vs));
				// 不受光。透明像素丢掉，不会投出一块白牌。
				only.AddBindable(PixelShader::Resolve(gfx, "TitleText_PS.cso"));
				// 平面法线朝 -Z。双面，朝向原点的那一面一定画得出来。
				only.AddBindable(Rasterizer::Resolve(gfx, true));
				only.AddBindable(tcb);
				// lambertian 默认不混合。字边打开混合，深度仍由这条 pass 写入。
				only.AddBindable(Blender::Resolve(gfx, true));
				shade.AddStep(std::move(only));
			}
			AddTechnique(std::move(shade));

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

TitlePrompt::TitlePrompt(Graphics& gfx, Rgph::RenderGraph& rg, Object_Type_Tag tag)
	:
	ObjectBase(tag)
{
	SetSize({ kWidth, kHeight, 1.0f });

	auto plate = std::make_unique<PromptPlate>(gfx, kTextWidth, kTextHeight);
	plate->LinkTechniques(rg);
	canvas_ = plate.get();
	AddComponent<VisualComponent>(std::move(plate), Chan::main | Chan::shadow, false, true);

	RefreshText();
}

void TitlePrompt::SetHome(float x, float y, float z) noexcept
{
	homeX_ = x;
	homeY_ = y;
	homeZ_ = z;
	SetPosition({ x, y, z });
}

void TitlePrompt::Update(float dt)
{
	time_ += dt;
	const float bob = std::sin(time_) * kBobAmp;
	// 局部 +Y。旋转是 0 时就是世界上方。
	const XMFLOAT3 up = GetUp();
	SetPosition({ homeX_ + up.x * bob, homeY_ + up.y * bob, homeZ_ + up.z * bob });
	ObjectBase::Update(dt);
}

void TitlePrompt::Submit(void)
{
	ObjectBase::Submit();
}

void TitlePrompt::RefreshText()
{
	if (canvas_ == nullptr)
	{
		return;
	}
	PaintText(*canvas_, GetUiCopy("title.prompt"));
}
