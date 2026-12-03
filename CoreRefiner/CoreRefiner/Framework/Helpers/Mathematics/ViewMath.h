#pragma once
#include <DirectXMath.h>
#include <cmath>

// 镜头和画面之间的换算。不读鼠标，也不保存镜头。
namespace ViewMath
{
	// world 是要检查的世界坐标。view 是镜头矩阵，projection 是投影矩阵。
	// 点在当前画面里返回 true。镜头背后不算。
	inline bool IsInsideView(
		DirectX::XMFLOAT3 world,
		DirectX::FXMMATRIX view,
		DirectX::CXMMATRIX projection) noexcept
	{
		using namespace DirectX;
		const XMVECTOR clip = XMVector4Transform(
			XMVectorSet(world.x, world.y, world.z, 1.0f),
			view * projection);
		const float w = XMVectorGetW(clip);
		if (w <= 0.0f)
		{
			return false;
		}
		const float x = XMVectorGetX(clip) / w;
		const float y = XMVectorGetY(clip) / w;
		const float z = XMVectorGetZ(clip) / w;
		return x >= -1.0f && x <= 1.0f
			&& y >= -1.0f && y <= 1.0f
			&& z >= 0.0f && z <= 1.0f;
	}

	// sx、sy 是像素。viewWidth、viewHeight 是这块画面的宽高。planeY 是要求交的水平面高度。
	// view、projection 是当前镜头和投影。打中这个平面时写出交点。
	// 宽高无效、视线几乎水平，或交点在镜头背后时返回 false。
	inline bool TryScreenToWorldOnY(
		float sx,
		float sy,
		float viewWidth,
		float viewHeight,
		DirectX::FXMMATRIX view,
		DirectX::CXMMATRIX projection,
		float planeY,
		DirectX::XMFLOAT3& outWorld) noexcept
	{
		using namespace DirectX;
		if (viewWidth == 0.0f || viewHeight == 0.0f)
		{
			return false;
		}

		const float ndcX = sx * 2.0f / viewWidth - 1.0f;
		const float ndcY = 1.0f - sy * 2.0f / viewHeight;
		const XMVECTOR nearNDC = XMVectorSet(ndcX, ndcY, 0.0f, 1.0f);
		const XMVECTOR farNDC = XMVectorSet(ndcX, ndcY, 1.0f, 1.0f);
		const XMMATRIX invViewProj = XMMatrixInverse(nullptr, view * projection);
		const XMVECTOR nearWorld = XMVector3TransformCoord(nearNDC, invViewProj);
		const XMVECTOR farWorld = XMVector3TransformCoord(farNDC, invViewProj);

		XMFLOAT3 rayOrigin{};
		XMFLOAT3 rayDir{};
		XMStoreFloat3(&rayOrigin, nearWorld);
		XMStoreFloat3(&rayDir, XMVector3Normalize(farWorld - nearWorld));
		if (fabsf(rayDir.y) < 1e-6f)
		{
			return false;
		}

		const float t = (planeY - rayOrigin.y) / rayDir.y;
		if (t < 0.0f)
		{
			return false;
		}

		outWorld.x = rayOrigin.x + t * rayDir.x;
		outWorld.y = planeY;
		outWorld.z = rayOrigin.z + t * rayDir.z;
		return true;
	}
}
