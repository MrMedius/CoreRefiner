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
#include "ShadowSampler.h"
#include "Sampler.h"
#include "Drawable.h"
#include "ViewFrustum.h"

class Graphics;

namespace Rgph
{
	class LambertianPass : public RenderQueuePass
	{
	public:
		LambertianPass( Graphics& gfx,std::string name )
			:
			RenderQueuePass(std::move(name))
		{
			using namespace Bind;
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

			// pStencil 关闭模板。深度用小于等于比较并写入，预通道已经写过的同一深度还能上色。
			// BindAll 只做一次。每个物体绘制前再绑回来，盖掉上一个物体换上的深度和混合。
			pStencil = Stencil::Resolve(gfx, Stencil::Mode::DepthEqual);
			pBlender = Blender::Resolve(gfx, false);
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
			// 标题和加载在 Submit 之后才绑相机。这里用当前主相机重建视锥，再逐个判断任务。
			frustum_.Build(pMainCamera->GetMatrix(), pMainCamera->GetProjection());
			BindAll(gfx);
			for (const auto& job : jobs)
			{
				// 镜头外的任务跳过。没有盒子的任务 SkipJob 返回 false，照常绘制。
				if (SkipJob(job))
				{
					continue;
				}
				pStencil->Bind(gfx);
				pBlender->Bind(gfx);
				job.Execute(gfx);
			}
		}
	protected:
		// job 是即将绘制的不透明任务。外形没有世界盒时返回 false。盒子完全在视锥外时返回 true。
		[[nodiscard]] bool SkipJob(const Job& job) const noexcept override
		{
			const Drawable* drawable = job.GetDrawable();
			if (drawable == nullptr)
			{
				return false;
			}
			DirectX::XMFLOAT3 worldMin{};
			DirectX::XMFLOAT3 worldMax{};
			if (!drawable->TryGetWorldBounds(worldMin, worldMax))
			{
				return false;
			}
			return frustum_.IsOutside(worldMin, worldMax);
		}
	private:
		// 不透明物体用的深度模板。小于等于比较并写入。每个物体绘制前绑回。
		std::shared_ptr<Bind::Stencil> pStencil;
		// 不透明物体用的混合。false 是关闭混合。每个物体绘制前绑回。
		std::shared_ptr<Bind::Blender> pBlender;
		// 这一帧的主相机。Execute 用它的视图和投影做视锥。
		const Camera* pMainCamera = nullptr;
		// 当前主相机的视锥。Execute 里重建，SkipJob 只读。Execute 是 const，所以标 mutable。
		mutable ViewFrustum frustum_;
	};
}