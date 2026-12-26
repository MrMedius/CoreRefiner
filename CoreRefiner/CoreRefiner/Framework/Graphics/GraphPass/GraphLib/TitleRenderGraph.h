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
	// 开始页管线：点光源阴影、深度预通道、球壳、位置球、透明物体、线框、界面、标题，最后生成层级深度。
	class TitleRenderGraph : public RenderGraph
	{
	public:
		TitleRenderGraph(Graphics& gfx);
		~TitleRenderGraph();
		// 把主摄像机交给球壳、位置球、透明物体和标题。
		void BindMainCamera(Camera& cam);
		// 丢掉上一场景留下的层级图。下一帧遮挡查询视为不剔除。
		void InvalidateDepthHi();
		// Debug 下打开导出窗口。开始页和加载页没有平行光深度图。
		void RenderWindows(Graphics& gfx);

		void DumpPointShadowMap(Graphics& gfx, const std::string& path);
		void DumpDepthMap(Graphics& gfx, const std::string& path);
		void DumpDepthHiMap(Graphics& gfx, const std::string& path);

		void Interaction() override {}
	private:
		// Debug 下的导出窗口。点光、预通道深度和层级深度放在一起。开始页没有平行光按钮。
		void RenderDumpsWindow(Graphics& gfx);
		// 不透明和透明 pass 都要一份平行光深度图。开始页不画平行光阴影，这张空图只用来接上那个输入。
		std::shared_ptr<Bind::ShaderInputDepthStencil> blankDirShadow_;
	};
}
