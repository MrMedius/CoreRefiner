#pragma once
#include "RenderGraph.h"
#include "Camera.h"

class Graphics;
class Camera;

namespace Rgph
{
	// 局内管线：阴影、深度预通道、Lambert、天空盒、线框、界面，最后生成层级深度。
	class GameRenderGraph : public RenderGraph
	{
	public:
		GameRenderGraph(Graphics& gfx);
		void RenderWindows(Graphics& gfx);
		
		void DumpDirectionalShadowMap(Graphics& gfx, const std::string& path);
		void DumpPointShadowMap(Graphics& gfx, const std::string& path);
		void DumpDepthMap(Graphics& gfx, const std::string& path);
		void DumpDepthHiMap(Graphics& gfx, const std::string& path);
		
		void BindMainCamera(Camera& cam);
		// 丢掉上一场景留下的层级图。下一帧遮挡查询视为不剔除。
		void InvalidateDepthHi();
		void Update(float dt) noxnd;
		void Interaction() override;
	private:
		// Debug 下的导出窗口。平行光、点光、预通道深度和层级深度放在一起。
		void RenderDumpsWindow(Graphics& gfx);
	};
}
