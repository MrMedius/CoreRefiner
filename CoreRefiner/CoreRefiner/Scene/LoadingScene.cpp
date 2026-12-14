#include "LoadingScene.h"

#include "Camera.h"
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
	// 标题家位置。半径 30，在 (0, 0, -30)，朝向原点。
	constexpr float kPi = 3.14159265f;
	constexpr float kRadius = 30.0f;
}

LoadingScene::LoadingScene(Window& wnd, SceneDirector& director, Rgph::TitleRenderGraph& titleRG)
	:
	wnd_(wnd),
	director_(director),
	titleRG_(titleRG),
	pManager_(std::make_unique<LoadingManager>()),
	cameras_(wnd.Gfx())
{
	// 容器构造已经有 Game Camera。这颗只给加载页，不跟鼠标。
	cam_ = &cameras_.AddCamera(std::make_shared<Camera>(wnd.Gfx(), "Loading Camera"));
	cameras_.SetActiveCamera(*cam_);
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
	if (pManager_ != nullptr)
	{
		pManager_->SyncYawFromShells();
	}
}

void LoadingScene::OnLeave()
{
	// 先清光源，再丢掉编号。顺序和标题离开时一样。
	LightSourceCodex::Get().Reset();
	light_.reset();
}

void LoadingScene::Update(float dt)
{
	if (pManager_ != nullptr)
	{
		pManager_->Update(dt);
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
	cam_->SetPos({ 0.0f, 0.0f, -kRadius });
	// x 是 pitch，y 是 yaw。偏航再转半圈，前方指向原点。
	cam_->SetRot({ 0.0f, kPi + kPi, 0.0f });
}
