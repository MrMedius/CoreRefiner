#pragma once
#include "RenderGraph.h"
#include "Camera.h"

class Graphics;
class Camera;

namespace Rgph
{
	// 开始页管线：点光源阴影、球壳和窗口、界面，最后单独画标题。
	class TitleRenderGraph : public RenderGraph
	{
	public:
		TitleRenderGraph(Graphics& gfx);
		// 把主摄像机交给不透明绘制和标题。
		void BindMainCamera(Camera& cam);
		void Interaction() override {}
	};
}
