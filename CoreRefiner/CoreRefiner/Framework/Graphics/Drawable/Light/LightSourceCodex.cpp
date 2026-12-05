#include "Light/LightSourceCodex.h"
#include "Light/DirectionalLight.h"
#include "ConstantBuffers.h"
#include <cstddef>

namespace
{
	constexpr std::size_t kPointLightItemBytes = 48u;
	constexpr std::size_t kPointLightsCBufBytes = 16u + 64u * kPointLightItemBytes;
}

static_assert(sizeof(LightSourceCodex::PointLightItem) == kPointLightItemBytes);
static_assert(offsetof(LightSourceCodex::PointLightItem, radius) == 12u);
static_assert(offsetof(LightSourceCodex::PointLightItem, diffuseIntensity) == 28u);
static_assert(offsetof(LightSourceCodex::PointLightItem, shadowSlot) == 44u);
static_assert(sizeof(LightSourceCodex::PointLightsCBuf) == kPointLightsCBufBytes);
static_assert(offsetof(LightSourceCodex::PointLightsCBuf, ambientAll) == 4u);
static_assert(offsetof(LightSourceCodex::PointLightsCBuf, lights) == 16u);

// --- 通用 ---

LightSourceCodex::~LightSourceCodex() = default;

LightSourceCodex& LightSourceCodex::Get() noexcept
{
	static LightSourceCodex codex;
	return codex;
}

// --- 平行光 ---

void LightSourceCodex::BindDirectional(Graphics& gfx) const noexcept
{
	EnsureDirectional_(gfx);
	ownedDirectional_->Bind(gfx);
}

DirectX::XMFLOAT3 LightSourceCodex::GetDirection() const noexcept
{
	if (ownedDirectional_ != nullptr)
	{
		return ownedDirectional_->GetDirection();
	}
	return { 0.0f, -1.0f, 0.0f };
}

void LightSourceCodex::SpawnControlWindow() noexcept
{
	if (ownedDirectional_ != nullptr)
	{
		ownedDirectional_->SpawnControlWindow();
	}
}

void LightSourceCodex::EnsureDirectional_(Graphics& gfx) const
{
	if (ownedDirectional_ != nullptr)
	{
		return;
	}
	ownedDirectional_ = std::make_unique<DirectionalLight>(gfx);
}

// --- 点光 ---

std::optional<std::uint32_t> LightSourceCodex::AcquirePoint() noexcept
{
	for (std::uint32_t index = 0u; index < kPointMax_; ++index)
	{
		Slot& slot = points_[index];
		if (slot.used)
		{
			continue;
		}
		slot = Slot{};
		slot.used = true;
		return index;
	}
	return std::nullopt;
}

void LightSourceCodex::SetPoint(
	std::uint32_t index,
	DirectX::XMFLOAT3 position,
	DirectX::XMFLOAT3 diffuseColor,
	float diffuseIntensity,
	float radius,
	float attConst,
	float attLin,
	float attQuad,
	bool castsShadow) noexcept
{
	if (index >= kPointMax_ || !points_[index].used)
	{
		return;
	}
	Slot& slot = points_[index];
	slot.position = position;
	slot.diffuseColor = diffuseColor;
	slot.diffuseIntensity = diffuseIntensity;
	slot.radius = radius;
	slot.attConst = attConst;
	slot.attLin = attLin;
	slot.attQuad = attQuad;
	if (!castsShadow)
	{
		slot.castsShadow = false;
		slot.shadowSlot = kNoShadow_;
		return;
	}
	slot.castsShadow = true;
	AssignShadow_(slot);
}

void LightSourceCodex::ReleasePoint(std::uint32_t index) noexcept
{
	if (index >= kPointMax_ || !points_[index].used)
	{
		return;
	}
	points_[index] = Slot{};
}

void LightSourceCodex::ClearPoints() noexcept
{
	points_.fill(Slot{});
}

std::uint32_t LightSourceCodex::PointCount() const noexcept
{
	std::uint32_t count = 0u;
	for (const Slot& slot : points_)
	{
		if (slot.used)
		{
			++count;
		}
	}
	return count;
}

void LightSourceCodex::BindPoints(Graphics& gfx, DirectX::FXMMATRIX view) const noexcept
{
	EnsurePoints_(gfx);
	EnsureDirectional_(gfx);

	PointLightsCBuf upload{};
	upload.ambientAll = ownedDirectional_->GetAmbient();

	std::uint32_t count = 0u;
	for (const Slot& slot : points_)
	{
		if (!slot.used || count >= kPointMax_)
		{
			continue;
		}
		DirectX::XMFLOAT3 viewPos{};
		DirectX::XMStoreFloat3(
			&viewPos,
			DirectX::XMVector3TransformCoord(DirectX::XMLoadFloat3(&slot.position), view));

		PointLightItem& item = upload.lights[count];
		item.viewLightPos = viewPos;
		item.radius = slot.radius;
		item.diffuseColor = slot.diffuseColor;
		item.diffuseIntensity = slot.diffuseIntensity;
		item.attConst = slot.attConst;
		item.attLin = slot.attLin;
		item.attQuad = slot.attQuad;
		item.shadowSlot = slot.shadowSlot;
		++count;
	}
	upload.lightCount = count;
	pointsCbuf_->Update(gfx, upload);
	pointsCbuf_->Bind(gfx);
}

void LightSourceCodex::AssignShadow_(Slot& slot) noexcept
{
	if (slot.shadowSlot != kNoShadow_)
	{
		return;
	}
	for (std::uint32_t shadow = 0u; shadow < kShadowCasterMax_; ++shadow)
	{
		bool taken = false;
		for (const Slot& other : points_)
		{
			if (other.used && other.shadowSlot == shadow)
			{
				taken = true;
				break;
			}
		}
		if (!taken)
		{
			slot.shadowSlot = shadow;
			return;
		}
	}
}

void LightSourceCodex::EnsurePoints_(Graphics& gfx) const
{
	if (pointsCbuf_ != nullptr)
	{
		return;
	}
	pointsCbuf_ = std::make_unique<Bind::PixelConstantBuffer<PointLightsCBuf>>(gfx, PointLightsCBuf{}, 2u);
}
