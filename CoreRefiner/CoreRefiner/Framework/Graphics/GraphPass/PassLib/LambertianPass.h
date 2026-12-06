#pragma once
#include "RenderQueuePass.h"
#include "Job.h"
#include <vector>
#include "Sink.h"
#include "Source.h"
#include "Stencil.h"
#include "Blender.h"
#include "Camera.h"
#include "DepthStencil.h"
#include "ShadowCameraCbuf.h"
#include "ShadowSampler.h"
#include "Sampler.h"

class Graphics;

namespace Rgph
{
	class LambertianPass : public RenderQueuePass
	{
	public:
		LambertianPass( Graphics& gfx,std::string name )
			:
			RenderQueuePass(std::move(name)),
			pShadowCBuf{ std::make_shared<Bind::ShadowCameraCbuf>(gfx) }
		{
			using namespace Bind;
			AddBind(pShadowCBuf);
			RegisterSink( DirectBufferSink<RenderTarget>::Make( "renderTarget",renderTarget ) );
			RegisterSink( DirectBufferSink<DepthStencil>::Make( "depthStencil",depthStencil ) );
			// 点光源立方体深度图。来自 pointShadow.map，贴图自己绑到像素 t5。
			AddBindSink<Bind::Bindable>("pointShadow");
			// 平行光深度图。贴图自己的槽是像素 t4。
			AddBindSink<Bind::Bindable>("dirShadowMap");

			AddBind(std::make_shared<Bind::ShadowSampler>(gfx));
			AddBind(std::make_shared<Bind::Sampler>(gfx, Bind::Sampler::Type::Anisotropic, false, 2));

			RegisterSource( DirectBufferSource<RenderTarget>::Make( "renderTarget",renderTarget ) );
			RegisterSource( DirectBufferSource<DepthStencil>::Make( "depthStencil",depthStencil ) );

			// pStencil 关闭模板，深度照常比较并写入。pBlender 关闭混合。
			// BindAll 只做一次。每个物体绘制前再绑回来，盖掉上一个物体换上的深度和混合。
			pStencil = Stencil::Resolve(gfx, Stencil::Mode::Off);
			pBlender = Blender::Resolve(gfx, false);
			AddBind(pStencil);
			AddBind(pBlender);
		}
		void BindMainCamera(const Camera& cam) noexcept
		{
			pMainCamera = &cam;
		}
		void BindShadowCamera(const Camera& cam) noexcept
		{
			pShadowCBuf->SetCamera(&cam);
		}
		void Execute(Graphics& gfx) const noxnd override
		{
			assert(pMainCamera);
			pShadowCBuf->Update(gfx);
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
		std::shared_ptr<Bind::ShadowCameraCbuf> pShadowCBuf;
		// 不透明物体用的深度模板。每个物体绘制前绑回。
		std::shared_ptr<Bind::Stencil> pStencil;
		// 不透明物体用的混合。false 是关闭混合。每个物体绘制前绑回。
		std::shared_ptr<Bind::Blender> pBlender;
		const Camera* pMainCamera = nullptr;
	};
}