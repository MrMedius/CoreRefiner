#pragma once
#include "RenderGraph.h"
#include "Camera.h"

class Graphics;
class Camera;

namespace Rgph
{
	// 局内管线：阴影、Lambert、天空盒、线框，末尾 UIPass。
	class GameRenderGraph : public RenderGraph
	{
	public:
		GameRenderGraph(Graphics& gfx);
		void RenderWindows(Graphics& gfx);
		
		void DumpDirectionalShadowMap(Graphics& gfx, const std::string& path);
		void DumpPointShadowMap(Graphics& gfx, const std::string& path);
		void DumpDepthMap(Graphics& gfx, const std::string& path);
		
		void BindMainCamera(Camera& cam);
		void Update(float dt) noxnd;
		void Interaction() override;
	private:
		// Debug 下的导出窗口。平行光、点光和预通道深度放在一起。
		void RenderDumpsWindow(Graphics& gfx);
	};
}
