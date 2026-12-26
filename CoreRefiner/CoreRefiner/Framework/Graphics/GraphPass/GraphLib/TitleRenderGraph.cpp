#include "TitleRenderGraph.h"

#include "BufferClearPass.h"
#include "DepthPrePass.h"
#include "DepthHiPass.h"
#include "DepthStencil.h"
#include "LambertianPass.h"
#include "LambertianTransparentPass.h"
#include "PointShadowPass.h"
#include "Source.h"
#include "TitleLitPass.h"
#include "TitleTextPass.h"
#include "UIPass.h"
#include "WireframePass.h"
#include "imgui/imgui.h"

#include <filesystem>

namespace Rgph
{
	TitleRenderGraph::TitleRenderGraph(Graphics& gfx)
		:
		RenderGraph(gfx)
	{
		// 1x1，槽位 t4，和战斗里的平行光深度图同一个槽。标记球的着色器不读它。
		blankDirShadow_ = std::make_shared<Bind::ShaderInputDepthStencil>(gfx, 1u, 1u, 4u, Bind::DepthStencil::Usage::ShadowDepth);
		AddGlobalSource(DirectBindableSource<Bind::ShaderInputDepthStencil>::Make("blankDirShadow", blankDirShadow_));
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
			auto pass = std::make_unique<DepthPrePass>(gfx, "depthPre");
			AppendPass(std::move(pass));
		}
		{
			auto pass = std::make_unique<TitleLitPass>(gfx, "titleLit");
			pass->SetSinkLinkage("pointShadow", "pointShadow.map");
			pass->SetSinkLinkage("renderTarget", "clearRT.buffer");
			pass->SetSinkLinkage("depthStencil", "depthPre.depthStencil");
			AppendPass(std::move(pass));
		}
		{
			// 点光源的位置球。步骤名必须是 lambertian，和 SolidSphere 里写的一样。
			auto pass = std::make_unique<LambertianPass>(gfx, "lambertian");
			pass->SetSinkLinkage("pointShadow", "pointShadow.map");
			pass->SetSinkLinkage("dirShadowMap", "$.blankDirShadow");
			pass->SetSinkLinkage("renderTarget", "titleLit.renderTarget");
			pass->SetSinkLinkage("depthStencil", "titleLit.depthStencil");
			AppendPass(std::move(pass));
		}
		{
			// 玻璃球和炼成光。只读深度，开透明混合。平行光深度图用那张空的。
			auto pass = std::make_unique<LambertianTransparentPass>(gfx, "lambertianTrans");
			pass->SetSinkLinkage("pointShadow", "pointShadow.map");
			pass->SetSinkLinkage("dirShadowMap", "$.blankDirShadow");
			pass->SetSinkLinkage("renderTarget", "lambertian.renderTarget");
			pass->SetSinkLinkage("depthStencil", "lambertian.depthStencil");
			AppendPass(std::move(pass));
		}
		{
			// 视锥被挡住的那截线走这里。步骤名必须是 wireframe，和 Frustum 里写的一样。
			auto pass = std::make_unique<WireframePass>(gfx, "wireframe");
			pass->SetSinkLinkage("renderTarget", "lambertianTrans.renderTarget");
			pass->SetSinkLinkage("depthStencil", "lambertianTrans.depthStencil");
			AppendPass(std::move(pass));
		}
		{
			// 暗底和按钮画在线框上面。界面 pass 只接颜色，不碰深度。
			auto pass = std::make_unique<UIPass>(gfx, "ui");
			pass->SetSinkLinkage("renderTarget", "wireframe.renderTarget");
			AppendPass(std::move(pass));
		}
		{
			// 标题画在界面之后。颜色接界面的结果，深度仍用球壳写下的那一份。
			auto pass = std::make_unique<TitleTextPass>(gfx, "titleText");
			pass->SetSinkLinkage("renderTarget", "ui.renderTarget");
			pass->SetSinkLinkage("depthStencil", "titleLit.depthStencil");
			AppendPass(std::move(pass));
		}
		{
			// 颜色画完后再收层级深度。本帧只生成，下一帧才给遮挡判断用。
			auto pass = std::make_unique<DepthHiPass>(gfx, "depthHi");
			pass->SetSinkLinkage("depthMap", "depthPre.map");
			AppendPass(std::move(pass));
		}
		SetSinkTarget("backbuffer", "titleText.renderTarget");

		// 设置需要算入深度图的通道。
		dynamic_cast<DepthPrePass&>(FindPassByName("depthPre")).AddOpaquePass(dynamic_cast<TitleLitPass&>(FindPassByName("titleLit")));

		Finalize();

		// 设置需要查询深度层级遮挡剔除的通道。
		dynamic_cast<TitleLitPass&>(FindPassByName("titleLit")).BindDepthHi(dynamic_cast<DepthHiPass&>(FindPassByName("depthHi")));
		dynamic_cast<LambertianPass&>(FindPassByName("lambertian")).BindDepthHi(dynamic_cast<DepthHiPass&>(FindPassByName("depthHi")));
		dynamic_cast<LambertianTransparentPass&>(FindPassByName("lambertianTrans")).BindDepthHi(dynamic_cast<DepthHiPass&>(FindPassByName("depthHi")));
	}

	TitleRenderGraph::~TitleRenderGraph() = default;

	void TitleRenderGraph::BindMainCamera(Camera& cam)
	{
		dynamic_cast<DepthPrePass&>(FindPassByName("depthPre")).BindMainCamera(cam);
		dynamic_cast<TitleLitPass&>(FindPassByName("titleLit")).BindMainCamera(cam);
		dynamic_cast<LambertianPass&>(FindPassByName("lambertian")).BindMainCamera(cam);
		dynamic_cast<LambertianTransparentPass&>(FindPassByName("lambertianTrans")).BindMainCamera(cam);
		dynamic_cast<TitleTextPass&>(FindPassByName("titleText")).BindMainCamera(cam);
	}

	void TitleRenderGraph::InvalidateDepthHi()
	{
		dynamic_cast<DepthHiPass&>(FindPassByName("depthHi")).Invalidate();
	}

	void TitleRenderGraph::RenderWindows(Graphics& gfx)
	{
		RenderDumpsWindow(gfx);
	}

	void TitleRenderGraph::RenderDumpsWindow(Graphics& gfx)
	{
		if (ImGui::Begin("Dumps"))
		{
			if (ImGui::Button("Dump Point Cubemap"))
			{
				std::filesystem::create_directories("Dumps");
				DumpPointShadowMap(gfx, "Dumps\\shadow_point_");
			}
			if (ImGui::Button("Dump Depth Map"))
			{
				std::filesystem::create_directories("Dumps");
				DumpDepthMap(gfx, "Dumps\\depth.png");
			}
			if (ImGui::Button("Dump Depth Hi Map"))
			{
				std::filesystem::create_directories("Dumps");
				DumpDepthHiMap(gfx, "Dumps\\depth_hi_");
			}
		}
		ImGui::End();
	}

	void TitleRenderGraph::DumpPointShadowMap(Graphics& gfx, const std::string& path)
	{
		dynamic_cast<PointShadowPass&>(FindPassByName("pointShadow")).DumpShadowMap(gfx, path);
	}

	void TitleRenderGraph::DumpDepthMap(Graphics& gfx, const std::string& path)
	{
		dynamic_cast<DepthPrePass&>(FindPassByName("depthPre")).DumpDepthMap(gfx, path);
	}

	void TitleRenderGraph::DumpDepthHiMap(Graphics& gfx, const std::string& path)
	{
		dynamic_cast<DepthHiPass&>(FindPassByName("depthHi")).DumpHiMap(gfx, path);
	}
}
