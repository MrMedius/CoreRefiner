#include "LoadingManager.h"

#include "ObjectCodex.h"
#include "Title/TitleShell.h"
#include "Framework/Helpers/Mathematics/Math.h"

namespace
{
	// 与标题相同，每秒 10 度。
	constexpr float kYawSpeed = 10.0f * PI / 180.0f;
}

void LoadingManager::SyncYawFromShells() noexcept
{
	yaw_ = 0.0f;
	const std::vector<TitleShell*> shells = ObjectCodex::FindActiveObjectsByTag<TitleShell>(Title_Shell);
	if (!shells.empty() && shells.front() != nullptr)
	{
		yaw_ = shells.front()->GetRotation().y;
	}
}

void LoadingManager::Update(float dt)
{
	yaw_ -= kYawSpeed * dt;
	TurnShells_();
}

void LoadingManager::Submit()
{
	const std::vector<TitleShell*> shells = ObjectCodex::FindActiveObjectsByTag<TitleShell>(Title_Shell);
	for (TitleShell* shell : shells)
	{
		if (shell != nullptr && shell->IsActive())
		{
			shell->Submit();
		}
	}
}

void LoadingManager::TurnShells_() noexcept
{
	const std::vector<TitleShell*> shells = ObjectCodex::FindActiveObjectsByTag<TitleShell>(Title_Shell);
	for (TitleShell* shell : shells)
	{
		if (shell == nullptr || !shell->IsActive() || shell->GetParent() != nullptr)
		{
			continue;
		}
		shell->GetTransform().SetRotationRaw({ 0.0f, yaw_, 0.0f });
	}
}
