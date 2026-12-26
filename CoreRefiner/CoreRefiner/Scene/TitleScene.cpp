#include "TitleScene.h"

#include "Camera.h"
#include "Channels.h"
#include "GameStatsCodex.h"
#include "InputCodex.h"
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
	constexpr float kAttLin = 0.01f;
	constexpr float kAttQuad = 0.0015f;
	constexpr float kIdleSeconds = 15.0f;

	bool SummonPressed_() noexcept
	{
		auto& input = InputCodex::Get();
		if (input.MouseLeftTriggered() || input.MouseRightTriggered())
		{
			return true;
		}
		for (int code = 1; code < 256; ++code)
		{
			if (input.KeyTriggered(static_cast<unsigned char>(code)))
			{
				return true;
			}
		}
		return false;
	}

	bool BusyInput_() noexcept
	{
		auto& input = InputCodex::Get();
		if (input.MouseMovedOrButtons())
		{
			return true;
		}
		return input.KeyboardInput();
	}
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
	
	// 不放进容器构造。游戏和预览也用那个构造，不该多出这颗。
	Camera& titleCam = cameras_.AddCamera(std::make_shared<Camera>(wnd.Gfx(), "Title Camera"));
	cameras_.SetActiveCamera(titleCam);
	rig_.Bind(titleCam);
	rig_.GoHome();
	// 相机指示器和视锥线框链到开始页这张图。不链的话提交进不了队列。
	cameras_.LinkTechniques(titleRG_);

	uiTitle_->SetOnNewGame([this] { director_.RequestScene(SceneId::Game); });
	uiTitle_->SetOnSettings(std::move(onSettings));
	uiTitle_->Hide();
}

TitleScene::~TitleScene() = default;

int TitleScene::PrepareCount() const
{
	return TitleManager::kPrepareCount;
}

void TitleScene::PrepareStep(int index)
{
	if (pTitleManager_ != nullptr)
	{
		pTitleManager_->PrepareStep(index);
	}
}

void TitleScene::OnEnter()
{
	// 开始页和加载页共用这张图。进来时丢掉上一页的层级结果，这一帧不按旧图剔除。
	titleRG_.InvalidateDepthHi();
	if (pTitleManager_ != nullptr)
	{
		// 离开时丢掉了地址。壳、字和提示还在池里就认回来。
		pTitleManager_->Reclaim();
	}
	RefreshIfLanguageChanged_();
	// 只抬开始页。离开时 Reset 会回到 0.6。
	LightSourceCodex::Get().Directional().SetAmbientIntensity(0.6f);
	BorrowLight_();
	// 回来时回到家位置，并重新选中 Title Camera。调试里切过 Observer 也会回到这颗。
	cameras_.SetActiveCamera(rig_.GetCamera());
	rig_.GoHome();
	uiTitle_->Hide();
	phase_ = TitlePhase::View;
	pTitleManager_->SetPromptVisible(true);
	pTitleManager_->SetTitleAboveUi(false);
	idle_ = 0.0f;
	blockUi_ = false;
}

void TitleScene::OnLeave()
{
	// 先关掉球和炼成光，灯还回去，再清光源。顺序反了会把已经借给别人的灯还掉。
	if (pTitleManager_ != nullptr)
	{
		pTitleManager_->Dismiss();
	}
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

	const float mouseX = InputCodex::Get().MouseX();
	const float mouseY = InputCodex::Get().MouseY();
	switch (phase_)
	{
	case TitlePhase::View:
		if (SummonPressed_())
		{
			rig_.BeginReturn();
			phase_ = TitlePhase::Return;
		}
		else
		{
			// 只有没按下时才吃边缘。按下的这一帧交给下面的回归，镜头只更新一次。
			rig_.Update(dt, mouseX, mouseY, InputCodex::Get().MouseInWindow());
			break;
		}
		[[fallthrough]];
	case TitlePhase::Return:
		rig_.Update(dt, mouseX, mouseY, false);
		if (!(rig_.ConsumeArrived() && uiTitle_ != nullptr))
		{
			break;
		}
		// 已经在家就同一帧进入准备。
		phase_ = TitlePhase::Ready;
		uiTitle_->Show();
		idle_ = 0.0f;
		blockUi_ = InputCodex::Get().MouseLeftPressed() || InputCodex::Get().MouseRightPressed();
		[[fallthrough]];
	case TitlePhase::Ready:
		if (BusyInput_())
		{
			idle_ = 0.0f;
		}
		else
		{
			idle_ += dt;
		}
		if (idle_ >= kIdleSeconds)
		{
			phase_ = TitlePhase::View;
			if (uiTitle_ != nullptr)
			{
				uiTitle_->Hide();
			}
			idle_ = 0.0f;
			blockUi_ = false;
			break;
		}
		// 准备阶段只轻轻跟鼠标。收回后下一帧才恢复边缘转头。
		rig_.Follow(dt, static_cast<int>(mouseX), static_cast<int>(mouseY));
		// 松手的这一帧仍不交给按钮。落下照常播。
		{
			bool allowInput = !blockUi_;
			if (blockUi_ && !InputCodex::Get().MouseLeftPressed() && !InputCodex::Get().MouseRightPressed())
			{
				blockUi_ = false;
				allowInput = false;
			}
			if (uiTitle_ != nullptr)
			{
				uiTitle_->Update(dt, allowInput);
			}
		}
		break;
	}

	// 阶段定下来再决定提示和标题画在哪一档。按下的同一帧就不再提交提示。
	pTitleManager_->SetPromptVisible(phase_ == TitlePhase::View);
	pTitleManager_->SetTitleAboveUi(phase_ == TitlePhase::Ready);
	pTitleManager_->Update(dt);
}

void TitleScene::Submit()
{
	pTitleManager_->Submit();
	uiTitle_->Submit();
	Camera& viewCam = cameras_.GetActiveCamera();
	LightSourceCodex::Get().BindLightSources(wnd_.Gfx(), viewCam.GetMatrix());
	titleRG_.BindMainCamera(viewCam);
	// 只提交非当前相机。勾选 Camera Indicator 或 Frustum Indicator 后才会真正画。
	cameras_.Submit(Chan::main);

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
