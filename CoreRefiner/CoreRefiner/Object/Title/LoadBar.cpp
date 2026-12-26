#include "LoadBar.h"

#include "BindableCommon.h"
#include "Channels.h"
#include "Cube.h"
#include "Drawable.h"
#include "RenderGraph.h"

#include <algorithm>

namespace
{
	// 整条进度条的中心。镜头在 (0, 0, -30) 朝向原点，这条在镜头前方、原点灯的另一侧，朝向镜头的面能被照到。
	constexpr DirectX::XMFLOAT3 kCenter{ 0.0f, -3.0f, 16.0f };
	// 外框的宽、高、厚。单位是世界长度。
	constexpr float kWidth = 40.0f;
	constexpr float kHeight = 5.0f;
	constexpr float kDepth = 0.9f;
	// 框边的厚度。上下左右同一份。
	constexpr float kBorder = 0.8f;
	// 框内缘到填充的空隙。四边同一份，走满后缝还在。
	constexpr float kGap = 1.2f;
	// 填充比外框略薄，影子能看出它嵌在框里。
	constexpr float kFillDepth = 0.7f;
}

// 一块白色实心方条。颜色用现成的受光着色器，影子用现成的点阴影深度。
class LoadBarBox : public Drawable
{
public:
	// gfx 是设备。网格是单位立方体，大小靠缩放。
	explicit LoadBarBox(Graphics& gfx)
	{
		using namespace Bind;
		namespace dx = DirectX;

		auto model = Cube::Make();
		// 单位立方体从 -0.5 到 0.5。宽高厚由 Place 的缩放写入，世界盒跟着这一块的位置走。
		SetLocalBounds({ -0.5f, -0.5f, -0.5f }, { 0.5f, 0.5f, 0.5f });
		const auto geometryTag = std::string("$loadbar.cube");
		pVertices = VertexBuffer::Resolve(gfx, geometryTag, model.vertices);
		pIndices = IndexBuffer::Resolve(gfx, geometryTag, model.indices);
		pTopology = Topology::Resolve(gfx, D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

		{
			// 颜色不进 lambertian。那条 pass 在界面之前，灰色会把进度条盖住。
			// titleText 在界面之后。这条 pass 默认关深度、开透明。方块有厚度，所以下面绑回深度比较和关闭混合。
			// 灰色已经画进颜色缓冲，进度条再画上去，仍在灰的前面。前后面靠深度分开。
			Technique shade("Shade", Chan::main);
			Step only("titleText");

			auto vs = VertexShader::Resolve(gfx, "SolidLit_VS.cso");
			only.AddBindable(InputLayout::Resolve(gfx, model.vertices.GetLayout(), *vs));
			only.AddBindable(std::move(vs));
			only.AddBindable(PixelShader::Resolve(gfx, "SolidLitShadow_PS.cso"));

			// 像素 b0。32 字节。和玩家身体同一份布局，这里整块是白的。
			struct PSColorConstant
			{
				// 材质色。白。
				dx::XMFLOAT3 color = { 1.0f, 1.0f, 1.0f };
				// 光泽。越大亮斑越窄。
				float specularGloss = 12.0f;
				// 高光颜色。
				dx::XMFLOAT3 specularColor = { 1.0f, 1.0f, 1.0f };
				// 高光权重。留一点，面才能看出受光。
				float specularWeight = 0.25f;
			} colorConst;
			static_assert(sizeof(PSColorConstant) == 32u);
			only.AddBindable(PixelConstantBuffer<PSColorConstant>::Resolve(gfx, colorConst, 0u));
			only.AddBindable(std::make_shared<TransformCbuf>(gfx));
			// 盖掉 titleText 的关深度。Off 是深度照常比较并写入，模板关闭。
			only.AddBindable(Stencil::Resolve(gfx, Stencil::Mode::Off));
			// 盖掉 titleText 的透明混合。false 是不透明。
			only.AddBindable(Blender::Resolve(gfx, false));
			only.AddBindable(Rasterizer::Resolve(gfx, false));
			shade.AddStep(std::move(only));
			AddTechnique(std::move(shade));
		}
		{
			// 写入点光源阴影图。只画深度。标题图没有平行光阴影 pass，这里不链 dirShadow。
			Technique map("PointShadow", Chan::shadow, true);
			Step draw("pointShadow");
			auto vs = VertexShader::Resolve(gfx, "Shadow_VS.cso");
			draw.AddBindable(InputLayout::Resolve(gfx, model.vertices.GetLayout(), *vs));
			draw.AddBindable(std::move(vs));
			draw.AddBindable(NullPixelShader::Resolve(gfx));
			draw.AddBindable(std::make_shared<TransformCbuf>(gfx));
			map.AddStep(std::move(draw));
			AddTechnique(std::move(map));
		}
	}

	// local 是相对整条进度条中心的位置。size 是世界尺寸。
	void Place(DirectX::XMFLOAT3 local, DirectX::XMFLOAT3 size) noexcept
	{
		SetPosition({ kCenter.x + local.x, kCenter.y + local.y, kCenter.z + local.z });
		SetScale(size);
	}

	DirectX::XMMATRIX GetTransformXM() const noexcept override
	{
		return trans.GetTransformXM();
	}
};

struct LoadBar::Pieces
{
	// gfx 是设备。rg 用来把五块都链上。
	Pieces(Graphics& gfx, Rgph::RenderGraph& rg)
		:
		left(gfx),
		right(gfx),
		top(gfx),
		bottom(gfx),
		fill(gfx)
	{
		left.LinkTechniques(rg);
		right.LinkTechniques(rg);
		top.LinkTechniques(rg);
		bottom.LinkTechniques(rg);
		fill.LinkTechniques(rg);
		Layout(0.0f);
	}

	// progress 是 0 到 1。外框不动，填充从左侧长出来。
	void Layout(float progress) noexcept
	{
		const float halfW = kWidth * 0.5f;
		const float halfH = kHeight * 0.5f;
		const float halfBorder = kBorder * 0.5f;
		const float innerW = kWidth - kBorder * 2.0f;
		// 填充再往里收一圈缝。上下左右都不贴框。
		const float holeW = kWidth - (kBorder + kGap) * 2.0f;
		const float holeH = kHeight - (kBorder + kGap) * 2.0f;

		left.Place({ -(halfW - halfBorder), 0.0f, 0.0f }, { kBorder, kHeight, kDepth });
		right.Place({ halfW - halfBorder, 0.0f, 0.0f }, { kBorder, kHeight, kDepth });
		top.Place({ 0.0f, halfH - halfBorder, 0.0f }, { innerW, kBorder, kDepth });
		bottom.Place({ 0.0f, -(halfH - halfBorder), 0.0f }, { innerW, kBorder, kDepth });

		const float fillW = holeW * progress;
		// 左对齐。中心在开孔左缘再往右半个填充宽度。开孔已经让出缝。
		fill.Place({ -holeW * 0.5f + fillW * 0.5f, 0.0f, 0.0f }, { fillW, holeH, kFillDepth });
		// 0 时不画填充，避免缩成 0 的方块。
		showFill = progress > 0.0f;
	}

	void Submit() const
	{
		const size_t channels = Chan::main | Chan::shadow;
		left.Submit(channels);
		right.Submit(channels);
		top.Submit(channels);
		bottom.Submit(channels);
		if (showFill)
		{
			fill.Submit(channels);
		}
	}

	// 左框。
	LoadBarBox left;
	// 右框。
	LoadBarBox right;
	// 上框。
	LoadBarBox top;
	// 下框。
	LoadBarBox bottom;
	// 中间的填充。宽度跟着进度。
	LoadBarBox fill;
	// 进度大于 0 才提交填充。
	bool showFill{ false };
};

LoadBar::LoadBar(Graphics& gfx, Rgph::RenderGraph& rg, Object_Type_Tag tag)
	:
	ObjectBase(tag),
	pieces_(std::make_unique<Pieces>(gfx, rg))
{}

LoadBar::~LoadBar() = default;

void LoadBar::Update(float dt)
{
	ObjectBase::Update(dt);
}

void LoadBar::Submit(void)
{
	if (pieces_ == nullptr)
	{
		return;
	}
	pieces_->Submit();
	ObjectBase::Submit();
}

void LoadBar::SetProgress(float progress) noexcept
{
	if (pieces_ == nullptr)
	{
		return;
	}
	const float clamped = std::clamp(progress, 0.0f, 1.0f);
	pieces_->Layout(clamped);
}

