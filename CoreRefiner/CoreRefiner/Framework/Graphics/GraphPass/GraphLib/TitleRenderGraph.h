#pragma once
#include "RenderGraph.h"
#include "Camera.h"

#include <memory>

class Graphics;
class Camera;

namespace Bind
{
	class ShaderInputDepthStencil;
}

namespace Rgph
{
	// 开始页管线：点光源阴影、球壳、位置球、透明物体、线框、界面，最后单独画标题。
	class TitleRenderGraph : public RenderGraph
	{
	public:
		TitleRenderGraph(Graphics& gfx);
		~TitleRenderGraph();
		// 把主摄像机交给球壳、位置球、透明物体和标题。
		void BindMainCamera(Camera& cam);
		// Debug 下的阴影窗口。开始页没有平行光深度图。
		void RenderWindows(Graphics& gfx);
		// 把点光源立方体深度图按灯和面写成 png。path 末尾由调用方带上分隔。
		void DumpPointShadowMap(Graphics& gfx, const std::string& path);
		void Interaction() override {}
	private:
		// 不透明和透明 pass 都要一份平行光深度图。开始页不画平行光阴影，这张空图只用来接上那个输入。
		std::shared_ptr<Bind::ShaderInputDepthStencil> blankDirShadow_;
	};
}
