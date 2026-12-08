#include "TitleScene.h"

#include "Camera.h"
#include "GameStatsCodex.h"
#include "Light/LightSourceCodex.h"
#include "SceneDirector.h"
#include "TitleManager.h"
#include "TitleRenderGraph.h"
#include "UI_Title.h"
#include "Framework/Window/Window.h"

#include <cmath>

namespace
{
	// 白色。点光源加在环境光上面。
	constexpr DirectX::XMFLOAT3 kLightColor{ 1.0f, 1.0f, 1.0f };
	constexpr float kLightIntensity = 8.0f;
	// 光照半径。大于外半径 100，壳上才收得到这盏灯。点阴影远平面仍是 100。
	constexpr float kLightRadius = 200.0f;
	// 常数、一次、二次衰减。
	constexpr float kAttConst = 1.0f;
	constexpr float kAttLin = 0.02f;
	constexpr float kAttQuad = 0.002f;
}

TitleScene::TitleScene(Window& wnd, SceneDirector& director, Rgph::TitleRenderGraph& titleRG, std::function<void()> onSettings)
	:
	wnd_(wnd),
	director_(director),
	titleRG_(titleRG),
	cameras_(wnd.Gfx()),
	uiTitle_(std::make_unique<UI_Title>(wnd.Gfx(), titleRG)),
	language_(GameStatsCodex::GetLanguage())
{
	pTitleManager_ = std::make_unique<TitleManager>(wnd.Gfx(), titleRG);
	uiTitle_->SetOnNewGame([this] { director_.RequestScene(SceneId::Game); });
	uiTitle_->SetOnSettings(std::move(onSettings));
	PlaceMainCamera_();
}

TitleScene::~TitleScene() = default;

void TitleScene::OnEnter()
{
	RefreshIfLanguageChanged_();
	// 只抬开始页。离开时 Reset 会回到 0.15。
	LightSourceCodex::Get().Directional().SetAmbientIntensity(0.8f);
	BorrowLight_();
}

void TitleScene::OnLeave()
{
	LightSourceCodex::Get().Reset();
	light_.reset();
}

void TitleScene::BorrowLight_()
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

void TitleScene::Update(float dt)
{
	RefreshIfLanguageChanged_();

	cameras_.Update(dt, { 0.0f, 0.0f, 0.0f }, &wnd_);
	PlaceMainCamera_();

	pTitleManager_->Update(dt);
	uiTitle_->Update(dt);
}

void TitleScene::Submit()
{
	pTitleManager_->Submit();
	uiTitle_->Submit();
	Camera& viewCam = cameras_.GetActiveCamera();
	LightSourceCodex::Get().BindLightSources(wnd_.Gfx(), viewCam.GetMatrix());
	titleRG_.BindMainCamera(viewCam);

	// 战斗构造得更晚，会把标记链到 gameRG。这里每帧链回开始页，球才会进上面的 lambertian。
	LightSourceCodex::Get().Points().LinkMarkers(wnd_.Gfx(), titleRG_);
	LightSourceCodex::Get().Points().SubmitMarkers(wnd_.Gfx());

	titleRG_.Execute(wnd_.Gfx());

#ifdef _DEBUG
	// 和战斗相同的摄像机窗口。用来把画面换成 Observer。
	cameras_.SpawnWindow(wnd_.Gfx());
	LightSourceCodex::Get().SpawnControlWindow();
	titleRG_.RenderWindows(wnd_.Gfx());
#endif
}

void TitleScene::PlaceMainCamera_() noexcept
{
	// 位置在半径上。偏航再转半圈，前方变成从这里指向原点。
	const float cp = std::cos(theta_);
	const float sp = std::sin(theta_);
	const float cy = std::cos(phi_);
	const float sy = std::sin(phi_);
	Camera& main = cameras_.MainCamera();
	main.SetPos({ kCameraRadius_ * cp * sy, kCameraRadius_ * -sp, kCameraRadius_ * cp * cy });
	main.SetRot({ -theta_, phi_ + 3.14159265f, 0.0f });
}

void TitleScene::RefreshIfLanguageChanged_()
{
	const Language lang = GameStatsCodex::GetLanguage();
	if (lang == language_)
	{
		return;
	}
	language_ = lang;
	uiTitle_->RefreshLabels();
	pTitleManager_->RefreshText();
}
