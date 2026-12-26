#include "ViewFrustum.h"

#include <cmath>

void ViewFrustum::Build(DirectX::FXMMATRIX view, DirectX::CXMMATRIX proj) noexcept
{
	// 行向量约定下，先视图再投影。后面按组合矩阵的行抽出平面。
	const DirectX::XMMATRIX viewProj = DirectX::XMMatrixMultiply(view, proj);
	DirectX::XMFLOAT4X4 m{};
	DirectX::XMStoreFloat4x4(&m, viewProj);

	// 左平面：第四列加第一列。
	planes_[0] = { m._14 + m._11, m._24 + m._21, m._34 + m._31, m._44 + m._41 };
	// 右平面：第四列减第一列。
	planes_[1] = { m._14 - m._11, m._24 - m._21, m._34 - m._31, m._44 - m._41 };
	// 下平面：第四列加第二列。
	planes_[2] = { m._14 + m._12, m._24 + m._22, m._34 + m._32, m._44 + m._42 };
	// 上平面：第四列减第二列。
	planes_[3] = { m._14 - m._12, m._24 - m._22, m._34 - m._32, m._44 - m._42 };
	// 近平面：D3D 左手系裁剪空间近处是 z = 0，所以近平面就是第三列。
	planes_[4] = { m._13, m._23, m._33, m._43 };
	// 远平面：第四列减第三列。
	planes_[5] = { m._14 - m._13, m._24 - m._23, m._34 - m._33, m._44 - m._43 };

	// 把平面法线收成单位长度。长度接近 0 时保持原样。
	for (Plane& plane : planes_)
	{
		Normalize_(plane);
	}
	ready_ = true;
}

bool ViewFrustum::IsOutside(DirectX::XMFLOAT3 worldMin, DirectX::XMFLOAT3 worldMax) const noexcept
{
	if (!ready_)
	{
		return false;
	}

	for (const Plane& plane : planes_)
	{
		// 沿法线最远的那个角。这个角还在平面外侧，整盒都在外面。
		const float px = plane.x >= 0.0f ? worldMax.x : worldMin.x;
		const float py = plane.y >= 0.0f ? worldMax.y : worldMin.y;
		const float pz = plane.z >= 0.0f ? worldMax.z : worldMin.z;
		if (plane.x * px + plane.y * py + plane.z * pz + plane.w < 0.0f)
		{
			return true;
		}
	}
	return false;
}

bool ViewFrustum::ContainsOrIntersects(DirectX::XMFLOAT3 worldMin, DirectX::XMFLOAT3 worldMax) const noexcept
{
	return !IsOutside(worldMin, worldMax);
}

void ViewFrustum::Normalize_(Plane& plane) noexcept
{
	const float length = std::sqrt(plane.x * plane.x + plane.y * plane.y + plane.z * plane.z);
	if (length <= 1e-8f)
	{
		return;
	}
	plane.x /= length;
	plane.y /= length;
	plane.z /= length;
	plane.w /= length;
}
