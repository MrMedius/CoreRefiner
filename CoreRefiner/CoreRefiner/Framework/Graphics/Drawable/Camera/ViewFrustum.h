#pragma once
#include <DirectXMath.h>

// 从视图矩阵和投影矩阵做出的视锥。六个平面的法线朝锥内。
class ViewFrustum
{
public:
	// view 是相机的视图矩阵。proj 是相机的投影矩阵。两者相乘后抽出左右、上下、近远六个平面。
	void Build(DirectX::FXMMATRIX view, DirectX::CXMMATRIX proj) noexcept;

	// worldMin、worldMax 是世界轴对齐盒的两个对角。
	// 盒完全在任意一个平面外侧时返回 true。贴着平面或与视锥相交时返回 false。
	[[nodiscard]] bool IsOutside(DirectX::XMFLOAT3 worldMin, DirectX::XMFLOAT3 worldMax) const noexcept;

	// 盒与视锥相交或落在锥内时返回 true。完全在外面时返回 false。
	[[nodiscard]] bool ContainsOrIntersects(DirectX::XMFLOAT3 worldMin, DirectX::XMFLOAT3 worldMax) const noexcept;

private:
	// 一个平面。xyz 是朝锥内的法线，w 是平面方程的常数项。
	struct Plane
	{
		float x{ 0.0f };
		float y{ 0.0f };
		float z{ 0.0f };
		float w{ 0.0f };
	};

	// 把平面法线收成单位长度。长度接近 0 时保持原样。
	static void Normalize_(Plane& plane) noexcept;

	// 左右、上下、近、远，共六个平面。Build 之后才有效。
	Plane planes_[6]{};
	// 已经抽出平面时为真。未 Build 时查询一律当成可见，避免误剔。
	bool ready_{ false };
};
