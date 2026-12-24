#pragma once
#include "RenderQueuePass.h"
#include "Job.h"
#include <vector>
#include "VertexShader.h"
#include "NullPixelShader.h"
#include "Stencil.h"
#include "Rasterizer.h"
#include "Source.h"
#include "RenderTarget.h"
#include "Blender.h"
#include "ShadowRasterizer.h"
#include "CubeTexture.h"
#include "Viewport.h"
#include "Drawable.h"
#include "ViewFrustum.h"
#include "Framework/Helpers/Mathematics/Math.h"
#include "Light/LightSourceCodex.h"

class Graphics;

namespace Rgph
{
	// 点光源的立方体阴影。每盏投影灯一个立方体，六个面各画一张深度。
	class PointShadowPass : public RenderQueuePass
	{
	public:
		PointShadowPass(Graphics& gfx, std::string name)
			:
			RenderQueuePass(std::move(name))
		{
			using namespace Bind;

			pDepthArray = std::make_shared<Bind::DepthCubeTextureArray>(gfx, size, PointLights::kShadowCasterMax_, 5u);

			AddBind(VertexShader::Resolve(gfx, "Shadow_VS.cso"));
			AddBind(NullPixelShader::Resolve(gfx));
			AddBind(Stencil::Resolve(gfx, Stencil::Mode::Off));
			AddBind(Blender::Resolve(gfx, false));
			AddBind(std::make_shared<Viewport>(gfx, (float)size, (float)size));
			// 深度偏移 50、斜率 2、钳制 0.1。每个物体绘制前会再绑一次。
			pRasterizer_ = std::make_shared<Bind::ShadowRasterizer>(gfx, 50, 2.0f, 0.1f);
			AddBind(pRasterizer_);
			RegisterSource(DirectBindableSource<Bind::DepthCubeTextureArray>::Make("map", pDepthArray));

			// 90 度透视。近 0.5，远 100。
			DirectX::XMStoreFloat4x4(
				&projection,
				DirectX::XMMatrixPerspectiveFovLH(PI / 2.0f, 1.0f, 0.5f, 100.0f)
			);
			// +x
			DirectX::XMStoreFloat3(&cameraDirections[0], DirectX::XMVectorSet(1.0f, 0.0f, 0.0f, 0.0f));
			DirectX::XMStoreFloat3(&cameraUps[0], DirectX::XMVectorSet(0.0f, 1.0f, 0.0f, 0.0f));
			// -x
			DirectX::XMStoreFloat3(&cameraDirections[1], DirectX::XMVectorSet(-1.0f, 0.0f, 0.0f, 0.0f));
			DirectX::XMStoreFloat3(&cameraUps[1], DirectX::XMVectorSet(0.0f, 1.0f, 0.0f, 0.0f));
			// +y
			DirectX::XMStoreFloat3(&cameraDirections[2], DirectX::XMVectorSet(0.0f, 1.0f, 0.0f, 0.0f));
			DirectX::XMStoreFloat3(&cameraUps[2], DirectX::XMVectorSet(0.0f, 0.0f, -1.0f, 0.0f));
			// -y
			DirectX::XMStoreFloat3(&cameraDirections[3], DirectX::XMVectorSet(0.0f, -1.0f, 0.0f, 0.0f));
			DirectX::XMStoreFloat3(&cameraUps[3], DirectX::XMVectorSet(0.0f, 0.0f, 1.0f, 0.0f));
			// +z
			DirectX::XMStoreFloat3(&cameraDirections[4], DirectX::XMVectorSet(0.0f, 0.0f, 1.0f, 0.0f));
			DirectX::XMStoreFloat3(&cameraUps[4], DirectX::XMVectorSet(0.0f, 1.0f, 0.0f, 0.0f));
			// -z
			DirectX::XMStoreFloat3(&cameraDirections[5], DirectX::XMVectorSet(0.0f, 0.0f, -1.0f, 0.0f));
			DirectX::XMStoreFloat3(&cameraUps[5], DirectX::XMVectorSet(0.0f, 1.0f, 0.0f, 0.0f));

			// 先放一面，渲染图检查深度输出时才有东西可查。
			SetDepthBuffer(pDepthArray->GetDepthBuffer(0u, 0u));
		}
		void Execute(Graphics& gfx) const noxnd override
		{
			using namespace DirectX;

			// 没有投影灯就不画，也不读画面摄像机。
			PointLights::ShadowCaster casters[PointLights::kShadowCasterMax_]{};
			const std::uint32_t count = LightSourceCodex::Get().Points().CopyShadowCasters(
				casters,
				PointLights::kShadowCasterMax_);
			if (count == 0u)
			{
				return;
			}

			gfx.SetProjection(XMLoadFloat4x4(&projection));
			for (std::uint32_t light = 0u; light < count; ++light)
			{
				const XMVECTOR pos = XMLoadFloat3(&casters[light].position);
				const UINT cube = casters[light].shadowSlot;
				for (UINT face = 0u; face < 6u; ++face)
				{
					auto d = pDepthArray->GetDepthBuffer(cube, face);
					d->Clear(gfx);
					SetDepthBuffer(std::move(d));
					const XMVECTOR lookAt = pos + XMLoadFloat3(&cameraDirections[face]);
					const XMMATRIX view = XMMatrixLookAtLH(pos, lookAt, XMLoadFloat3(&cameraUps[face]));
					gfx.SetCamera(view);
					// 这一面自己的 90 度视锥。只判断当前面，不用画面摄像机。
					frustum_.Build(view, XMLoadFloat4x4(&projection));
					// 先绑这一面的状态。每个物体绘制前再绑回光栅，盖掉上一个物体换上的双面光栅。
					BindAll(gfx);
					for (const auto& job : jobs)
					{
						// 这一面背后或范围外的任务跳过。没有盒子的任务 SkipJob 返回 false，照常写入。
						if (SkipJob(job))
						{
							continue;
						}
						pRasterizer_->Bind(gfx);
						job.Execute(gfx);
					}
				}
			}
		}
		// 每个立方体的六面各存一张图。
		void DumpShadowMap(Graphics& gfx, const std::string& path) const
		{
			for (UINT cube = 0u; cube < PointLights::kShadowCasterMax_; ++cube)
			{
				for (UINT face = 0u; face < 6u; ++face)
				{
					auto d = pDepthArray->GetDepthBuffer(cube, face);
					d->ToSurface(gfx).Save(path + std::to_string(cube) + "_" + std::to_string(face) + ".png");
				}
			}
		}
	protected:
		// job 是即将写入当前面的任务。外形没有世界盒时返回 false。盒子完全在这一面视锥外时返回 true。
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
		// 换当前要画的那一面。
		void SetDepthBuffer(std::shared_ptr<Bind::DepthStencil> ds) const
		{
			const_cast<PointShadowPass*>(this)->depthStencil = std::move(ds);
		}
		// 每一面的边长。
		static constexpr UINT size = 512;
		// 四盏灯各自六个面。Bind 默认像素 t5。
		std::shared_ptr<Bind::DepthCubeTextureArray> pDepthArray;
		// 六个面共用的投影。
		DirectX::XMFLOAT4X4 projection;
		// 六个面的朝向。
		std::vector<DirectX::XMFLOAT3> cameraDirections{ 6 };
		// 六个面的上方向。
		std::vector<DirectX::XMFLOAT3> cameraUps{ 6 };
		// 带深度偏移的光栅。每个物体绘制前绑回。
		std::shared_ptr<Bind::ShadowRasterizer> pRasterizer_;
		// 当前正在写入的那一面的视锥。Execute 里按面重建，SkipJob 只读。Execute 是 const，所以标 mutable。
		mutable ViewFrustum frustum_;
	};
}
