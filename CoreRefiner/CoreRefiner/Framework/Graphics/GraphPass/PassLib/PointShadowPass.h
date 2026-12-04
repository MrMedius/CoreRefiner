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
#include "Framework/Helpers/Mathematics/Math.h"

class Graphics;

namespace Rgph
{
	// 点光源的立方体阴影。一台摄像机的位置当中心，六个面各画一张深度。
	class PointShadowPass : public RenderQueuePass
	{
	public:
		// 立方体中心。现在由画面摄像机提供位置。
		void BindShadowCamera(const Camera& cam) noexcept
		{
			pShadowCamera = &cam;
		}
		PointShadowPass(Graphics& gfx, std::string name)
			:
			RenderQueuePass(std::move(name))
		{
			using namespace Bind;

			pDepthCube = std::make_shared<DepthCubeTexture>(gfx, size, 3);

			AddBind(VertexShader::Resolve(gfx, "Shadow_VS.cso"));
			AddBind(NullPixelShader::Resolve(gfx));
			AddBind(Stencil::Resolve(gfx, Stencil::Mode::Off));
			AddBind(Blender::Resolve(gfx, false));
			AddBind(std::make_shared<Viewport>(gfx, (float)size, (float)size));
			AddBind(std::make_shared<Bind::ShadowRasterizer>(gfx, 50, 2.0f, 0.1f));
			RegisterSource(DirectBindableSource<Bind::DepthCubeTexture>::Make("map", pDepthCube));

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
			SetDepthBuffer(pDepthCube->GetDepthBuffer(0));
		}
		void Execute(Graphics& gfx) const noxnd override
		{
			using namespace DirectX;

			const auto pos = XMLoadFloat3(&pShadowCamera->GetPos());

			gfx.SetProjection(XMLoadFloat4x4(&projection));
			for (size_t i = 0; i < 6; i++)
			{
				auto d = pDepthCube->GetDepthBuffer(i);
				d->Clear(gfx);
				SetDepthBuffer(std::move(d));
				const auto lookAt = pos + XMLoadFloat3(&cameraDirections[i]);
				gfx.SetCamera(XMMatrixLookAtLH(pos, lookAt, XMLoadFloat3(&cameraUps[i])));
				RenderQueuePass::Execute(gfx);
			}
		}
		// 把六面深度存成图片。
		void DumpShadowMap(Graphics& gfx, const std::string& path) const
		{
			for (size_t i = 0; i < 6; i++)
			{
				auto d = pDepthCube->GetDepthBuffer(i);
				d->ToSurface(gfx).Save(path + std::to_string(i) + ".png");
			}
		}
	private:
		// 换当前要画的那一面。
		void SetDepthBuffer(std::shared_ptr<Bind::DepthStencil> ds) const
		{
			const_cast<PointShadowPass*>(this)->depthStencil = std::move(ds);
		}
		// 每一面的边长。
		static constexpr UINT size = 1000;
		// 立方体中心用的摄像机。只读位置。
		const Camera* pShadowCamera = nullptr;
		// 六面共用的立方体深度图。
		std::shared_ptr<Bind::DepthCubeTexture> pDepthCube;
		// 六个面共用的投影。
		DirectX::XMFLOAT4X4 projection;
		// 六个面的朝向。
		std::vector<DirectX::XMFLOAT3> cameraDirections{ 6 };
		// 六个面的上方向。
		std::vector<DirectX::XMFLOAT3> cameraUps{ 6 };
	};
}
