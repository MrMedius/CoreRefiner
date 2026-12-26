#include "GameScene.h"

#include "Channels.h"
#include "DeferredDisableQueue.h"
#include "GameRenderGraph.h"
#include "GameStatsCodex.h"
#include "InputCodex.h"
#include "ObjectCodex.h"
#include "SoundCodex.h"

#include "AttackManager.h"
#include "EffectManager.h"
#include "EnemyManager.h"
#include "EnvironmentManager.h"
#include "ModuleWorkbench.h"
#include "Player.h"

#include "SceneDirector.h"
#include "UI_CombatHud.h"
#include "UI_Pause.h"
#include "UI_Prep.h"
#include "Framework/Window/Window.h"
#include "Light/LightSourceCodex.h"

GameScene::GameScene(Window& wnd, SceneDirector& director, Rgph::GameRenderGraph& gameRG, std::function<void()> onSettings)
	:
	wnd_(wnd),
	director_(director),
	gameRG_(gameRG),
	onSettings_(std::move(onSettings)),
	cameras_(wnd.Gfx()),
	pause_{ false },
	language_(GameStatsCodex::GetLanguage())
{
	LightSourceCodex::Get().Points().LinkMarkers(wnd_.Gfx(), gameRG_);
	cameras_.LinkTechniques(gameRG_);

	PreparePlayer_();
	pAttackManager_ = std::make_unique<AttackManager>(wnd.Gfx(), gameRG_);
	pEnvironmentManager_ = std::make_unique<EnvironmentManager>(wnd.Gfx(), gameRG_);
	pEnemyManager_ = std::make_unique<EnemyManager>(wnd.Gfx(), gameRG_);
	pEffectManager_ = std::make_unique<EffectManager>(wnd.Gfx(), gameRG_);

	moduleWorkbench_ = std::make_unique<ModuleWorkbench>(wnd.Gfx(), gameRG_);
	// 每颗弹出生后补仓库加成。SpawnAt 会先清掉数值修正。
	pAttackManager_->SetOnLaunched([this](AttackBase& atk)
	{
		if (moduleWorkbench_ != nullptr)
		{
			moduleWorkbench_->ApplyWarehouseBonuses(atk);
		}
	});
	uiPrep_ = std::make_unique<UI_Prep>(*moduleWorkbench_);
	uiPrep_->SetOnFight([this] {
		// 拦截须在 EndLayoutEdit / RequestStartWave 之前，整理态才能把 Core 拖回场上
		if (moduleWorkbench_ == nullptr || moduleWorkbench_->GetField().GetCore() == nullptr)
		{
			return;
		}
		waveDirector_.RequestStartWave();
	});

	uiPause_ = std::make_unique<UI_Pause>(wnd.Gfx(), gameRG_);
	uiPause_->SetOnContinue([this] { ClosePauseMenu_(); });
	uiPause_->SetOnSettings([this] {
		if (uiPause_ != nullptr)
		{
			uiPause_->Hide();
		}
		pause_ = true;
		if (onSettings_)
		{
			onSettings_();
		}
		});
	uiPause_->SetOnQuit([this] {
		ClosePauseMenu_();
		director_.RequestScene(SceneId::Title);
		});

	uiCombatHud_ = std::make_unique<UI_CombatHud>(wnd.Gfx(), gameRG_, &moduleWorkbench_->GetField());

	waveDirector_.onWaveStart = [this](const WaveSpec& spec)
	{
		EnterCombatPresentation_();
		pEnemyManager_->SetWave(spec);
	};
	waveDirector_.onWaveExpire = [this](int)
	{
		BeginVacuumSweep_();
	};
	waveDirector_.onWaveEnd = [this](int)
	{
		pEnvironmentManager_->CollectAllCoins();
		DeferredDisableQueue::Get().Flush();
		if (waveDirector_.GetPhase() == GamePhase::Prep)
		{
			EnterPrepPresentation_();
		}
	};
}

GameScene::~GameScene() = default;

void GameScene::PreparePlayer_()
{
	// 加载页可能已经删掉上一个。这里只换上新地址。位置在构造里写好。
	pPlayer_ = ObjectCodex::AcquirePersistent<Player>(character_Player, wnd_.Gfx(), gameRG_, &cameras_, DirectX::XMFLOAT3{ 0.0f, 5.0f, 0.0f });
}

int GameScene::PrepareCount() const
{
	// 玩家一步。后面是环境、攻击、特效和敌人。
	return 1 + EnvironmentManager::kPrepareCount + AttackManager::kPrepareCount + EffectManager::kPrepareCount + 1;
}

void GameScene::PrepareStep(int index)
{
	// 0 玩家。后面按环境、攻击、特效、敌人接上。
	if (index == 0)
	{
		PreparePlayer_();
		return;
	}
	int cursor = 1;
	if (index < cursor + EnvironmentManager::kPrepareCount)
	{
		if (pEnvironmentManager_ != nullptr)
		{
			pEnvironmentManager_->PrepareStep(index - cursor);
		}
		return;
	}
	cursor += EnvironmentManager::kPrepareCount;
	if (index < cursor + AttackManager::kPrepareCount)
	{
		if (pAttackManager_ != nullptr)
		{
			pAttackManager_->PrepareStep(index - cursor);
		}
		return;
	}
	cursor += AttackManager::kPrepareCount;
	if (index < cursor + EffectManager::kPrepareCount)
	{
		if (pEffectManager_ != nullptr)
		{
			pEffectManager_->PrepareStep(index - cursor);
		}
		return;
	}
	cursor += EffectManager::kPrepareCount;
	if (index == cursor && pEnemyManager_ != nullptr)
	{
		pEnemyManager_->Prepare();
	}
}

void GameScene::OnEnter()
{
	// 战斗和 Preview 共用这张图。进来时丢掉上一场景的层级结果，这一帧不按旧图剔除。
	gameRG_.InvalidateDepthHi();
	GameStatsCodex::Reset();
	if (uiCombatHud_ != nullptr)
	{
		uiCombatHud_->Invalidate();
	}
	pEnvironmentManager_->EnterGame();
	if (pPlayer_ == nullptr)
	{
		// 离开时丢掉了地址。玩家还在池里就认回来。
		pPlayer_ = ObjectCodex::FindFirstActiveObjectByTag<Player>(character_Player);
	}
	if (pPlayer_ != nullptr)
	{
		pPlayer_->Activate();
	}
	cameras_.Reset();
	// 这一帧就会提交。Reset 只把位置放到跟随目标上，这里按轨道摆好。
	if (pPlayer_ != nullptr)
	{
		cameras_.SnapFollow(pPlayer_->GetPosition());
	}
	else
	{
		cameras_.SnapFollow({ 0.0f, 5.0f, 0.0f });
	}
	waveDirector_.Reset();
	waveDirector_.RequestStartWave();
	RefreshIfLanguageChanged_();
}

void GameScene::OnLeave()
{
	waveDirector_.Reset();
	if (moduleWorkbench_ != nullptr)
	{
		if (moduleWorkbench_->IsLayoutEditActive())
		{
			moduleWorkbench_->EndLayoutEdit();
		}
		moduleWorkbench_->Reset();
	}
	pAttackManager_->Reset();
	pEnemyManager_->Reset();
	pEnvironmentManager_->Reset();
	pEffectManager_->Reset();
	// 玩家还在池里。这里只丢掉地址，不调用。
	pPlayer_ = nullptr;
	DeferredDisableQueue::Get().Flush();
	ClosePauseMenu_();
	wnd_.EnableCursor();
	LightSourceCodex::Get().Reset();
}

void GameScene::Update(float dt)
{
	RefreshIfLanguageChanged_();

	if (pause_ && uiPause_ != nullptr && !uiPause_->IsOpen())
	{
		uiPause_->Show();
		wnd_.EnableCursor();
	}

	const bool wasOpen = (uiPause_ != nullptr && uiPause_->IsOpen());

	if (InputCodex::Get().KeyTriggered(VK_ESCAPE))
	{
		if (moduleWorkbench_ != nullptr && moduleWorkbench_->IsOverlayOpen())
		{
			moduleWorkbench_->CloseOverlay();
			InputCodex::Get().FlushKeyboard();
		}
		else
		{
			TryTogglePauseMenu_();
		}
	}

	if (uiPause_ != nullptr)
	{
		uiPause_->Update(dt);
	}

	pause_ = (uiPause_ != nullptr && uiPause_->IsOpen());
	if (pause_ || wasOpen)
	{
		return;
	}

#ifdef _DEBUG
	if (InputCodex::Get().KeyTriggered(KK_P))
	{
		const bool prepNoCore = waveDirector_.GetPhase() == GamePhase::Prep
			&& (moduleWorkbench_ == nullptr || moduleWorkbench_->GetField().GetCore() == nullptr);
		if (!prepNoCore)
		{
			waveDirector_.DebugSkipPhase();
		}
	}
#endif

	waveDirector_.Update(dt);
	switch (waveDirector_.GetPhase())
	{
	case GamePhase::Combat:
		UpdateCombat_(dt);
		break;
	case GamePhase::Vacuum:
		UpdateVacuum_(dt);
		break;
	case GamePhase::Prep:
		UpdatePrep_(dt);
		break;
	case GamePhase::Defeat:
	case GamePhase::Victory:
	default:
		break;
	}
	TryNotifyPlayerDead_();
	TryEnterResultIfTerminal_();
}

void GameScene::Submit()
{
	Camera& viewCam = cameras_.GetActiveCamera();
	LightSourceCodex::Get().BindLightSources(wnd_.Gfx(), viewCam.GetMatrix());
	gameRG_.BindMainCamera(viewCam);

	if (IsCombatWorld_())
	{
		cameras_.Submit(Chan::main);
		pAttackManager_->Submit();
		pEnemyManager_->Submit();
		pEnvironmentManager_->Submit();
		pPlayer_->Submit();
		pEffectManager_->Submit();
	}

	if (waveDirector_.GetPhase() == GamePhase::Prep)
	{
		if (uiPrep_ != nullptr)
		{
			uiPrep_->Submit();
		}
	}
	else if (uiCombatHud_ != nullptr)
	{
		uiCombatHud_->SubmitField();
		if (IsCombatWorld_())
		{
			uiCombatHud_->SubmitHud();
		}
	}

	if (uiPause_ != nullptr)
	{
		uiPause_->Submit();
	}

	// 开始页会把同一批球链到 titleRG。回到战斗时链回这张图。
	LightSourceCodex::Get().Points().LinkMarkers(wnd_.Gfx(), gameRG_);
	LightSourceCodex::Get().Points().SubmitMarkers(wnd_.Gfx());

	gameRG_.Execute(wnd_.Gfx());

#ifdef _DEBUG
	if (!pause_ && IsCombatWorld_())
	{
		cameras_.SpawnWindow(wnd_.Gfx());
		LightSourceCodex::Get().SpawnControlWindow();
		SoundCodex::Get().SpawnWindow();
		gameRG_.RenderWindows(wnd_.Gfx());
		GameStatsCodex::SpawnWindow();
	}
#endif
}

void GameScene::EnterCombatPresentation_()
{
	if (moduleWorkbench_ != nullptr && moduleWorkbench_->IsLayoutEditActive())
	{
		moduleWorkbench_->EndLayoutEdit();
	}
	if (pPlayer_ != nullptr)
	{
		pPlayer_->ApplyWaveStart();
	}
}

void GameScene::EnterPrepPresentation_()
{
	wnd_.EnableCursor();
	if (uiPrep_ == nullptr)
	{
		return;
	}
	uiPrep_->SetHostWindow(&wnd_);
	if (!uiPrep_->IsLayoutEditActive())
	{
		uiPrep_->BeginLayoutEdit();
	}
}

void GameScene::BeginVacuumSweep_()
{
	vacuumElapsed_ = 0.0f;
	pEnemyManager_->HaltSpawning();
	pEnemyManager_->ClearAll();
	pAttackManager_->Reset();
	pEffectManager_->Reset();
	pEnvironmentManager_->BeginVacuum();
}

void GameScene::TryFinishVacuum_(float dt)
{
	vacuumElapsed_ += dt;
	if (pEnvironmentManager_->HasActiveCoins() && vacuumElapsed_ < kVacuumTimeout_)
	{
		return;
	}
	waveDirector_.FinishWave();
}

void GameScene::TryNotifyPlayerDead_()
{
	if (pPlayer_ == nullptr || !pPlayer_->GetIsGameOver())
	{
		return;
	}
	waveDirector_.NotifyPlayerDead();
}

void GameScene::TryEnterResultIfTerminal_()
{
	if (!waveDirector_.IsTerminalPhase())
	{
		return;
	}
	if (waveDirector_.GetPhase() == GamePhase::Victory)
	{
		GameStatsCodex::SetGameClear();
	}
	director_.RequestScene(SceneId::Result);
}

bool GameScene::IsCombatWorld_() const noexcept
{
	const GamePhase phase = waveDirector_.GetPhase();
	return phase == GamePhase::Combat || phase == GamePhase::Vacuum;
}

void GameScene::ClosePauseMenu_() noexcept
{
	if (uiPause_ != nullptr)
	{
		uiPause_->Hide();
	}
	pause_ = false;
}

void GameScene::TryTogglePauseMenu_() noexcept
{
	if (uiPause_ == nullptr || waveDirector_.IsTerminalPhase())
	{
		return;
	}
	if (uiPause_->IsOpen())
	{
		uiPause_->Hide();
	}
	else
	{
		uiPause_->Show();
		wnd_.EnableCursor();
	}
	pause_ = uiPause_->IsOpen();
	InputCodex::Get().FlushKeyboard();
}

void GameScene::RefreshIfLanguageChanged_()
{
	const Language lang = GameStatsCodex::GetLanguage();
	if (lang == language_)
	{
		return;
	}
	language_ = lang;
	if (moduleWorkbench_ != nullptr)
	{
		moduleWorkbench_->RefreshFightLabel();
		moduleWorkbench_->RefreshOverlayLabels();
		moduleWorkbench_->GetShop().RefreshCopy();
	}
	if (uiCombatHud_ != nullptr)
	{
		uiCombatHud_->Invalidate();
	}
	if (uiPause_ != nullptr)
	{
		uiPause_->RefreshLabels();
	}
}

void GameScene::SyncCombatHud_()
{
	if (uiCombatHud_ == nullptr)
	{
		return;
	}
	uiCombatHud_->SetWave(waveDirector_.GetWaveIndex());
	uiCombatHud_->SetRemain(waveDirector_.GetRemainSec());
	if (pPlayer_ != nullptr)
	{
		uiCombatHud_->SetHpRatio(pPlayer_->GetHpDrawParameter());
	}
}

void GameScene::UpdateCombat_(float dt)
{
	auto playerPos = pPlayer_->GetPosition();
	cameras_.Update(dt, playerPos, &wnd_);
	if (!cameras_.GetScreenFroze())
	{
		pPlayer_->Update(dt);
		pAttackManager_->Update(dt);
		pEnvironmentManager_->Update(dt);
		pEnemyManager_->Update(dt);
		pEffectManager_->Update(dt);
	}
	gameRG_.Update(dt);
	SoundCodex::Get().SetListenerPosition(playerPos);

	if (moduleWorkbench_ != nullptr)
	{
		moduleWorkbench_->Update(dt, pAttackManager_.get());
	}
	SyncCombatHud_();
}

void GameScene::UpdateVacuum_(float dt)
{
	auto playerPos = pPlayer_->GetPosition();
	cameras_.Update(dt, playerPos, &wnd_);
	if (!cameras_.GetScreenFroze())
	{
		pPlayer_->Update(dt);
		pEnvironmentManager_->Update(dt);
	}
	gameRG_.Update(dt);
	SoundCodex::Get().SetListenerPosition(playerPos);
	SyncCombatHud_();
	TryFinishVacuum_(dt);
}

void GameScene::UpdatePrep_(float dt)
{
	uiPrep_->SetHostWindow(&wnd_);
	uiPrep_->SetNextWave(waveDirector_.GetNextWaveIndex());
	uiPrep_->Update(dt);
}