#include "DirectionalLight.h"
#include "imgui/imgui.h"
#include <cmath>

DirectionalLight::DirectionalLight(Graphics& gfx)
	:
	// 像素 b2。和 DirectionalLight.hlsli 一致。
	cbuf(gfx, 2u)
{
	// 朝下的方向、环境光、颜色、强度、占位矩阵。俯仰为 0 时方向就是这一份。
	home = {
		{ 0.0f, -1.0f, 0.0f },
		{ 0.15f, 0.15f, 0.15f },
		{ 1.0f, 1.0f, 1.0f },
		1.0f,
		DirectX::XMMatrixIdentity(),
	};
	Reset();
}

void DirectionalLight::SpawnControlWindow() noexcept
{
	if (ImGui::Begin("Directional"))
	{
		ImGui::Text("Direction (degrees)");
		ImGui::SliderFloat("Pitch", &pitch_, -180.0f, 180.0f, "%.1f");
		ImGui::SliderFloat("Yaw", &yaw_, -180.0f, 180.0f, "%.1f");
		DrawDirectionArrow_();

		ImGui::Text("Intensity/Color");
		ImGui::SliderFloat("Intensity", &cbData.diffuseIntensity, 0.0f, 4.0f, "%.2f");
		ImGui::ColorEdit3("Diffuse Color", &cbData.diffuseColor.x);
		ImGui::ColorEdit3("Ambient", &cbData.ambient.x);

		ImGui::Text("Shadow volume");
		ImGui::SliderFloat("Focus X", &focus_.x, -80.0f, 80.0f, "%.1f");
		ImGui::SliderFloat("Focus Y", &focus_.y, -80.0f, 80.0f, "%.1f");
		ImGui::SliderFloat("Focus Z", &focus_.z, -80.0f, 80.0f, "%.1f");
		ImGui::SliderFloat("Radius", &radius_, 5.0f, 200.0f, "%.1f");

		if (ImGui::Button("Reset"))
		{
			Reset();
		}
	}
	ImGui::End();
}

void DirectionalLight::Reset() noexcept
{
	cbData = home;
	pitch_ = 45.0f;
	yaw_ = 135.0f;
	focus_ = { 0.0f, 0.0f, 0.0f };
	radius_ = 40.0f;
}

void DirectionalLight::Bind(Graphics& gfx) const noexcept
{
	auto dataCopy = cbData;
	dataCopy.direction = DirectionFromAngles_();
	dataCopy.lightViewProj = ViewProj_();
	cbuf.Update(gfx, dataCopy);
	cbuf.Bind(gfx);
}

void DirectionalLight::SetFocus(DirectX::XMFLOAT3 focus) noexcept
{
	focus_ = focus;
}

DirectX::XMMATRIX DirectionalLight::ViewProj_() const noexcept
{
	using namespace DirectX;

	const auto dirStored = DirectionFromAngles_();
	XMVECTOR dir = XMLoadFloat3(&dirStored);
	if (XMVectorGetX(XMVector3LengthSq(dir)) < 1.0e-8f)
	{
		dir = XMVectorSet(0.0f, -1.0f, 0.0f, 0.0f);
	}
	dir = XMVector3Normalize(dir);

	const XMVECTOR focus = XMLoadFloat3(&focus_);
	const float radius = radius_ > 1.0f ? radius_ : 1.0f;
	const XMVECTOR eye = XMVectorSubtract(focus, XMVectorScale(dir, radius));
	XMVECTOR up = XMVectorSet(0.0f, 1.0f, 0.0f, 0.0f);
	if (fabsf(XMVectorGetX(XMVector3Dot(dir, up))) > 0.99f)
	{
		up = XMVectorSet(0.0f, 0.0f, 1.0f, 0.0f);
	}
	const XMMATRIX view = XMMatrixLookAtLH(eye, focus, up);
	const XMMATRIX proj = XMMatrixOrthographicLH(radius * 2.0f, radius * 2.0f, 0.1f, radius * 2.0f);
	return view * proj;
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

	// 小窗的像素大小。center 是箭头所在平面的中心。
	const ImVec2 size(120.0f, 120.0f);
	const ImVec2 origin = ImGui::GetCursorScreenPos();
	ImGui::Dummy(size);
	ImDrawList* draw = ImGui::GetWindowDrawList();
	const ImVec2 center(origin.x + size.x * 0.5f, origin.y + size.y * 0.5f);
	draw->AddRectFilled(origin, ImVec2(origin.x + size.x, origin.y + size.y), IM_COL32(24, 26, 30, 255));

	// 和战斗镜头一样站在 -Z 斜上方。viewPos.x 是世界 +X，画面右侧。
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

	// 水平参考圈。用来看出箭头是朝下还是倾斜。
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
	// side 是箭头顶边用的横轴。光线几乎垂直时改用世界 X，避免叉积变成零。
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
