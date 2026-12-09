#pragma once
#include "RenderQueuePass.h"
#include "Sink.h"
#include "Source.h"
#include "Stencil.h"
#include "Blender.h"
#include "Camera.h"
#include "DepthStencil.h"

#include <cassert>

class Graphics;

namespace Rgph
{
	// 开始页的标题。画在界面之后。不比较深度，颜色盖在图标、玻璃和按钮上面。透明混合。
	// 点阴影在 pointShadow，不走这条 pass。没扫到的波纹和字外的透明像素由着色器丢掉。
	class TitleTextPass : public RenderQueuePass
	{
	public:
		TitleTextPass(Graphics& gfx, std::string name)
			:
			RenderQueuePass(std::move(name))
		{
			using namespace Bind;
			RegisterSink(DirectBufferSink<RenderTarget>::Make("renderTarget", renderTarget));
			RegisterSink(DirectBufferSink<DepthStencil>::Make("depthStencil", depthStencil));

			RegisterSource(DirectBufferSource<RenderTarget>::Make("renderTarget", renderTarget));
			RegisterSource(DirectBufferSource<DepthStencil>::Make("depthStencil", depthStencil));

			// 不比较、不写入深度。观赏阶段的标题不在这条 pass 里。pBlender 是 Alpha 混合。
			// BindAll 只做一次。每个物体绘制前再绑回来。
			pStencil = Stencil::Resolve(gfx, Stencil::Mode::DepthOff);
			pBlender = Blender::Resolve(gfx, true);
			AddBind(pStencil);
			AddBind(pBlender);
		}
		void BindMainCamera(const Camera& cam) noexcept
		{
			pMainCamera = &cam;
		}
		void Execute(Graphics& gfx) const noxnd override
		{
			assert(pMainCamera);
			pMainCamera->BindToGraphics(gfx);
			BindAll(gfx);
			for (const auto& job : jobs)
			{
				pStencil->Bind(gfx);
				pBlender->Bind(gfx);
				job.Execute(gfx);
			}
		}
	private:
		// 标题用的深度模板。界面打开时关掉深度。每个物体绘制前绑回。
		std::shared_ptr<Bind::Stencil> pStencil;
		// 标题用的混合。true 是 Alpha。每个物体绘制前绑回。
		std::shared_ptr<Bind::Blender> pBlender;
		const Camera* pMainCamera = nullptr;
	};
}
