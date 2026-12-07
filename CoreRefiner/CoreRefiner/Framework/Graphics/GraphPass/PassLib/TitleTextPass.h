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
	// 开始页的标题。画在界面之后。比较深度，不写入。透明混合。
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

			// pStencil 只读深度、不写深度。pBlender 是 Alpha 混合。
			// BindAll 只做一次。每个物体绘制前再绑回来。
			pStencil = Stencil::Resolve(gfx, Stencil::Mode::DepthOnly);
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
		// 标题用的深度模板。比较深度，不写入。每个物体绘制前绑回。
		std::shared_ptr<Bind::Stencil> pStencil;
		// 标题用的混合。true 是 Alpha。每个物体绘制前绑回。
		std::shared_ptr<Bind::Blender> pBlender;
		const Camera* pMainCamera = nullptr;
	};
}
