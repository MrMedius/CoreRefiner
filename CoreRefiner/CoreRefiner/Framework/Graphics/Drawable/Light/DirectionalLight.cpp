#include "DirectionalLight.h"
#include "imgui/imgui.h"
#include <cmath>

DirectionalLight::DirectionalLight()
{
	// 环境光是白乘 0.15，和原来写进颜色里的灰一样亮。
	home = {
		{ 0.0f, -1.0f, 0.0f },
		{ 1.0f, 1.0f, 1.0f },
		0.15f,
		{ 1.0f, 1.0f, 1.0f },
		2.0f,
	};
	Reset();
}

void DirectionalLight::DrawControls() noexcept
{
	ImGui::Text("Ambient");
	ImGui::ColorEdit3("Ambient Color", &cbData.ambient.x);
	ImGui::SliderFloat("Ambient Intensity", &cbData.ambientIntensity, 0.0f, 4.0f, "%.2f");

	ImGui::Text("Direction (degrees)");
	ImGui::SliderFloat("Pitch", &pitch_, -180.0f, 180.0f, "%.1f");
	ImGui::SliderFloat("Yaw", &yaw_, -180.0f, 180.0f, "%.1f");
	DrawDirectionArrow_();

	ImGui::Text("Diffuse");
	ImGui::ColorEdit3("Diffuse Color", &cbData.diffuseColor.x);
	ImGui::SliderFloat("Diffuse Intensity", &cbData.diffuseIntensity, 0.0f, 4.0f, "%.2f");

	if (ImGui::Button("Reset"))
	{
		Reset();
	}
}

void DirectionalLight::Reset() noexcept
{
	cbData = home;
	pitch_ = -45.0f;
	yaw_ = -45.0f;
}

void DirectionalLight::SetAmbientIntensity(float intensity) noexcept
{
	cbData.ambientIntensity = intensity;
}

void DirectionalLight::Bind(Graphics& gfx) const noexcept
{
	if (cbuf_ == nullptr)
	{
		cbuf_ = std::make_unique<Bind::PixelConstantBuffer<DirectionalLightCBuf>>(gfx, 2u);
	}
	auto dataCopy = cbData;
	dataCopy.direction = DirectionFromAngles_();
	cbuf_->Update(gfx, dataCopy);
	cbuf_->Bind(gfx);
}

DirectX::XMFLOAT3 DirectionalLight::GetDirection() const noexcept
{
	return DirectionFromAngles_();
}

DirectX::XMFLOAT3 DirectionalLight::DirectionFromAngles_() const noexcept
{
	using namespace DirectX;
	// 俯仰离开正下方，偏航从世界 -Z 转向 +X。都是 0 时方向是 (0,-1,0)。
	const float pitch = XMConvertToRadians(pitch_);
	const float yaw = XMConvertToRadians(yaw_);
	return {
		sinf(pitch) * sinf(yaw),
		-cosf(pitch),
		-sinf(pitch) * cosf(yaw),
	};
}

void DirectionalLight::DrawDirectionArrow_() const noexcept
{
	using namespace DirectX;

	const ImVec2 size(120.0f, 120.0f);
	const ImVec2 origin = ImGui::GetCursorScreenPos();
	ImGui::Dummy(size);
	ImDrawList* draw = ImGui::GetWindowDrawList();
	const ImVec2 center(origin.x + size.x * 0.5f, origin.y + size.y * 0.5f);
	draw->AddRectFilled(origin, ImVec2(origin.x + size.x, origin.y + size.y), IM_COL32(24, 26, 30, 255));

	// 镜头在 -Z 斜上方。画面右侧是世界 +X。箭头沿光线前进方向，不要反过来。
	const XMMATRIX view = XMMatrixLookAtLH(
		XMVectorSet(0.0f, 0.85f, -1.15f, 0.0f),
		XMVectorZero(),
		XMVectorSet(0.0f, 1.0f, 0.0f, 0.0f));
	const float pixelsPerUnit = 46.0f;
	auto toScreen = [&](XMVECTOR world) -> ImVec2
	{
		XMFLOAT3 viewPos{};
		XMStoreFloat3(&viewPos, XMVector3Transform(world, view));
		return ImVec2(center.x + viewPos.x * pixelsPerUnit, center.y - viewPos.y * pixelsPerUnit);
	};

	constexpr int kSlices = 16;
	ImVec2 ringPrev = toScreen(XMVectorSet(0.72f, 0.0f, 0.0f, 0.0f));
	for (int i = 1; i <= kSlices; ++i)
	{
		const float angle = XM_2PI * static_cast<float>(i) / static_cast<float>(kSlices);
		const ImVec2 ringNext = toScreen(XMVectorSet(cosf(angle) * 0.72f, 0.0f, sinf(angle) * 0.72f, 0.0f));
		draw->AddLine(ringPrev, ringNext, IM_COL32(90, 96, 110, 255), 1.0f);
		ringPrev = ringNext;
	}

	const XMFLOAT3 dirStored = DirectionFromAngles_();
	XMVECTOR dir = XMVector3Normalize(XMLoadFloat3(&dirStored));
	// 箭头顶边的横轴。光线几乎垂直时改用世界 X。
	XMVECTOR side = XMVector3Cross(dir, XMVectorSet(0.0f, 1.0f, 0.0f, 0.0f));
	if (XMVectorGetX(XMVector3LengthSq(side)) < 1.0e-6f)
	{
		side = XMVectorSet(1.0f, 0.0f, 0.0f, 0.0f);
	}
	side = XMVector3Normalize(side);

	const XMVECTOR tail = XMVectorScale(dir, -0.15f);
	const XMVECTOR neck = XMVectorScale(dir, 0.48f);
	const XMVECTOR tip = XMVectorScale(dir, 0.82f);
	const XMVECTOR left = XMVectorAdd(neck, XMVectorScale(side, 0.18f));
	const XMVECTOR right = XMVectorSubtract(neck, XMVectorScale(side, 0.18f));
	const ImU32 color = IM_COL32(255, 214, 64, 255);
	draw->AddLine(toScreen(tail), toScreen(neck), color, 2.0f);
	draw->AddLine(toScreen(tip), toScreen(left), color, 2.0f);
	draw->AddLine(toScreen(tip), toScreen(right), color, 2.0f);
	draw->AddLine(toScreen(left), toScreen(right), color, 2.0f);
}
