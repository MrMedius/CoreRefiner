#include "PointLights.h"
#include "Light/SolidSphere.h"
#include "Channels.h"
#include "ConstantBuffers.h"
#include "Graphics.h"
#include "imgui/imgui.h"
#include <cstddef>
#include <cstdio>

namespace
{
	constexpr std::size_t kPointLightItemBytes = 48u;
	constexpr std::size_t kPointLightsCBufBytes = 16u + 64u * kPointLightItemBytes;
}

static_assert(sizeof(PointLights::PointLightItem) == kPointLightItemBytes);
static_assert(offsetof(PointLights::PointLightItem, radius) == 12u);
static_assert(offsetof(PointLights::PointLightItem, diffuseIntensity) == 28u);
static_assert(offsetof(PointLights::PointLightItem, shadowSlot) == 44u);
static_assert(sizeof(PointLights::PointLightsCBuf) == kPointLightsCBufBytes);
static_assert(offsetof(PointLights::PointLightsCBuf, ambientAll) == 4u);
static_assert(offsetof(PointLights::PointLightsCBuf, lights) == 16u);
static_assert(sizeof(PointLights::PointShadowCBuf) == 64u);
static_assert(offsetof(PointLights::PointShadowCBuf, cameraPos) == 16u);
static_assert(offsetof(PointLights::PointShadowCBuf, cameraRight) == 32u);
static_assert(offsetof(PointLights::PointShadowCBuf, cameraUp) == 48u);

PointLights::~PointLights() = default;

void PointLights::Slot::DrawControls() noexcept
{
	ImGui::Text("Position");
	ImGui::SliderFloat("X", &position_.x, -100.0f, 100.0f, "%.1f");
	ImGui::SliderFloat("Y", &position_.y, -100.0f, 100.0f, "%.1f");
	ImGui::SliderFloat("Z", &position_.z, -100.0f, 100.0f, "%.1f");

	ImGui::Text("Intensity/Color");
	ImGui::SliderFloat("Intensity", &diffuseIntensity_, 0.0f, 8.0f, "%.2f");
	ImGui::ColorEdit3("Diffuse Color", &diffuseColor_.x);
	ImGui::SliderFloat("Radius", &radius_, 0.0f, 200.0f, "%.1f");

	ImGui::Text("Falloff");
	ImGui::SliderFloat("Constant", &attConst_, 0.05f, 10.0f, "%.2f", 4.0f);
	ImGui::SliderFloat("Linear", &attLin_, 0.0001f, 4.0f, "%.4f", 8.0f);
	ImGui::SliderFloat("Quadratic", &attQuad_, 0.0000001f, 10.0f, "%.7f", 10.0f);

	if (ImGui::Checkbox("Cast Shadow", &castsShadow_))
	{
		if (!castsShadow_)
		{
			shadowSlot_ = kNoShadow_;
		}
	}
	if (shadowSlot_ == kNoShadow_)
	{
		ImGui::Text("Shadow Slot: none");
	}
	else
	{
		ImGui::Text("Shadow Slot: %u", shadowSlot_);
	}

	ImGui::Checkbox("Show Sphere", &showSphere_);
}

void PointLights::Slot::Acquire() noexcept
{
	*this = Slot{};
	used_ = true;
}

void PointLights::Slot::Release() noexcept
{
	*this = Slot{};
}

void PointLights::Slot::Apply(
	DirectX::XMFLOAT3 position,
	DirectX::XMFLOAT3 diffuseColor,
	float diffuseIntensity,
	float radius,
	float attConst,
	float attLin,
	float attQuad,
	bool castsShadow) noexcept
{
	position_ = position;
	diffuseColor_ = diffuseColor;
	diffuseIntensity_ = diffuseIntensity;
	radius_ = radius;
	attConst_ = attConst;
	attLin_ = attLin;
	attQuad_ = attQuad;
	if (!castsShadow)
	{
		castsShadow_ = false;
		shadowSlot_ = kNoShadow_;
		return;
	}
	castsShadow_ = true;
}

void PointLights::DrawControls() noexcept
{
	std::uint32_t usedIndex[kPointMax_]{};
	int usedCount = 0;
	int selected = -1;
	for (std::uint32_t index = 0u; index < kPointMax_; ++index)
	{
		if (!lights_[index].IsUsed())
		{
			continue;
		}
		if (controlPoint_.has_value() && *controlPoint_ == index)
		{
			selected = usedCount;
		}
		usedIndex[usedCount] = index;
		++usedCount;
	}
	if (usedCount == 0)
	{
		controlPoint_.reset();
		ImGui::Text("No point lights acquired");
		return;
	}
	if (selected < 0)
	{
		selected = 0;
		controlPoint_ = usedIndex[0];
	}

	char labels[kPointMax_][8]{};
	const char* labelPtrs[kPointMax_]{};
	for (int i = 0; i < usedCount; ++i)
	{
		std::snprintf(labels[i], sizeof(labels[i]), "%u", usedIndex[i]);
		labelPtrs[i] = labels[i];
	}
	ImGui::Combo("Index", &selected, labelPtrs, usedCount);
	controlPoint_ = usedIndex[selected];

	Slot& slot = lights_[*controlPoint_];
	slot.DrawControls();
	if (slot.CastsShadow())
	{
		AssignShadow_(slot);
	}
}

std::optional<std::uint32_t> PointLights::Acquire() noexcept
{
	for (std::uint32_t index = 0u; index < kPointMax_; ++index)
	{
		Slot& slot = lights_[index];
		if (slot.IsUsed())
		{
			continue;
		}
		slot.Acquire();
		return index;
	}
	return std::nullopt;
}

void PointLights::Set(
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
	if (index >= kPointMax_ || !lights_[index].IsUsed())
	{
		return;
	}
	Slot& slot = lights_[index];
	slot.Apply(position, diffuseColor, diffuseIntensity, radius, attConst, attLin, attQuad, castsShadow);
	if (slot.CastsShadow())
	{
		AssignShadow_(slot);
	}
}

void PointLights::Release(std::uint32_t index) noexcept
{
	if (index >= kPointMax_ || !lights_[index].IsUsed())
	{
		return;
	}
	lights_[index].Release();
}

void PointLights::Clear() noexcept
{
	for (Slot& slot : lights_)
	{
		slot.Release();
	}
}

std::uint32_t PointLights::Count() const noexcept
{
	std::uint32_t count = 0u;
	for (const Slot& slot : lights_)
	{
		if (slot.IsUsed())
		{
			++count;
		}
	}
	return count;
}

std::uint32_t PointLights::CopyShadowCasters(ShadowCaster* out, std::uint32_t capacity) const noexcept
{
	if (out == nullptr || capacity == 0u)
	{
		return 0u;
	}
	std::uint32_t count = 0u;
	for (const Slot& slot : lights_)
	{
		if (!slot.IsUsed() || slot.ShadowSlot() == kNoShadow_ || slot.ShadowSlot() >= kShadowCasterMax_)
		{
			continue;
		}
		if (count >= capacity)
		{
			break;
		}
		out[count].position = slot.Position();
		out[count].shadowSlot = slot.ShadowSlot();
		++count;
	}
	return count;
}

void PointLights::Bind(Graphics& gfx, DirectX::FXMMATRIX view, DirectX::XMFLOAT3 ambientAll) const noexcept
{
	EnsureBuffer_(gfx);
	EnsureShadow_(gfx);

	PointLightsCBuf upload{};
	upload.ambientAll = ambientAll;

	std::uint32_t count = 0u;
	for (const Slot& slot : lights_)
	{
		if (!slot.IsUsed() || count >= kPointMax_)
		{
			continue;
		}
		const DirectX::XMFLOAT3 position = slot.Position();
		DirectX::XMFLOAT3 viewPos{};
		DirectX::XMStoreFloat3(
			&viewPos,
			DirectX::XMVector3TransformCoord(DirectX::XMLoadFloat3(&position), view));

		PointLightItem& item = upload.lights[count];
		item.viewLightPos = viewPos;
		item.radius = slot.Radius();
		item.diffuseColor = slot.DiffuseColor();
		item.diffuseIntensity = slot.DiffuseIntensity();
		item.attConst = slot.AttConst();
		item.attLin = slot.AttLin();
		item.attQuad = slot.AttQuad();
		item.shadowSlot = slot.ShadowSlot();
		++count;
	}
	upload.lightCount = count;
	pointsCbuf_->Update(gfx, upload);
	pointsCbuf_->Bind(gfx);

	// 近远和偏差用结构体里的默认值。镜头位置和轴向跟这一帧的 view 走，和 viewLightPos 是同一套变换。
	PointShadowCBuf shadow{};
	DirectX::XMVECTOR determinant = DirectX::XMVectorZero();
	const DirectX::XMMATRIX inverseView = DirectX::XMMatrixInverse(&determinant, view);
	DirectX::XMStoreFloat3(&shadow.cameraPos, inverseView.r[3]);
	DirectX::XMFLOAT4X4 stored{};
	DirectX::XMStoreFloat4x4(&stored, view);
	DirectX::XMStoreFloat3(
		&shadow.cameraRight,
		DirectX::XMVector3Normalize(DirectX::XMVectorSet(stored._11, stored._21, stored._31, 0.0f)));
	DirectX::XMStoreFloat3(
		&shadow.cameraUp,
		DirectX::XMVector3Normalize(DirectX::XMVectorSet(stored._12, stored._22, stored._32, 0.0f)));
	shadowCbuf_->Update(gfx, shadow);
	shadowCbuf_->Bind(gfx);
}

void PointLights::LinkMarkers(Graphics& gfx, Rgph::RenderGraph& rg) noexcept
{
	// 球的步骤只能链一次。换图就丢掉，下一帧按新图重建。
	if (markerRg_ != &rg)
	{
		for (auto& marker : markers_)
		{
			marker.reset();
		}
	}
	markerGfx_ = &gfx;
	markerRg_ = &rg;
}

void PointLights::SubmitMarkers(Graphics& gfx)
{
	if (markerGfx_ == nullptr || markerRg_ == nullptr)
	{
		return;
	}
	for (std::uint32_t index = 0u; index < kPointMax_; ++index)
	{
		const Slot& slot = lights_[index];
		if (!slot.IsUsed() || !slot.ShowSphere())
		{
			continue;
		}
		EnsureMarker_(index);
		markers_[index]->SetPos(slot.Position());
		markers_[index]->SetColor(gfx, slot.DiffuseColor());
		markers_[index]->Submit(Chan::main);
	}
}

void PointLights::AssignShadow_(Slot& slot) noexcept
{
	if (slot.ShadowSlot() != kNoShadow_)
	{
		return;
	}
	for (std::uint32_t shadow = 0u; shadow < kShadowCasterMax_; ++shadow)
	{
		bool taken = false;
		for (const Slot& other : lights_)
		{
			if (other.IsUsed() && other.ShadowSlot() == shadow)
			{
				taken = true;
				break;
			}
		}
		if (!taken)
		{
			slot.SetShadowSlot(shadow);
			return;
		}
	}
}

void PointLights::EnsureBuffer_(Graphics& gfx) const
{
	if (pointsCbuf_ != nullptr)
	{
		return;
	}
	pointsCbuf_ = std::make_unique<Bind::PixelConstantBuffer<PointLightsCBuf>>(gfx, PointLightsCBuf{}, 4u);
}

void PointLights::EnsureShadow_(Graphics& gfx) const
{
	if (shadowCbuf_ != nullptr)
	{
		return;
	}
	shadowCbuf_ = std::make_unique<Bind::PixelConstantBuffer<PointShadowCBuf>>(gfx, PointShadowCBuf{}, 5u);
}

void PointLights::EnsureMarker_(std::uint32_t index)
{
	if (markers_[index] != nullptr || markerGfx_ == nullptr || markerRg_ == nullptr)
	{
		return;
	}
	// 第三参为真：这颗球自己一份颜色，不和同半径的白球共用。
	markers_[index] = std::make_unique<SolidSphere>(*markerGfx_, kMarkerRadius_, true);
	markers_[index]->LinkTechniques(*markerRg_);
}
