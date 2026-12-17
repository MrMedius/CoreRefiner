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
	// 一瓣 60 度。起始经度比中心早半瓣。尺寸和标题背景相同。
	constexpr float kHalfSpan = PI / 6.0f;
	constexpr float kCenters[3] = { 0.0f, 2.0f * PI / 3.0f, 4.0f * PI / 3.0f };
	constexpr float kSkyCenters[3] = { PI / 3.0f, PI, 5.0f * PI / 3.0f };
	constexpr float kSolidInner = 80.0f;
	constexpr float kSolidOuter = 100.0f;
	constexpr float kSkyInner = kSolidOuter;
	constexpr float kSkyOuter = kSolidOuter + 1.0f;
	const char* kLitShader = "TitleShell_PS.cso";
	const char* kSkyShaders[3] = {
		"SkyStarSea_PS.cso",
		"SkyGalaxy_PS.cso",
		"SkyCluster_PS.cso",
	};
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
	if (ObjectCodex::FindActiveObjectsByTag<TitleShell>(load_Shell).empty())
	{
		BuildShells_();
	}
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
	// 先丢掉进度条地址，再清加载页自己的号。清号会销毁对象。
	bar_ = nullptr;
	ObjectCodex::ClearTag(load_Shell);
	ObjectCodex::ClearTag(load_Bar);
	dim_.reset();
}

void LoadingManager::BuildShells_()
{
	for (int i = 0; i < 3; ++i)
	{
		ObjectCodex::AcquirePersistent<TitleShell>(load_Shell, gfx_, rg_, kCenters[i] - kHalfSpan, kSolidInner, kSolidOuter, std::string(kLitShader), load_Shell);
		ObjectCodex::AcquirePersistent<TitleShell>(load_Shell, gfx_, rg_, kSkyCenters[i] - kHalfSpan, kSkyInner, kSkyOuter, std::string(kSkyShaders[i]), load_Shell);
	}
}

void LoadingManager::SyncYawFromShells() noexcept
{
	yaw_ = 0.0f;
	// 只读一次标题壳的角度。地址不保存，后面清掉标题壳也不影响这一页。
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
	const std::vector<TitleShell*> shells = ObjectCodex::FindActiveObjectsByTag<TitleShell>(load_Shell);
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
	const std::vector<TitleShell*> shells = ObjectCodex::FindActiveObjectsByTag<TitleShell>(load_Shell);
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
