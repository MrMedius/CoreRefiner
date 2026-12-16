#include "LoadingScene.h"

#include "Camera.h"
#include "SceneDirector.h"
#include "InputCodex.h"
#include "LoadingManager.h"
#include "TitleRenderGraph.h"
#include "Light/LightSourceCodex.h"
#include "Framework/Window/Window.h"

#include <memory>

namespace
{
	// 与标题相同。白色，强度 8，半径 200，衰减 1 / 0.01 / 0.0015，投影。
	constexpr DirectX::XMFLOAT3 kLightColor{ 1.0f, 1.0f, 1.0f };
	constexpr float kLightIntensity = 8.0f;
	constexpr float kLightRadius = 200.0f;
	constexpr float kAttConst = 1.0f;
	constexpr float kAttLin = 0.01f;
	constexpr float kAttQuad = 0.0015f;
	// 标题进入时把环境光抬到这个值。
	constexpr float kAmbient = 0.6f;
	// 进度从 0 走到 1 用的秒数。真正的加载步骤还没接上，先用时间走满。
	constexpr float kFillSeconds = 0.5f;
}

LoadingScene::LoadingScene(Window& wnd, SceneDirector& director, Rgph::TitleRenderGraph& titleRG)
	:
	wnd_(wnd),
	director_(director),
	titleRG_(titleRG),
	pManager_(std::make_unique<LoadingManager>(wnd.Gfx(), titleRG)),
	cameras_(wnd.Gfx())
{
	// 容器构造已经有 Game Camera。这颗只给加载页。不调用容器的 Update。
	cam_ = &cameras_.AddCamera(std::make_shared<Camera>(wnd.Gfx(), "Loading Camera"));
	cameras_.SetActiveCamera(*cam_);
	rig_.Bind(*cam_);
	PlaceHome_();
}

LoadingScene::~LoadingScene() = default;

void LoadingScene::OnEnter()
{
	LightSourceCodex::Get().Directional().SetAmbientIntensity(kAmbient);
	BorrowLight_();
	if (cam_ != nullptr)
	{
		cameras_.SetActiveCamera(*cam_);
	}
	PlaceHome_();
	elapsed_ = 0.0f;
	filled_ = false;
	if (pManager_ != nullptr)
	{
		// 进度条和灰色在这一帧就要画，所以先造好。
		pManager_->Prepare();
		pManager_->SyncYawFromShells();
		pManager_->SetProgress(0.0f);
	}
}

void LoadingScene::OnLeave()
{
	if (pManager_ != nullptr)
	{
		// 进度条和灰色只在加载页存在。先删掉，再还灯。
		pManager_->Release();
	}
	// 先清光源，再丢掉编号。顺序和标题离开时一样。
	LightSourceCodex::Get().Reset();
	light_.reset();
}

void LoadingScene::Update(float dt)
{
	elapsed_ += dt;
	if (elapsed_ > kFillSeconds)
	{
		elapsed_ = kFillSeconds;
	}
	if (cam_ != nullptr)
	{
		// 和标题菜单打开时一样。以家为中心轻轻偏，不吃屏幕边缘。
		const int mouseX = InputCodex::Get().MouseX();
		const int mouseY = InputCodex::Get().MouseY();
		rig_.Follow(dt, mouseX, mouseY);
	}
	if (pManager_ != nullptr)
	{
		pManager_->Update(dt);
		pManager_->SetProgress(elapsed_ / kFillSeconds);
	}
	// 走满的这一帧先画出满条。下一帧再进入目标，避免满条还没提交就切走。
	if (elapsed_ >= kFillSeconds)
	{
		if (filled_)
		{
			director_.Arrive();
		}
		filled_ = true;
	}
}

void LoadingScene::Submit()
{
	if (pManager_ != nullptr)
	{
		pManager_->Submit();
	}

	Camera& viewCam = cameras_.GetActiveCamera();
	LightSourceCodex::Get().BindLightSources(wnd_.Gfx(), viewCam.GetMatrix());
	titleRG_.BindMainCamera(viewCam);
	// 战斗会把标记链到另一张图。这里链回标题图，壳才收得到这盏灯的影子。
	LightSourceCodex::Get().Points().LinkMarkers(wnd_.Gfx(), titleRG_);
	LightSourceCodex::Get().Points().SubmitMarkers(wnd_.Gfx());
	titleRG_.Execute(wnd_.Gfx());
}

void LoadingScene::BorrowLight_()
{
	auto& points = LightSourceCodex::Get().Points();
	if (!light_.has_value())
	{
		light_ = points.Acquire();
	}
	if (!light_.has_value())
	{
		return;
	}
	points.Set(*light_, { 0.0f, 0.0f, 0.0f }, kLightColor, kLightIntensity, kLightRadius, kAttConst, kAttLin, kAttQuad, true);
}

void LoadingScene::PlaceHome_() noexcept
{
	if (cam_ == nullptr)
	{
		return;
	}
	// 半径 30，在 (0, 0, -30)，朝向原点。跟鼠标的偏移清掉。
	rig_.GoHome();
}
