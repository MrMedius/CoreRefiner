#pragma once
#include "IndexedTriangleList.h"
#include "Framework/Helpers/Mathematics/Math.h"

#include <cassert>
#include <cmath>
#include <vector>

// 从北极到南极的一条弧瓣。经度 0 在 +Z，增大转向 +X。
// 内壁从球心看是正面。只带位置。
class Lune
{
public:
	// 有厚度的弧瓣。内壁、外壁，以及两侧切口。
	// lonStart、lonSpan 是弧度。slices 是经度段数，stacks 是纬度段数。
	static IndexedTriangleList MakeShell(
		float lonStart,
		float lonSpan,
		float rInner,
		float rOuter,
		int slices,
		int stacks)
	{
		assert(lonSpan > 0.0f);
		assert(rOuter > rInner);
		assert(rInner > 0.0f);
		assert(slices >= 1);
		assert(stacks >= 2);

		Dvtx::VertexBuffer vb{ Layout_() };
		std::vector<unsigned short> indices;

		const unsigned short innerBase = AppendGrid_(vb, rInner, lonStart, lonSpan, slices, stacks);
		const unsigned short outerBase = AppendGrid_(vb, rOuter, lonStart, lonSpan, slices, stacks);
		const int skinRows = stacks + 1;
		const int skinCols = slices + 1;
		// 内壁的叉乘指向球心。
		AddQuads_(indices, innerBase, skinRows, skinCols, false);
		// 外壁的叉乘指向球外。
		AddQuads_(indices, outerBase, skinRows, skinCols, true);

		const unsigned short startWall = AppendWall_(vb, lonStart, rInner, rOuter, stacks);
		const unsigned short endWall = AppendWall_(vb, lonStart + lonSpan, rInner, rOuter, stacks);
		const int wallRows = stacks + 1;
		// 起始切口朝经度减小的一侧，结束切口朝经度增大的一侧。
		AddQuads_(indices, startWall, wallRows, 2, true);
		AddQuads_(indices, endWall, wallRows, 2, false);

		return { std::move(vb), std::move(indices) };
	}

	// 贴在某个半径上的薄弧面。从球心看是正面。
	static IndexedTriangleList MakeSurface(
		float lonStart,
		float lonSpan,
		float radius,
		int slices,
		int stacks)
	{
		assert(lonSpan > 0.0f);
		assert(radius > 0.0f);
		assert(slices >= 1);
		assert(stacks >= 2);

		Dvtx::VertexBuffer vb{ Layout_() };
		std::vector<unsigned short> indices;
		const unsigned short base = AppendGrid_(vb, radius, lonStart, lonSpan, slices, stacks);
		AddQuads_(indices, base, stacks + 1, slices + 1, false);
		return { std::move(vb), std::move(indices) };
	}

private:
	static Dvtx::VertexLayout Layout_()
	{
		return Dvtx::VertexLayout{}.Append(Dvtx::VertexLayout::Position3D);
	}

	// 球面上的一点。lat 从 0 到 π，0 是北极。
	static DirectX::XMFLOAT3 Point_(float lat, float lon, float radius) noexcept
	{
		const float sl = std::sin(lat);
		return {
			radius * sl * std::sin(lon),
			radius * std::cos(lat),
			radius * sl * std::cos(lon),
		};
	}

	// 把一张弧面网格追加进顶点缓冲，返回起始索引。两极各有一行重合的点。
	static unsigned short AppendGrid_(
		Dvtx::VertexBuffer& vb,
		float radius,
		float lonStart,
		float lonSpan,
		int slices,
		int stacks)
	{
		const int rows = stacks + 1;
		const int cols = slices + 1;
		const auto base = static_cast<unsigned short>(vb.Size());
		assert(static_cast<int>(base) + rows * cols <= 65535);
		for (int row = 0; row < rows; ++row)
		{
			const float lat = PI * float(row) / float(stacks);
			for (int col = 0; col < cols; ++col)
			{
				const float lon = lonStart + lonSpan * float(col) / float(slices);
				vb.EmplaceBack(Point_(lat, lon, radius));
			}
		}
		return base;
	}

	// 切口上的一条带。第 0 列是内半径，第 1 列是外半径。
	static unsigned short AppendWall_(
		Dvtx::VertexBuffer& vb,
		float lon,
		float rInner,
		float rOuter,
		int stacks)
	{
		const int rows = stacks + 1;
		const auto base = static_cast<unsigned short>(vb.Size());
		assert(static_cast<int>(base) + rows * 2 <= 65535);
		for (int row = 0; row < rows; ++row)
		{
			const float lat = PI * float(row) / float(stacks);
			vb.EmplaceBack(Point_(lat, lon, rInner));
			vb.EmplaceBack(Point_(lat, lon, rOuter));
		}
		return base;
	}

	// reversed 为假时，弧面的叉乘指向球心。为真时相反。
	static void AddQuads_(
		std::vector<unsigned short>& indices,
		unsigned short base,
		int rows,
		int cols,
		bool reversed)
	{
		const auto at = [base, cols](int row, int col) -> unsigned short
		{
			return static_cast<unsigned short>(base + row * cols + col);
		};
		for (int row = 0; row < rows - 1; ++row)
		{
			for (int col = 0; col < cols - 1; ++col)
			{
				const unsigned short a = at(row, col);
				const unsigned short b = at(row, col + 1);
				const unsigned short c = at(row + 1, col);
				const unsigned short d = at(row + 1, col + 1);
				if (!reversed)
				{
					indices.push_back(a);
					indices.push_back(b);
					indices.push_back(c);
					indices.push_back(b);
					indices.push_back(d);
					indices.push_back(c);
				}
				else
				{
					indices.push_back(a);
					indices.push_back(c);
					indices.push_back(b);
					indices.push_back(b);
					indices.push_back(c);
					indices.push_back(d);
				}
			}
		}
	}
};
