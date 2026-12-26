#pragma once
#include "RenderQueuePass.h"
#include "Job.h"
#include "Sink.h"
#include "Source.h"
#include "Stencil.h"
#include "Blender.h"
#include "Rasterizer.h"
#include "NullPixelShader.h"
#include "Camera.h"
#include "DepthStencil.h"
#include "RenderTarget.h"
#include "Drawable.h"
#include "ViewFrustum.h"

#include <cassert>
#include <vector>

class Graphics;

namespace Rgph
{
	// 主着色前的深度预通道。只把不透明物体写进一张可采样深度图。
	// 任务从已经入队的不透明通道拿，不给外形加新的 Technique。
	class DepthPrePass : public RenderQueuePass
	{
	public:
		// 可采样深度图绑到像素 t6。预通道自己绘制时不读这个槽。
		static constexpr unsigned int kDepthSlot_ = 6u;
		DepthPrePass(Graphics& gfx, std::string name)
			:
			RenderQueuePass(std::move(name))
		{
			using namespace Bind;
			// 和主画面同一套深度格式。后面颜色通道可以改用这张图。
			pDepth_ = std::make_shared<ShaderInputDepthStencil>(gfx, kDepthSlot_, DepthStencil::Usage::DepthStencil);
			depthStencil = pDepth_;
			RegisterSource(DirectBufferSource<DepthStencil>::Make("depthStencil", depthStencil));
			// 采样用的同一张图。绑定时走 ShaderInputDepthStencil::Bind，槽是 t6。
			RegisterSource(DirectBindableSource<ShaderInputDepthStencil>::Make("map", pDepth_));

			pStencil_ = Stencil::Resolve(gfx, Stencil::Mode::Off);
			pBlender_ = Blender::Resolve(gfx, false);
			pRasterizer_ = Rasterizer::Resolve(gfx, false);
			pNullPixelShader_ = NullPixelShader::Resolve(gfx);
			AddBind(pStencil_);
			AddBind(pBlender_);
			AddBind(pRasterizer_);
			AddBind(pNullPixelShader_);
		}
		// cam 是这一帧画到屏幕上的主相机。标题和加载在 Submit 之后才绑。
		void BindMainCamera(const Camera& cam) noexcept
		{
			pMainCamera_ = &cam;
		}
		// opaque 是已经收下不透明任务的通道。可以登记多条，开始页的壳和图标不在同一条里。
		void AddOpaquePass(const RenderQueuePass& opaque) noexcept
		{
			opaquePasses_.push_back(&opaque);
		}
		// 把预通道这张深度图存成图片。path 含文件名。linearlize 与阴影导出相同。
		void DumpDepthMap(Graphics& gfx, const std::string& path) const
		{
			pDepth_->ToSurface(gfx).Save(path);
		}
		void Execute(Graphics& gfx) const noxnd override
		{
			assert(pMainCamera_);
			pMainCamera_->BindToGraphics(gfx);
			// 窗口尺寸变了，后备缓冲和主深度会一起变。这张图跟着后备缓冲重建。
			const auto backBuffer = gfx.GetTarget();
			const unsigned int width = backBuffer->GetWidth();
			const unsigned int height = backBuffer->GetHeight();
			if (pDepth_->GetWidth() != width || pDepth_->GetHeight() != height)
			{
				pDepth_->Reset(gfx, width, height);
			}
			gfx.ClearPixelShaderResourceRange(kDepthSlot_, 1u);
			pDepth_->Clear(gfx);
			// 标题和加载在 Submit 之后才绑相机。这里用当前主相机重建视锥，再逐个判断任务。
			frustum_.Build(pMainCamera_->GetMatrix(), pMainCamera_->GetProjection());
			BindAll(gfx);
			// 阴影通道会改视口。这里改回和主画面相同的视口，深度才能和颜色对齐。
			gfx.SetViewportForRenderTarget(*backBuffer);
			for (const RenderQueuePass* opaque : opaquePasses_)
			{
				if (opaque == nullptr)
				{
					continue;
				}
				for (const Job& job : opaque->GetJobs())
				{
					// 镜头外的任务跳过。没有盒子的任务 SkipJob 返回 false，照常写入。
					if (SkipJob(job))
					{
						continue;
					}
					pStencil_->Bind(gfx);
					pBlender_->Bind(gfx);
					pRasterizer_->Bind(gfx);
					job.Bind(gfx);
					// 步骤绑完后改回空像素着色器。只写深度，不跑颜色着色。
					pNullPixelShader_->Bind(gfx);
					job.Draw(gfx);
				}
			}
		}
	protected:
		// job 是即将写入深度的不透明任务。外形没有世界盒时返回 false。盒子完全在视锥外时返回 true。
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
		// 预通道自己的可采样深度。窗口尺寸变化时原地重建。
		std::shared_ptr<Bind::ShaderInputDepthStencil> pDepth_;
		// 关闭模板，深度照常比较并写入。每个物体绘制前绑回。
		std::shared_ptr<Bind::Stencil> pStencil_;
		// 关闭混合。每个物体绘制前绑回。
		std::shared_ptr<Bind::Blender> pBlender_;
		// 背面剔除。盖掉阴影通道留下的光栅，也盖掉上一个物体换上的那份。
		std::shared_ptr<Bind::Rasterizer> pRasterizer_;
		// 空像素着色器。步骤绑完后改绑它，深度预通道不输出颜色。
		std::shared_ptr<Bind::NullPixelShader> pNullPixelShader_;
		// 这一帧的主相机。Execute 用它的视图和投影做视锥。
		const Camera* pMainCamera_ = nullptr;
		// 当前主相机的视锥。Execute 里重建，SkipJob 只读。Execute 是 const，所以标 mutable。
		mutable ViewFrustum frustum_;
		// 要复用的不透明通道。只读它们已经入队的任务，不往自己的 jobs 里收。
		std::vector<const RenderQueuePass*> opaquePasses_;
	};
}
