#include "TitleScene.h"

#include "Camera.h"
#include "GameStatsCodex.h"
#include "SceneDirector.h"
#include "TitleManager.h"
#include "TitleRenderGraph.h"
#include "UI_Title.h"
#include "Framework/Window/Window.h"

#include <cmath>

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
	titleRG_.BindMainCamera(cameras_.GetActiveCamera());
	titleRG_.Execute(wnd_.Gfx());

#ifdef _DEBUG
	// 和战斗相同的摄像机窗口。用来把画面换成 Observer。
	cameras_.SpawnWindow(wnd_.Gfx());
#endif
}

void TitleScene::PlaceMainCamera_() noexcept
{
	// 位置在半径上。俯仰和偏航让镜头的前方等于从原点指向这里的方向。
	const float cp = std::cos(theta_);
	const float sp = std::sin(theta_);
	const float cy = std::cos(phi_);
	const float sy = std::sin(phi_);
	Camera& main = cameras_.MainCamera();
	main.SetPos({ kCameraRadius_ * cp * sy, kCameraRadius_ * -sp, kCameraRadius_ * cp * cy });
	main.SetRot({ theta_, phi_, 0.0f });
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
}
