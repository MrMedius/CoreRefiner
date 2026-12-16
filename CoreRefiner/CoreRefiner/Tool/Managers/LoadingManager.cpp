#include "LoadingManager.h"

#include "Canvas2D.h"
#include "Channels.h"
#include "Colors.h"
#include "Graphics.h"
#include "Title/LoadBar.h"
#include "ObjectCodex.h"
#include "Title/TitleShell.h"
#include "Framework/Helpers/Mathematics/Math.h"

namespace
{
	// 与标题相同，每秒 10 度。
	constexpr float kYawSpeed = 10.0f * PI / 180.0f;
}

LoadingManager::LoadingManager(Graphics& gfx, Rgph::RenderGraph& rg)
	:
	gfx_(gfx),
	rg_(rg)
{}

LoadingManager::~LoadingManager()
{
	Release();
}

void LoadingManager::Prepare()
{
	if (bar_ == nullptr)
	{
		// 放进对象池并启动。离开时整号清掉。
		bar_ = ObjectCodex::AcquirePersistent<LoadBar>(load_Bar, gfx_, rg_);
	}
	if (dim_ == nullptr)
	{
		// 全屏半透明黑。矩形默认是白的，清成黑。进度条在这条界面之后画，不会被盖住。
		const float centerX = static_cast<float>(SCREEN_WIDTH) * 0.5f;
		const float centerY = static_cast<float>(SCREEN_HEIGHT) * 0.5f;
		dim_ = std::make_unique<Canvas2D>(gfx_, SCREEN_WIDTH, SCREEN_HEIGHT);
		dim_->SetPosition({ centerX, centerY, 0.0f });
		dim_->SetScale({ static_cast<float>(SCREEN_WIDTH), static_cast<float>(SCREEN_HEIGHT), 1.0f });
		dim_->Clear(Color(Colors::Black, 128u));
		dim_->LinkTechniques(rg_);
	}
}

void LoadingManager::Release()
{
	// 先丢掉地址，再清这一号。清号会销毁对象。
	bar_ = nullptr;
	ObjectCodex::ClearTag(load_Bar);
	dim_.reset();
}

void LoadingManager::SyncYawFromShells() noexcept
{
	yaw_ = 0.0f;
	const std::vector<TitleShell*> shells = ObjectCodex::FindActiveObjectsByTag<TitleShell>(title_Shell);
	if (!shells.empty() && shells.front() != nullptr)
	{
		yaw_ = shells.front()->GetRotation().y;
	}
}

void LoadingManager::Update(float dt)
{
	yaw_ -= kYawSpeed * dt;
	TurnShells_(dt);
	if (bar_ != nullptr && bar_->IsActive())
	{
		bar_->Update(dt);
	}
}

void LoadingManager::SetProgress(float progress) noexcept
{
	if (bar_ != nullptr)
	{
		bar_->SetProgress(progress);
	}
}

void LoadingManager::Submit()
{
	const std::vector<TitleShell*> shells = ObjectCodex::FindActiveObjectsByTag<TitleShell>(title_Shell);
	for (TitleShell* shell : shells)
	{
		if (shell != nullptr && shell->IsActive())
		{
			shell->Submit();
		}
	}
	// 图的顺序是壳、界面、进度条。灰在中间，进度条在最前。
	if (dim_ != nullptr)
	{
		dim_->Submit(Chan::ui);
	}
	if (bar_ != nullptr)
	{
		bar_->Submit();
	}
}

void LoadingManager::TurnShells_(float dt)
{
	const std::vector<TitleShell*> shells = ObjectCodex::FindActiveObjectsByTag<TitleShell>(title_Shell);
	for (TitleShell* shell : shells)
	{
		if (shell == nullptr || !shell->IsActive() || shell->GetParent() != nullptr)
		{
			continue;
		}
		shell->GetTransform().SetRotationRaw({ 0.0f, yaw_, 0.0f });
		// 外形在 Update 里才抄走旋转。不调用的话，画面停在离开标题时的角度。
		shell->Update(dt);
	}
}
