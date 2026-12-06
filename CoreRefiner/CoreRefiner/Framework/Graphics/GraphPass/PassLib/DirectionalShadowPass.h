#pragma once
#include "RenderQueuePass.h"
#include "VertexShader.h"
#include "NullPixelShader.h"
#include "Stencil.h"
#include "Blender.h"
#include "ShadowRasterizer.h"
#include "Viewport.h"
#include "DepthStencil.h"
#include "Source.h"
#include "Camera.h"
#include "ConstantBuffers.h"
#include <cfloat>
#include <cmath>
#include "Light/LightSourceCodex.h"

class Graphics;

namespace Rgph
{
	// 平行光的一张 2D 深度图。范围是画面视锥靠近镜头的一段，在光空间里的外接矩形。
	class DirectionalShadowPass : public RenderQueuePass
	{
		// 和 LightShadow.hlsli 的 b3 对齐。lightViewProj 上传前转置。
		struct DirShadowCBuf
		{
			// 正交视图投影。着色器里用 mul(世界坐标, lightViewProj)。
			DirectX::XMMATRIX lightViewProj;
		};
	public:
		// viewCam 是当前画到屏幕上的摄像机。direction 是光线前进方向。
		void BindMainCamera(const Camera& viewCam) noexcept
		{
			pViewCamera = &viewCam;
			direction_ = LightSourceCodex::Get().Directional().GetDirection();
		}
		// 不转置的视图投影。着色器里 mul(世界坐标, 矩阵) 前要转置，和模型矩阵一样。
		DirectX::XMMATRIX GetLightViewProj() const noexcept
		{
			return lightViewProj_;
		}
		// 把这一张深度图存成图片。path 含文件名。
		void DumpShadowMap(Graphics& gfx, const std::string& path) const
		{
			pDepth->ToSurface(gfx).Save(path);
		}
		DirectionalShadowPass(Graphics& gfx, std::string name)
			:
			RenderQueuePass(std::move(name)),
			cbuf_(gfx, DirShadowCBuf{ DirectX::XMMatrixIdentity() }, 3u)
		{
			using namespace Bind;

			// 深度图边长。slot 是以后绑到像素 t4 的槽。
			pDepth = std::make_shared<ShaderInputDepthStencil>(gfx, size, size, 4u, DepthStencil::Usage::ShadowDepth);
			AddBind(VertexShader::Resolve(gfx, "Shadow_VS.cso"));
			AddBind(NullPixelShader::Resolve(gfx));
			AddBind(Stencil::Resolve(gfx, Stencil::Mode::Off));
			AddBind(Blender::Resolve(gfx, false));
			AddBind(std::make_shared<Viewport>(gfx, (float)size, (float)size));
			// 深度偏移 50、斜率 2、钳制 0.1。每个物体绘制前会再绑一次。
			pRasterizer_ = std::make_shared<ShadowRasterizer>(gfx, 50, 2.0f, 0.1f);
			AddBind(pRasterizer_);
			RegisterSource(DirectBindableSource<ShaderInputDepthStencil>::Make("map", pDepth));
			depthStencil = pDepth;
		}
		void Execute(Graphics& gfx) const noxnd override
		{
			using namespace DirectX;

			if (pViewCamera == nullptr)
			{
				return;
			}

			XMMATRIX view = XMMatrixIdentity();
			XMMATRIX proj = XMMatrixIdentity();
			Fit_(view, proj);
			gfx.SetCamera(view);
			gfx.SetProjection(proj);
			pDepth->Clear(gfx);
			// 先绑 pass 自己的状态。每个物体绘制前再绑回光栅，盖掉上一个物体换上的那份。
			BindAll(gfx);
			for (const auto& job : jobs)
			{
				pRasterizer_->Bind(gfx);
				job.Execute(gfx);
			}

			// 转置后留给收影着色器。像素 b3，主绘制之前已经写好。
			DirShadowCBuf upload{};
			upload.lightViewProj = XMMatrixTranspose(lightViewProj_);
			cbuf_.Update(gfx, upload);
			cbuf_.Bind(gfx);
		}
	private:
		// 用视锥八个角在光空间里的外接矩形做正交投影，并把结果留在 lightViewProj_。
		void Fit_(DirectX::XMMATRIX& outView, DirectX::XMMATRIX& outProj) const noexcept
		{
			using namespace DirectX;

			XMVECTOR dir = XMLoadFloat3(&direction_);
			if (XMVectorGetX(XMVector3LengthSq(dir)) < 1.0e-8f)
			{
				dir = XMVectorSet(0.0f, -1.0f, 0.0f, 0.0f);
			}
			dir = XMVector3Normalize(dir);

			XMVECTOR up = XMVectorSet(0.0f, 1.0f, 0.0f, 0.0f);
			if (fabsf(XMVectorGetX(XMVector3Dot(dir, up))) > 0.99f)
			{
				up = XMVectorSet(0.0f, 0.0f, 1.0f, 0.0f);
			}

			// 屏幕外、靠光源一侧的物体仍能把影子投进画面的距离。
			constexpr float kCasterMargin = 40.0f;
			// 光源视点到正交近平面的距离。近平面和视锥之间的这段留给上面的投射体。
			constexpr float kNearPad = 0.1f;

			XMVECTOR det = XMVectorZero();
			const XMMATRIX invViewProj = XMMatrixInverse(&det, pViewCamera->GetMatrix() * pViewCamera->GetProjection());
			if (fabsf(XMVectorGetX(det)) < 1.0e-8f)
			{
				outView = XMMatrixLookAtLH(XMVectorNegate(dir), XMVectorZero(), up);
				outProj = XMMatrixOrthographicLH(2.0f, 2.0f, kNearPad, kCasterMargin);
				lightViewProj_ = outView * outProj;
				return;
			}

			// 视锥八个角。z 为 0 是近平面，1 是远平面。
			// 远平面在 400。阴影只留镜头前方 kShadowFar，免得纹素摊到整段视锥上。
			static constexpr float kNdc[8][3] =
			{
				{ -1.0f, -1.0f, 0.0f }, { 1.0f, -1.0f, 0.0f }, { 1.0f, 1.0f, 0.0f }, { -1.0f, 1.0f, 0.0f },
				{ -1.0f, -1.0f, 1.0f }, { 1.0f, -1.0f, 1.0f }, { 1.0f, 1.0f, 1.0f }, { -1.0f, 1.0f, 1.0f },
			};
			XMVECTOR corners[8]{};
			for (int i = 0; i < 8; ++i)
			{
				corners[i] = XMVector3TransformCoord(XMVectorSet(kNdc[i][0], kNdc[i][1], kNdc[i][2], 1.0f), invViewProj);
			}
			// 先收近再求中心，外接矩形才盖在战斗范围上。
			ClipToShadowFar_(corners);

			XMVECTOR center = XMVectorZero();
			for (int i = 0; i < 8; ++i)
			{
				center = XMVectorAdd(center, corners[i]);
			}
			center = XMVectorScale(center, 0.125f);

			// 沿光线方向，视锥角离中心最近的距离。负值在光源一侧。
			float minAlong = FLT_MAX;
			for (int i = 0; i < 8; ++i)
			{
				const float along = XMVectorGetX(XMVector3Dot(XMVectorSubtract(corners[i], center), dir));
				minAlong = along < minAlong ? along : minAlong;
			}

			// 视点退到最近的角再往光源走一截，视线顺着光线。
			const XMVECTOR eye = XMVectorAdd(center, XMVectorScale(dir, minAlong - kCasterMargin - kNearPad));
			outView = XMMatrixLookAtLH(eye, XMVectorAdd(eye, dir), up);

			// 八个角在光空间里的外接矩形。宽高跟着屏幕上的视锥走。
			float minX = FLT_MAX;
			float maxX = -FLT_MAX;
			float minY = FLT_MAX;
			float maxY = -FLT_MAX;
			float maxZ = -FLT_MAX;
			for (int i = 0; i < 8; ++i)
			{
				XMFLOAT3 lightPos{};
				XMStoreFloat3(&lightPos, XMVector3TransformCoord(corners[i], outView));
				minX = lightPos.x < minX ? lightPos.x : minX;
				maxX = lightPos.x > maxX ? lightPos.x : maxX;
				minY = lightPos.y < minY ? lightPos.y : minY;
				maxY = lightPos.y > maxY ? lightPos.y : maxY;
				maxZ = lightPos.z > maxZ ? lightPos.z : maxZ;
			}

			// 贴着视锥的矩形再留一条边，避免采样时刚好被切掉。
			constexpr float kEdgePad = 1.0f;
			minX -= kEdgePad;
			maxX += kEdgePad;
			minY -= kEdgePad;
			maxY += kEdgePad;
			if (maxX - minX < 0.01f)
			{
				maxX = minX + 0.01f;
			}
			if (maxY - minY < 0.01f)
			{
				maxY = minY + 0.01f;
			}
			if (maxZ < kNearPad + 0.01f)
			{
				maxZ = kNearPad + 0.01f;
			}

			outProj = XMMatrixOrthographicOffCenterLH(minX, maxX, minY, maxY, kNearPad, maxZ);
			lightViewProj_ = outView * outProj;
		}
		// 把视锥里比 kShadowFar 更远的角，沿视线拉回到这个距离。近处的角保持原位。
		void ClipToShadowFar_(DirectX::XMVECTOR corners[8]) const noexcept
		{
			using namespace DirectX;

			// 阴影覆盖的视线距离。画面远平面是 400，这里只留战斗用的一段。
			constexpr float kShadowFar = 100.0f;
			const XMMATRIX worldToView = pViewCamera->GetMatrix();
			XMVECTOR det = XMVectorZero();
			const XMMATRIX viewToWorld = XMMatrixInverse(&det, worldToView);
			if (fabsf(XMVectorGetX(det)) < 1.0e-8f)
			{
				return;
			}

			for (int i = 0; i < 8; ++i)
			{
				XMVECTOR viewPos = XMVector3TransformCoord(corners[i], worldToView);
				const float z = XMVectorGetZ(viewPos);
				if (z > kShadowFar)
				{
					const float scale = kShadowFar / z;
					viewPos = XMVectorSet(
						XMVectorGetX(viewPos) * scale,
						XMVectorGetY(viewPos) * scale,
						kShadowFar,
						0.0f);
					corners[i] = XMVector3TransformCoord(viewPos, viewToWorld);
				}
			}
		}
		// 深度图边长。
		static constexpr UINT size = 2048;
		// 当前画面摄像机。用它的视锥定阴影范围。
		const Camera* pViewCamera = nullptr;
		// 光线前进方向。
		DirectX::XMFLOAT3 direction_{ 0.0f, -1.0f, 0.0f };
		// 这一帧的正交视图投影。不转置。
		mutable DirectX::XMMATRIX lightViewProj_ = DirectX::XMMatrixIdentity();
		// 一张可采样的深度图。
		mutable std::shared_ptr<Bind::ShaderInputDepthStencil> pDepth;
		// 像素 b3。Execute 是 const，上传时仍要改这份缓冲，所以是 mutable。
		mutable Bind::PixelConstantBuffer<DirShadowCBuf> cbuf_;
		// 带深度偏移的光栅。物体可以在自己的步骤里换光栅，下一个物体绘制前绑回这一份。
		std::shared_ptr<Bind::ShadowRasterizer> pRasterizer_;
	};
}
