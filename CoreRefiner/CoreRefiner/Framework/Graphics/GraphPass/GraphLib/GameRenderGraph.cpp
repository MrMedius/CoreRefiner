#include "GameRenderGraph.h"
#include "Sink.h"
#include "Source.h"
#include "RenderTarget.h"
#include "imgui/imgui.h"
#include <filesystem>

#include "BufferClearPass.h"
#include "DirectionalShadowPass.h"
#include "PointShadowPass.h"
#include "LambertianPass.h"
#include "SkyboxPass.h"
#include "LambertianTransparentPass.h"
#include "WireframePass.h"
#include "UIPass.h"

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
			auto pass = std::make_unique<LambertianPass>(gfx, "lambertian");
			pass->SetSinkLinkage("pointShadow", "pointShadow.map");
			pass->SetSinkLinkage("dirShadowMap", "dirShadow.map");
			pass->SetSinkLinkage("renderTarget", "clearRT.buffer");
			pass->SetSinkLinkage("depthStencil", "clearDS.buffer");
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
		SetSinkTarget("backbuffer", "ui.renderTarget");

		Finalize();
	}

	void GameRenderGraph::RenderWindows(Graphics& gfx)
	{
		RenderShadowWindow(gfx);
	}

	void Rgph::GameRenderGraph::RenderShadowWindow(Graphics& gfx)
	{
		if (ImGui::Begin("Shadow"))
		{
			if (ImGui::Button("Dump Directional Map"))
			{
				namespace fs = std::filesystem;
				fs::create_directories("Dumps");

				DumpDirectionalShadowMap(gfx, "Dumps\\shadow_dir.png");
			}
			if (ImGui::Button("Dump Point Cubemap"))
			{
				namespace fs = std::filesystem;
				fs::create_directories("Dumps");

				DumpPointShadowMap(gfx, "Dumps\\shadow_point_");
			}
		}
		ImGui::End();
	}
	void Rgph::GameRenderGraph::BindMainCamera(Camera& cam)
	{
		dynamic_cast<LambertianPass&>(FindPassByName("lambertian")).BindMainCamera(cam);
		dynamic_cast<SkyboxPass&>(FindPassByName("skybox")).BindMainCamera(cam);
		dynamic_cast<LambertianTransparentPass&>(FindPassByName("lambertianTrans")).BindMainCamera(cam);
	}
	void Rgph::GameRenderGraph::BindShadowCamera(Camera& cam)
	{
		dynamic_cast<PointShadowPass&>(FindPassByName("pointShadow")).BindShadowCamera(cam);
		dynamic_cast<LambertianPass&>(FindPassByName("lambertian")).BindShadowCamera(cam);
		dynamic_cast<LambertianTransparentPass&>(FindPassByName("lambertianTrans")).BindShadowCamera(cam);
	}
	void Rgph::GameRenderGraph::BindDirectionalLight(const Camera& viewCam, DirectX::XMFLOAT3 direction)
	{
		dynamic_cast<DirectionalShadowPass&>(FindPassByName("dirShadow")).Bind(viewCam, direction);
	}
	void Rgph::GameRenderGraph::DumpDirectionalShadowMap(Graphics& gfx, const std::string& path)
	{
		dynamic_cast<DirectionalShadowPass&>(FindPassByName("dirShadow")).DumpShadowMap(gfx, path);
	}
	void Rgph::GameRenderGraph::DumpPointShadowMap(Graphics& gfx, const std::string& path)
	{
		dynamic_cast<PointShadowPass&>(FindPassByName("pointShadow")).DumpShadowMap(gfx, path);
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
