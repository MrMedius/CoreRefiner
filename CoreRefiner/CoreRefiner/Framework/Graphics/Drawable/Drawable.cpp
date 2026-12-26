#include "Drawable.h"
#include "GraphicsThrowMacros.h"
#include "IndexBuffer.h"
#include <cassert>
#include "BindableCommon.h"
#include "BindableCodex.h"

using namespace Bind;

void Drawable::Submit(size_t channelFilter) const noexcept
{
	for( const auto& tech : techniques )
	{
		tech.Submit( *this, channelFilter);
	}
}

void Drawable::AddTechnique( Technique tech_in ) noexcept
{
	tech_in.InitializeParentReferences( *this );
	techniques.push_back( std::move( tech_in ) );
}

void Drawable::Bind( Graphics& gfx ) const noxnd
{
	pTopology->Bind( gfx );
	pIndices->Bind( gfx );
	pVertices->Bind( gfx );
}


void Drawable::Accept(TechniqueProbe& probe)
{
	for (auto& t : techniques)
	{
		t.Accept(probe);
	}
}

UINT Drawable::GetIndexCount() const noxnd
{
	return pIndices->GetCount();
}

void Drawable::LinkTechniques(Rgph::RenderGraph& rg)
{
	for (auto& tech : techniques)
	{
		tech.Link(rg);
	}
}

Drawable::~Drawable()
{}

void Drawable::SetPosition(DirectX::XMFLOAT3 pos) noexcept
{
	trans.SetPosition(pos.x, pos.y, pos.z);
}

void Drawable::SetRotation(float roll, float pitch, float yaw) noexcept
{
	trans.SetRotationDegreeToRad(roll, pitch, yaw);
}

void Drawable::SetRotationRad(float x, float y, float z) noexcept
{
	trans.SetRotationRad(x, y, z);
}

void Drawable::SetScale(DirectX::XMFLOAT3 size) noexcept
{
	trans.SetScale(size.x, size.y, size.z);
}

std::shared_ptr<Bind::VertexBuffer> Drawable::ShareVertices() const noexcept
{
	return pVertices;
}

std::shared_ptr<Bind::IndexBuffer> Drawable::ShareIndices() const noexcept
{
	return pIndices;
}

std::shared_ptr<Bind::Topology> Drawable::ShareTopology() const noexcept
{
	return pTopology;
}

DirectX::XMFLOAT3 Drawable::GetPosition() const noexcept
{
	return trans.GetPosition();
}

DirectX::XMFLOAT3 Drawable::GetRotationRaw() const noexcept
{
	return trans.GetRotationRaw();
}

DirectX::XMFLOAT3 Drawable::GetScale() const noexcept
{
	return trans.GetScale();
}

void Drawable::SetLocalBounds(DirectX::XMFLOAT3 minCorner, DirectX::XMFLOAT3 maxCorner) noexcept
{
	// 对角写反时先换成最小角和最大角，后面变换 8 个角才不会得到空盒。
	localBoundsMin_ = {
		minCorner.x < maxCorner.x ? minCorner.x : maxCorner.x,
		minCorner.y < maxCorner.y ? minCorner.y : maxCorner.y,
		minCorner.z < maxCorner.z ? minCorner.z : maxCorner.z
	};
	localBoundsMax_ = {
		minCorner.x > maxCorner.x ? minCorner.x : maxCorner.x,
		minCorner.y > maxCorner.y ? minCorner.y : maxCorner.y,
		minCorner.z > maxCorner.z ? minCorner.z : maxCorner.z
	};
	hasLocalBounds_ = true;
}

void Drawable::ClearLocalBounds() noexcept
{
	hasLocalBounds_ = false;
}

bool Drawable::HasLocalBounds() const noexcept
{
	return hasLocalBounds_;
}

bool Drawable::TryGetLocalBounds(DirectX::XMFLOAT3& outMin, DirectX::XMFLOAT3& outMax) const noexcept
{
	if (!hasLocalBounds_)
	{
		return false;
	}
	outMin = localBoundsMin_;
	outMax = localBoundsMax_;
	return true;
}

bool Drawable::TryGetWorldBounds(DirectX::XMFLOAT3& outMin, DirectX::XMFLOAT3& outMax) const noexcept
{
	if (!hasLocalBounds_)
	{
		return false;
	}

	const DirectX::XMMATRIX world = GetTransformXM();
	// 本地盒的 8 个角。旋转后世界盒要重新包住这些角。
	const DirectX::XMFLOAT3 corners[8] =
	{
		{ localBoundsMin_.x, localBoundsMin_.y, localBoundsMin_.z },
		{ localBoundsMax_.x, localBoundsMin_.y, localBoundsMin_.z },
		{ localBoundsMin_.x, localBoundsMax_.y, localBoundsMin_.z },
		{ localBoundsMax_.x, localBoundsMax_.y, localBoundsMin_.z },
		{ localBoundsMin_.x, localBoundsMin_.y, localBoundsMax_.z },
		{ localBoundsMax_.x, localBoundsMin_.y, localBoundsMax_.z },
		{ localBoundsMin_.x, localBoundsMax_.y, localBoundsMax_.z },
		{ localBoundsMax_.x, localBoundsMax_.y, localBoundsMax_.z },
	};

	DirectX::XMFLOAT3 worldMin{};
	DirectX::XMFLOAT3 worldMax{};
	for (int i = 0; i < 8; ++i)
	{
		DirectX::XMFLOAT3 worldCorner{};
		DirectX::XMStoreFloat3(
			&worldCorner,
			DirectX::XMVector3TransformCoord(DirectX::XMLoadFloat3(&corners[i]), world));
		if (i == 0)
		{
			worldMin = worldCorner;
			worldMax = worldCorner;
			continue;
		}
		worldMin.x = worldCorner.x < worldMin.x ? worldCorner.x : worldMin.x;
		worldMin.y = worldCorner.y < worldMin.y ? worldCorner.y : worldMin.y;
		worldMin.z = worldCorner.z < worldMin.z ? worldCorner.z : worldMin.z;
		worldMax.x = worldCorner.x > worldMax.x ? worldCorner.x : worldMax.x;
		worldMax.y = worldCorner.y > worldMax.y ? worldCorner.y : worldMax.y;
		worldMax.z = worldCorner.z > worldMax.z ? worldCorner.z : worldMax.z;
	}

	outMin = worldMin;
	outMax = worldMax;
	return true;
}