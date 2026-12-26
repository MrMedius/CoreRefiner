#pragma once
#include "RenderQueuePass.h"
#include "Job.h"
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
#include "Drawable.h"
#include "ViewFrustum.h"
#include <cfloat>
#include <cmath>
#include "Light/LightSourceCodex.h"

class Graphics;

namespace Rgph
{
	// 平行光的一张 2D 深度图。范围是镜头视锥和场地接收盒的交集，在光空间里的外接矩形。
	class DirectionalShadowPass : public RenderQueuePass
	{
		// 和 LightShadow.hlsli 的 b3 对齐。lightViewProj 上传前转置。
		struct DirShadowCBuf
		{
			// 正交视图投影。着色器里用 mul(世界坐标, lightViewProj)。
			DirectX::XMMATRIX lightViewProj;
		};
		// 交集顶点上限。视锥角、盒角和两类棱交点都算进去。
		static constexpr int kMaxFitPoints_ = 160;
		// 场地接收盒。半宽 50，底面 y=-2，顶上留到敌人出生高度以上。
		static constexpr float kReceiverMinX_ = -50.0f;
		static constexpr float kReceiverMaxX_ = 50.0f;
		static constexpr float kReceiverMinY_ = -2.0f;
		static constexpr float kReceiverMaxY_ = 12.0f;
		static constexpr float kReceiverMinZ_ = -50.0f;
		static constexpr float kReceiverMaxZ_ = 50.0f;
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
			pDepth->Clear(gfx);
			// 镜头和场地没有交集时，画面里没有要接影子的地方。清空后不再写入投影体。
			if (!Fit_(view, proj))
			{
				DirShadowCBuf empty{};
				empty.lightViewProj = XMMatrixTranspose(lightViewProj_);
				cbuf_.Update(gfx, empty);
				cbuf_.Bind(gfx);
				return;
			}
			// 用拟合后的光源视图和正交投影做范围。这里不用相机视锥，镜头外但仍能投影的物体要留下。
			frustum_.Build(view, proj);
			gfx.SetCamera(view);
			gfx.SetProjection(proj);
			// 先绑 pass 自己的状态。每个物体绘制前再绑回光栅，盖掉上一个物体换上的那份。
			BindAll(gfx);
			for (const auto& job : jobs)
			{
				// 光源范围外的任务跳过。没有盒子的任务 SkipJob 返回 false，照常写入。
				if (SkipJob(job))
				{
					continue;
				}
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
		// 用镜头和场地交集的顶点，在光空间里做外接矩形。没有交集时返回 false。
		bool Fit_(DirectX::XMMATRIX& outView, DirectX::XMMATRIX& outProj) const noexcept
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
			// 光源视点到正交近平面的距离。近平面和接收范围之间的这段留给上面的投射体。
			constexpr float kNearPad = 0.1f;

			XMVECTOR det = XMVectorZero();
			const XMMATRIX viewProj = pViewCamera->GetMatrix() * pViewCamera->GetProjection();
			const XMMATRIX invViewProj = XMMatrixInverse(&det, viewProj);
			if (fabsf(XMVectorGetX(det)) < 1.0e-8f)
			{
				outView = XMMatrixLookAtLH(XMVectorNegate(dir), XMVectorZero(), up);
				outProj = XMMatrixOrthographicLH(2.0f, 2.0f, kNearPad, kCasterMargin);
				lightViewProj_ = outView * outProj;
				return true;
			}

			// 交集顶点。后面用这些点拟合，不再用整段视锥的 8 个角。
			XMVECTOR points[kMaxFitPoints_]{};
			const int count = CollectFitPoints_(invViewProj, viewProj, points);
			if (count <= 0)
			{
				lightViewProj_ = XMMatrixIdentity();
				return false;
			}

			XMVECTOR center = XMVectorZero();
			for (int i = 0; i < count; ++i)
			{
				center = XMVectorAdd(center, points[i]);
			}
			center = XMVectorScale(center, 1.0f / static_cast<float>(count));

			// 沿光线方向，交集顶点离中心最近的距离。负值在光源一侧。
			float minAlong = FLT_MAX;
			for (int i = 0; i < count; ++i)
			{
				const float along = XMVectorGetX(XMVector3Dot(XMVectorSubtract(points[i], center), dir));
				minAlong = along < minAlong ? along : minAlong;
			}

			// 视点退到最近的点再往光源走一截，视线顺着光线。
			const XMVECTOR eye = XMVectorAdd(center, XMVectorScale(dir, minAlong - kCasterMargin - kNearPad));
			outView = XMMatrixLookAtLH(eye, XMVectorAdd(eye, dir), up);

			// 交集顶点在光空间里的外接矩形。宽高跟着镜头里能看见的场地走。
			float minX = FLT_MAX;
			float maxX = -FLT_MAX;
			float minY = FLT_MAX;
			float maxY = -FLT_MAX;
			float maxZ = -FLT_MAX;
			for (int i = 0; i < count; ++i)
			{
				XMFLOAT3 lightPos{};
				XMStoreFloat3(&lightPos, XMVector3TransformCoord(points[i], outView));
				minX = lightPos.x < minX ? lightPos.x : minX;
				maxX = lightPos.x > maxX ? lightPos.x : maxX;
				minY = lightPos.y < minY ? lightPos.y : minY;
				maxY = lightPos.y > maxY ? lightPos.y : maxY;
				maxZ = lightPos.z > maxZ ? lightPos.z : maxZ;
			}

			// 贴着交集的矩形再留一条边，避免采样时刚好被切掉。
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
			return true;
		}
		// 收集镜头视锥和场地接收盒交集的顶点。invViewProj 把裁剪角变回世界坐标。viewProj 用来判断点是否在镜头里。
		int CollectFitPoints_(DirectX::FXMMATRIX invViewProj, DirectX::CXMMATRIX viewProj, DirectX::XMVECTOR points[kMaxFitPoints_]) const noexcept
		{
			using namespace DirectX;

			// 视锥八个角。z 为 0 是近平面，1 是远平面。
			static constexpr float kNdc[8][3] =
			{
				{ -1.0f, -1.0f, 0.0f }, { 1.0f, -1.0f, 0.0f }, { 1.0f, 1.0f, 0.0f }, { -1.0f, 1.0f, 0.0f },
				{ -1.0f, -1.0f, 1.0f }, { 1.0f, -1.0f, 1.0f }, { 1.0f, 1.0f, 1.0f }, { -1.0f, 1.0f, 1.0f },
			};
			// 视锥的 12 条棱。前 4 条在近平面，接着 4 条在远平面，最后 4 条连接近远。
			static constexpr int kFrustumEdges[12][2] =
			{
				{ 0, 1 }, { 1, 2 }, { 2, 3 }, { 3, 0 },
				{ 4, 5 }, { 5, 6 }, { 6, 7 }, { 7, 4 },
				{ 0, 4 }, { 1, 5 }, { 2, 6 }, { 3, 7 },
			};

			XMVECTOR corners[8]{};
			for (int i = 0; i < 8; ++i)
			{
				corners[i] = XMVector3TransformCoord(XMVectorSet(kNdc[i][0], kNdc[i][1], kNdc[i][2], 1.0f), invViewProj);
			}

			int count = 0;
			// 视锥角落在接收盒里的，直接留下。
			for (int i = 0; i < 8; ++i)
			{
				XMFLOAT3 p{};
				XMStoreFloat3(&p, corners[i]);
				if (InsideReceiver_(p))
				{
					AddFitPoint_(points, count, corners[i]);
				}
			}

			// 接收盒角落在镜头里的，也留下。
			for (int ix = 0; ix < 2; ++ix)
			{
				for (int iy = 0; iy < 2; ++iy)
				{
					for (int iz = 0; iz < 2; ++iz)
					{
						const XMFLOAT3 p{
							ix == 0 ? kReceiverMinX_ : kReceiverMaxX_,
							iy == 0 ? kReceiverMinY_ : kReceiverMaxY_,
							iz == 0 ? kReceiverMinZ_ : kReceiverMaxZ_
						};
						if (InsideFrustum_(p, viewProj))
						{
							AddFitPoint_(points, count, XMLoadFloat3(&p));
						}
					}
				}
			}

			// 视锥棱穿过接收盒表面的交点。
			for (const auto& edge : kFrustumEdges)
			{
				XMFLOAT3 a{};
				XMFLOAT3 b{};
				XMStoreFloat3(&a, corners[edge[0]]);
				XMStoreFloat3(&b, corners[edge[1]]);
				AddSegmentBoxHits_(points, count, a, b);
			}

			// 接收盒棱穿过镜头平面的交点。
			const XMFLOAT3 boxCorners[8] =
			{
				{ kReceiverMinX_, kReceiverMinY_, kReceiverMinZ_ },
				{ kReceiverMaxX_, kReceiverMinY_, kReceiverMinZ_ },
				{ kReceiverMinX_, kReceiverMaxY_, kReceiverMinZ_ },
				{ kReceiverMaxX_, kReceiverMaxY_, kReceiverMinZ_ },
				{ kReceiverMinX_, kReceiverMinY_, kReceiverMaxZ_ },
				{ kReceiverMaxX_, kReceiverMinY_, kReceiverMaxZ_ },
				{ kReceiverMinX_, kReceiverMaxY_, kReceiverMaxZ_ },
				{ kReceiverMaxX_, kReceiverMaxY_, kReceiverMaxZ_ },
			};
			static constexpr int kBoxEdges[12][2] =
			{
				{ 0, 1 }, { 2, 3 }, { 4, 5 }, { 6, 7 },
				{ 0, 2 }, { 1, 3 }, { 4, 6 }, { 5, 7 },
				{ 0, 4 }, { 1, 5 }, { 2, 6 }, { 3, 7 },
			};
			for (const auto& edge : kBoxEdges)
			{
				AddSegmentFrustumHits_(points, count, boxCorners[edge[0]], boxCorners[edge[1]], viewProj);
			}
			return count;
		}
		// 点是否落在场地接收盒里。边界算在里面。
		static bool InsideReceiver_(DirectX::XMFLOAT3 p) noexcept
		{
			constexpr float kEps = 1.0e-3f;
			return p.x >= kReceiverMinX_ - kEps && p.x <= kReceiverMaxX_ + kEps
				&& p.y >= kReceiverMinY_ - kEps && p.y <= kReceiverMaxY_ + kEps
				&& p.z >= kReceiverMinZ_ - kEps && p.z <= kReceiverMaxZ_ + kEps;
		}
		// 点是否落在当前镜头视锥里。viewProj 是视图乘投影。
		static bool InsideFrustum_(DirectX::XMFLOAT3 p, DirectX::CXMMATRIX viewProj) noexcept
		{
			using namespace DirectX;
			const XMVECTOR clip = XMVector4Transform(XMVectorSet(p.x, p.y, p.z, 1.0f), viewProj);
			const float w = XMVectorGetW(clip);
			if (w <= 1.0e-6f)
			{
				return false;
			}
			const float x = XMVectorGetX(clip);
			const float y = XMVectorGetY(clip);
			const float z = XMVectorGetZ(clip);
			constexpr float kEps = 1.0e-3f;
			return x >= -w - kEps && x <= w + kEps
				&& y >= -w - kEps && y <= w + kEps
				&& z >= -kEps && z <= w + kEps;
		}
		// 把一个交点写进列表。满了就丢掉，拟合只需要这些边界点。
		static void AddFitPoint_(DirectX::XMVECTOR points[kMaxFitPoints_], int& count, DirectX::FXMVECTOR point) noexcept
		{
			if (count < kMaxFitPoints_)
			{
				points[count++] = point;
			}
		}
		// 线段和接收盒六个面的交点。交点必须落在对应的矩形面上。
		static void AddSegmentBoxHits_(DirectX::XMVECTOR points[kMaxFitPoints_], int& count, DirectX::XMFLOAT3 a, DirectX::XMFLOAT3 b) noexcept
		{
			const float mins[3] = { kReceiverMinX_, kReceiverMinY_, kReceiverMinZ_ };
			const float maxs[3] = { kReceiverMaxX_, kReceiverMaxY_, kReceiverMaxZ_ };
			const float start[3] = { a.x, a.y, a.z };
			const float end[3] = { b.x, b.y, b.z };
			for (int axis = 0; axis < 3; ++axis)
			{
				for (int side = 0; side < 2; ++side)
				{
					const float plane = side == 0 ? mins[axis] : maxs[axis];
					const float da = start[axis] - plane;
					const float db = end[axis] - plane;
					if (da * db > 0.0f)
					{
						continue;
					}
					const float denom = start[axis] - end[axis];
					if (fabsf(denom) < 1.0e-8f)
					{
						continue;
					}
					const float t = (start[axis] - plane) / denom;
					if (t < 0.0f || t > 1.0f)
					{
						continue;
					}
					DirectX::XMFLOAT3 hit{
						a.x + (b.x - a.x) * t,
						a.y + (b.y - a.y) * t,
						a.z + (b.z - a.z) * t
					};
					if (InsideReceiver_(hit))
					{
						AddFitPoint_(points, count, DirectX::XMLoadFloat3(&hit));
					}
				}
			}
		}
		// 线段和镜头六个裁剪平面的交点。交点必须落在接收盒里。
		static void AddSegmentFrustumHits_(DirectX::XMVECTOR points[kMaxFitPoints_], int& count, DirectX::XMFLOAT3 a, DirectX::XMFLOAT3 b, DirectX::CXMMATRIX viewProj) noexcept
		{
			using namespace DirectX;
			const XMVECTOR clipA = XMVector4Transform(XMVectorSet(a.x, a.y, a.z, 1.0f), viewProj);
			const XMVECTOR clipB = XMVector4Transform(XMVectorSet(b.x, b.y, b.z, 1.0f), viewProj);
			// 六个平面在裁剪空间里的值：左、右、下、上、近、远。穿过 0 就是交点。
			const float planeA[6] =
			{
				XMVectorGetX(clipA) + XMVectorGetW(clipA),
				XMVectorGetW(clipA) - XMVectorGetX(clipA),
				XMVectorGetY(clipA) + XMVectorGetW(clipA),
				XMVectorGetW(clipA) - XMVectorGetY(clipA),
				XMVectorGetZ(clipA),
				XMVectorGetW(clipA) - XMVectorGetZ(clipA),
			};
			const float planeB[6] =
			{
				XMVectorGetX(clipB) + XMVectorGetW(clipB),
				XMVectorGetW(clipB) - XMVectorGetX(clipB),
				XMVectorGetY(clipB) + XMVectorGetW(clipB),
				XMVectorGetW(clipB) - XMVectorGetY(clipB),
				XMVectorGetZ(clipB),
				XMVectorGetW(clipB) - XMVectorGetZ(clipB),
			};
			for (int i = 0; i < 6; ++i)
			{
				if (planeA[i] * planeB[i] > 0.0f)
				{
					continue;
				}
				const float denom = planeA[i] - planeB[i];
				if (fabsf(denom) < 1.0e-8f)
				{
					continue;
				}
				const float t = planeA[i] / denom;
				if (t < 0.0f || t > 1.0f)
				{
					continue;
				}
				XMFLOAT3 hit{
					a.x + (b.x - a.x) * t,
					a.y + (b.y - a.y) * t,
					a.z + (b.z - a.z) * t
				};
				if (InsideReceiver_(hit) && InsideFrustum_(hit, viewProj))
				{
					AddFitPoint_(points, count, XMLoadFloat3(&hit));
				}
			}
		}
	protected:
		// job 是即将写入平行光深度图的任务。外形没有世界盒时返回 false。盒子完全在光源范围外时返回 true。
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
		// 这一帧拟合出的光源范围。Execute 里重建，SkipJob 只读。Execute 是 const，所以标 mutable。
		mutable ViewFrustum frustum_;
	};
}
