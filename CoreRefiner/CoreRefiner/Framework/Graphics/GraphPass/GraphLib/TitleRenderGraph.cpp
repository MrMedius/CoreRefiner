#include "TitleRenderGraph.h"

#include "BufferClearPass.h"
#include "PointShadowPass.h"
#include "TitleLitPass.h"
#include "TitleTextPass.h"
#include "UIPass.h"

namespace Rgph
{
	TitleRenderGraph::TitleRenderGraph(Graphics& gfx)
		:
		RenderGraph(gfx)
	{
		{
			auto pass = std::make_unique<BufferClearPass>("clearRT");
			pass->SetSinkLinkage("buffer", "$.backbuffer");
			AppendPass(std::move(pass));
		}
		{
			auto pass = std::make_unique<BufferClearPass>("clearDS");
			pass->SetSinkLinkage("buffer", "$.masterDepth");
			AppendPass(std::move(pass));
		}
		{
			auto pass = std::make_unique<PointShadowPass>(gfx, "pointShadow");
			AppendPass(std::move(pass));
		}
		{
			// 球壳和窗口。颜色和深度从清屏来，点阴影从 pointShadow 来。
			auto pass = std::make_unique<TitleLitPass>(gfx, "titleLit");
			pass->SetSinkLinkage("pointShadow", "pointShadow.map");
			pass->SetSinkLinkage("renderTarget", "clearRT.buffer");
			pass->SetSinkLinkage("depthStencil", "clearDS.buffer");
			AppendPass(std::move(pass));
		}
		{
			// 暗底和按钮画在球壳上面。界面 pass 只接颜色，不碰深度。
			auto pass = std::make_unique<UIPass>(gfx, "ui");
			pass->SetSinkLinkage("renderTarget", "titleLit.renderTarget");
			AppendPass(std::move(pass));
		}
		{
			// 标题画在界面之后。颜色接界面的结果，深度仍用球壳写下的那一份。
			auto pass = std::make_unique<TitleTextPass>(gfx, "titleText");
			pass->SetSinkLinkage("renderTarget", "ui.renderTarget");
			pass->SetSinkLinkage("depthStencil", "titleLit.depthStencil");
			AppendPass(std::move(pass));
		}
		SetSinkTarget("backbuffer", "titleText.renderTarget");

		Finalize();
	}

	void TitleRenderGraph::BindMainCamera(Camera& cam)
	{
		dynamic_cast<TitleLitPass&>(FindPassByName("titleLit")).BindMainCamera(cam);
		dynamic_cast<TitleTextPass&>(FindPassByName("titleText")).BindMainCamera(cam);
	}
}
