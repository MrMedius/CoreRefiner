#include "GameRenderGraph.h"
#include "Sink.h"
#include "Source.h"
#include "RenderTarget.h"
#include "imgui/imgui.h"
#include <filesystem>

#include "BufferClearPass.h"
#include "DirectionalShadowPass.h"
#include "PointShadowPass.h"
#include "DepthPrePass.h"
#include "DepthHiPass.h"
#include "LambertianPass.h"
#include "SkyboxPass.h"
#include "LambertianTransparentPass.h"
#include "WireframePass.h"
#include "UIPass.h"
#include "Light/LightSourceCodex.h"

namespace Rgph
{
	GameRenderGraph::GameRenderGraph(Graphics& gfx)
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
			auto pass = std::make_unique<DirectionalShadowPass>(gfx, "dirShadow");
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
			auto pass = std::make_unique<LambertianPass>(gfx, "lambertian");
			pass->SetSinkLinkage("pointShadow", "pointShadow.map");
			pass->SetSinkLinkage("dirShadowMap", "dirShadow.map");
			pass->SetSinkLinkage("renderTarget", "clearRT.buffer");
			pass->SetSinkLinkage("depthStencil", "depthPre.depthStencil");
			AppendPass(std::move(pass));
		}
		{
			auto pass = std::make_unique<SkyboxPass>(gfx, "skybox");
			pass->SetSinkLinkage("renderTarget", "lambertian.renderTarget");
			pass->SetSinkLinkage("depthStencil", "lambertian.depthStencil");
			AppendPass(std::move(pass));
		}
		{
			auto pass = std::make_unique<LambertianTransparentPass>(gfx, "lambertianTrans");
			pass->SetSinkLinkage("pointShadow", "pointShadow.map");
			pass->SetSinkLinkage("dirShadowMap", "dirShadow.map");
			pass->SetSinkLinkage("renderTarget", "skybox.renderTarget");
			pass->SetSinkLinkage("depthStencil", "skybox.depthStencil");
			AppendPass(std::move(pass));
		}
		{
			auto pass = std::make_unique<WireframePass>(gfx, "wireframe");
			pass->SetSinkLinkage("renderTarget", "lambertianTrans.renderTarget");
			pass->SetSinkLinkage("depthStencil", "lambertianTrans.depthStencil");
			AppendPass(std::move(pass));
		}
		{
			auto pass = std::make_unique<UIPass>(gfx, "ui");
			pass->SetSinkLinkage("renderTarget", "wireframe.renderTarget");
			AppendPass(std::move(pass));
		}
		{
			// 颜色画完后再收层级深度。本帧只生成，下一帧才给遮挡判断用。
			auto pass = std::make_unique<DepthHiPass>(gfx, "depthHi");
			pass->SetSinkLinkage("depthMap", "depthPre.map");
			AppendPass(std::move(pass));
		}
		SetSinkTarget("backbuffer", "ui.renderTarget");

		// 设置需要算入深度图的通道。
		dynamic_cast<DepthPrePass&>(FindPassByName("depthPre")).AddOpaquePass(dynamic_cast<LambertianPass&>(FindPassByName("lambertian")));

		Finalize();

		// 设置需要查询深度层级遮挡剔除的通道。
		dynamic_cast<LambertianPass&>(FindPassByName("lambertian")).BindDepthHi(dynamic_cast<DepthHiPass&>(FindPassByName("depthHi")));
		dynamic_cast<LambertianTransparentPass&>(FindPassByName("lambertianTrans")).BindDepthHi(dynamic_cast<DepthHiPass&>(FindPassByName("depthHi")));
	}

	void GameRenderGraph::RenderWindows(Graphics& gfx)
	{
		RenderDumpsWindow(gfx);
	}

	void Rgph::GameRenderGraph::RenderDumpsWindow(Graphics& gfx)
	{
		if (ImGui::Begin("Dumps"))
		{
			if (ImGui::Button("Dump Directional Map"))
			{
				std::filesystem::create_directories("Dumps");
				DumpDirectionalShadowMap(gfx, "Dumps\\shadow_dir.png");
			}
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
	void Rgph::GameRenderGraph::BindMainCamera(Camera& cam)
	{
		dynamic_cast<DepthPrePass&>(FindPassByName("depthPre")).BindMainCamera(cam);
		dynamic_cast<LambertianPass&>(FindPassByName("lambertian")).BindMainCamera(cam);
		dynamic_cast<SkyboxPass&>(FindPassByName("skybox")).BindMainCamera(cam);
		dynamic_cast<LambertianTransparentPass&>(FindPassByName("lambertianTrans")).BindMainCamera(cam);
		dynamic_cast<DirectionalShadowPass&>(FindPassByName("dirShadow")).BindMainCamera(cam);
	}
	void Rgph::GameRenderGraph::InvalidateDepthHi()
	{
		dynamic_cast<DepthHiPass&>(FindPassByName("depthHi")).Invalidate();
	}
	void Rgph::GameRenderGraph::DumpDirectionalShadowMap(Graphics& gfx, const std::string& path)
	{
		dynamic_cast<DirectionalShadowPass&>(FindPassByName("dirShadow")).DumpShadowMap(gfx, path);
	}
	void Rgph::GameRenderGraph::DumpPointShadowMap(Graphics& gfx, const std::string& path)
	{
		dynamic_cast<PointShadowPass&>(FindPassByName("pointShadow")).DumpShadowMap(gfx, path);
	}
	void Rgph::GameRenderGraph::DumpDepthMap(Graphics& gfx, const std::string& path)
	{
		dynamic_cast<DepthPrePass&>(FindPassByName("depthPre")).DumpDepthMap(gfx, path);
	}
	void Rgph::GameRenderGraph::DumpDepthHiMap(Graphics& gfx, const std::string& path)
	{
		dynamic_cast<DepthHiPass&>(FindPassByName("depthHi")).DumpHiMap(gfx, path);
	}

	// 描边模糊已经去掉。这一帧没有要跟着时间改的管线参数。
	void GameRenderGraph::Update(float dt) noxnd
	{
		(void)dt;
	}

	// 描边模糊已经去掉。交互不再加模糊半径。
	void Rgph::GameRenderGraph::Interaction()
	{
	}
}
