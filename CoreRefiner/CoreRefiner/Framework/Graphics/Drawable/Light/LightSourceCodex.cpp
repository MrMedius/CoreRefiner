#include "Light/LightSourceCodex.h"
#include "imgui/imgui.h"

// --- 通用 ---

LightSourceCodex::~LightSourceCodex() = default;

LightSourceCodex& LightSourceCodex::Get() noexcept
{
	static LightSourceCodex codex;
	return codex;
}

void LightSourceCodex::BindLightSources(Graphics& gfx, DirectX::FXMMATRIX view) const noexcept
{
	directional_.Bind(gfx);
	points_.Bind(gfx, view, directional_.GetAmbient());
}

void LightSourceCodex::Reset() noexcept
{
	directional_.Reset();
	points_.Clear();
}

void LightSourceCodex::SpawnControlWindow() noexcept
{
	if (!ImGui::Begin("Lights"))
	{
		ImGui::End();
		return;
	}

	const char* kindItems[] = { "Directional", "Point" };
	if (controlKind_ < 0 || controlKind_ > 1)
	{
		controlKind_ = 0;
	}
	ImGui::Combo("Light Type", &controlKind_, kindItems, 2);

	// --- 平行光 ---
	if (controlKind_ == 0)
	{
		directional_.DrawControls();
	}
	// --- 点光 ---
	else
	{
		points_.DrawControls();
	}
	ImGui::End();
}
