#pragma once
#include <optional>
#include "DynamicVertex.h"
#include "IndexedTriangleList.h"
#include <DirectXMath.h>
#include "Framework/Helpers/Mathematics/Math.h"
#include <cmath>
#include <vector>

// 沿 Y 轴的圆柱网格。高度 1、直径 1，中心在原点。只负责顶点，不负责绘制。
class Cylinder
{
public:
	// layout 是顶点里有哪些项。不传就只有位置。
	// slices 是圆周分成几段。少于 3 段时改成 3。默认 48，轮廓才圆。
	static IndexedTriangleList Make(std::optional<Dvtx::VertexLayout> layout = {}, int slices = 48)
	{
		using namespace Dvtx;
		using Type = Dvtx::VertexLayout::ElementType;

		if (!layout)
		{
			layout = Dvtx::VertexLayout{};
			layout->Append(Type::Position3D);
		}
		if (slices < 3)
		{
			slices = 3;
		}

		// 半径 0.5，所以缩放的 x、z 就是世界直径。半高 0.5，缩放的 y 就是世界高度。
		constexpr float radius = 0.5f;
		constexpr float halfHeight = 0.5f;
		const float step = 2.0f * PI / static_cast<float>(slices);

		VertexBuffer vertices(std::move(*layout));
		std::vector<unsigned short> indices;
		indices.reserve(static_cast<std::size_t>(slices) * 12u);

		// 底环在前，顶环在后。圆心另外放在两环后面。
		for (int i = 0; i < slices; ++i)
		{
			const float angle = step * static_cast<float>(i);
			const float x = std::cos(angle) * radius;
			const float z = std::sin(angle) * radius;
			vertices.EmplaceBack(DirectX::XMFLOAT3{ x, -halfHeight, z });
		}
		for (int i = 0; i < slices; ++i)
		{
			const float angle = step * static_cast<float>(i);
			const float x = std::cos(angle) * radius;
			const float z = std::sin(angle) * radius;
			vertices.EmplaceBack(DirectX::XMFLOAT3{ x, halfHeight, z });
		}
		const auto bottomCenter = static_cast<unsigned short>(vertices.Size());
		vertices.EmplaceBack(DirectX::XMFLOAT3{ 0.0f, -halfHeight, 0.0f });
		const auto topCenter = static_cast<unsigned short>(vertices.Size());
		vertices.EmplaceBack(DirectX::XMFLOAT3{ 0.0f, halfHeight, 0.0f });

		const auto bottom = [](int i) { return static_cast<unsigned short>(i); };
		const auto top = [slices](int i) { return static_cast<unsigned short>(slices + i); };
		for (int i = 0; i < slices; ++i)
		{
			const int next = (i + 1) % slices;
			// 侧面朝外。顺序反过来，外壁才是正面。
			indices.push_back(bottom(i));
			indices.push_back(top(i));
			indices.push_back(bottom(next));
			indices.push_back(bottom(next));
			indices.push_back(top(i));
			indices.push_back(top(next));
			// 底盖朝下，顶盖朝上。
			indices.push_back(bottomCenter);
			indices.push_back(bottom(i));
			indices.push_back(bottom(next));
			indices.push_back(topCenter);
			indices.push_back(top(next));
			indices.push_back(top(i));
		}

		return { std::move(vertices), std::move(indices) };
	}
};
