#include "PreviewScene.h"

#include "Ball.h"
#include "Enemy_T_Shape.h"
#include "ExecuteSphere.h"
#include "RingYang.h"
#include "RingYin.h"
#include "RingLesserYang.h"
#include "Ember.h"
#include "Fireball.h"
#include "Solar.h"
#include "Pillar.h"

#include "Channels.h"
#include "GameRenderGraph.h"
#include "InputCodex.h"
#include "SceneDirector.h"
#include "Framework/Window/Window.h"
#include "Light/LightSourceCodex.h"

namespace
{
	// 测试外形的整边长。和 Enemy_T 交给 SetCollisionSize 的是同一个数。
	constexpr XMFLOAT3 kVictimSize_{ 2.0f, 2.0f, 2.0f };
	// 测试外形的 yaw。副本应停在这个朝向。
	constexpr float kVictimYaw_{ 0.7f };
}

PreviewScene::PreviewScene(Window& wnd, SceneDirector& director, Rgph::GameRenderGraph& gameRG)
	:
	wnd_(wnd),
	director_(director),
	gameRG_(gameRG),
	cameras_(wnd.Gfx()),
	ball_(std::make_unique<Ball>(wnd.Gfx(), gameRG, DirectX::XMFLOAT3{ 0.0f, 10.0f, 0.0f }, DirectX::XMFLOAT3{ 0.0f, 0.0f, 0.0f })),
	yin_(std::make_unique<RingYin>(wnd.Gfx(), gameRG)),
	yang_(std::make_unique<RingYang>(wnd.Gfx(), gameRG)),
	sphere_(std::make_unique<ExecuteSphere>(wnd.Gfx(), gameRG)),
	victimSource_(std::make_unique<Enemy_T_Shape>(wnd.Gfx(), kVictimSize_)),
	lesserYang_(std::make_unique<RingLesserYang>(wnd.Gfx(), gameRG)),
	ember_(std::make_unique<Ember>(wnd.Gfx(), gameRG)),
	fireball_(std::make_unique<Fireball>(wnd.Gfx(), gameRG)),
	solar_(std::make_unique<Solar>(wnd.Gfx(), gameRG)),
	pillar_(std::make_unique<Pillar>(wnd.Gfx(), gameRG)),
	field_(std::make_unique<Field>(wnd.Gfx(), gameRG, XMFLOAT3{ 0.0f, 0.0f, 0.0f }, XMFLOAT3{ 100.0f, 4.0f, 100.0f }, false))
{
	// 预览和战斗共用登记处的平行光。离开场景也不删这盏灯。
	LightSourceCodex::Get().BindDirectional(wnd_.Gfx());
	// 朝向只写一次。播放时黑球从这只外形记下，之后不再改。
	victimSource_->SetRotationRad(0.0f, kVictimYaw_, 0.0f);
	cameras_.LinkTechniques(gameRG_);
	// 灰、白、黑。只写一次，球本身不再出生。
	ball_->AppendColorId(0u);
	ball_->AppendColorId(1u);
	ball_->AppendColorId(2u);
	ball_->AppendColorId(0u);
	ball_->AppendColorId(1u);
	ball_->AppendColorId(2u);
}

PreviewScene::~PreviewScene() = default;

void PreviewScene::OnEnter()
{
	const XMFLOAT3 yinPos{ 6.0f, 10.0f, 0.0f };
	const XMFLOAT3 yangPos{ -6.0f, 10.0f, 0.0f };
	const XMFLOAT3 spherePos{ 0.0f, 10.0f, 6.0f };
	const XMFLOAT3 lesserYangPos{ 12.0f, 10.0f, 0.0f };
	const XMFLOAT3 emberPos{ -12.0f, 10.0f, 0.0f };
	const XMFLOAT3 fireballPos{ -18.0f, 10.0f, 0.0f };
	const XMFLOAT3 solarPos{ 0.0f, 10.0f, -8.0f };
	// 落点在太阳右侧。柱底落到这个高度。
	const XMFLOAT3 pillarPos{ 6.0f, 0.0f, -8.0f };
	if (yin_ != nullptr)
	{
		if (!yin_->IsActive())
		{
			yin_->Activate();
		}
		yin_->SpawnAt(yinPos, false);
	}
	if (yang_ != nullptr)
	{
		if (!yang_->IsActive())
		{
			yang_->Activate();
		}
		// hitDir 预览不需要击退，传零。RingYang 只把它存下来。
		const XMFLOAT3 hitDir{ 0.0f, 0.0f, 0.0f };
		yang_->SpawnAt(yangPos, hitDir);
	}
	if (sphere_ != nullptr)
	{
		if (!sphere_->IsActive())
		{
			sphere_->Activate();
		}
		// 来源先放到播放点。黑球记下它的网格、颜色和朝向。
		victimSource_->SetPosition(spherePos);
		sphere_->Play(spherePos, ExecuteSphereRadius(kVictimSize_), victimSource_.get());
	}
	if (lesserYang_ != nullptr)
	{
		if (!lesserYang_->IsActive())
		{
			lesserYang_->Activate();
		}
		// 少阳环的圆心在黑球前方。hitDir 预览不需要击退，传零。RingLesserYang 只把它存下来。
		const XMFLOAT3 hitDir{ 0.0f, 0.0f, 0.0f };
		lesserYang_->SpawnAt(lesserYangPos, hitDir);
	}
	if (ember_ != nullptr)
	{
		if (!ember_->IsActive())
		{
			ember_->Activate();
		}
		ember_->ShowAt(emberPos);
	}
	if (fireball_ != nullptr)
	{
		if (!fireball_->IsActive())
		{
			fireball_->Activate();
		}
		fireball_->SpawnAt(fireballPos, { 0.0f, 0.0f, 0.0f });
	}
	if (solar_ != nullptr)
	{
		if (!solar_->IsActive())
		{
			solar_->Activate();
		}
		if (solar_->HasRecorded())
		{
			solar_->Deactivate();
			solar_->Activate();
		}
		if (!solar_->IsPlaying())
		{
			solar_->Play(solarPos, 0.0f);
		}
	}
	if (pillar_ != nullptr)
	{
		if (!pillar_->IsActive())
		{
			pillar_->Activate();
		}
		if (!pillar_->IsPlaying())
		{
			pillar_->Play(pillarPos);
		}
	}
}

void PreviewScene::OnLeave()
{
	// F2 会锁鼠标并打开原始鼠标。离开时放开，标题才能正常点。
	InputCodex::Get().DisableRawMouse();
	wnd_.EnableCursor();
	LightSourceCodex::Get().ClearPoints();
}

void PreviewScene::Update(float dt)
{
	// Esc 回到标题。先判断再更新摄像机，摄像机也会读按键队列。
	if (InputCodex::Get().KeyTriggered(VK_ESCAPE))
	{
		director_.RequestScene(SceneId::Title);
	}

	// yinPos / yangPos / spherePos 和进入预览时的位置相同。
	const XMFLOAT3 yinPos{ 6.0f, 10.0f, 0.0f };
	const XMFLOAT3 yangPos{ -6.0f, 10.0f, 0.0f };
	const XMFLOAT3 spherePos{ 0.0f, 10.0f, 6.0f };
	const XMFLOAT3 lesserYangPos{ 12.0f, 10.0f, 0.0f };
	const XMFLOAT3 emberPos{ -12.0f, 10.0f, 0.0f };
	const XMFLOAT3 fireballPos{ -18.0f, 10.0f, 0.0f };
	const XMFLOAT3 solarPos{ 0.0f, 10.0f, -8.0f };
	// 落点在太阳右侧。柱底落到这个高度。
	const XMFLOAT3 pillarPos{ 6.0f, 0.0f, -8.0f };
	if (yin_ != nullptr)
	{
		if (!yin_->IsActive())
		{
			yin_->Activate();
			yin_->SpawnAt(yinPos, false);
		}
		yin_->Update(dt);
	}
	if (yang_ != nullptr)
	{
		if (!yang_->IsActive())
		{
			yang_->Activate();
			// hitDir 预览不需要击退，传零。RingYang 只把它存下来。
			const XMFLOAT3 hitDir{ 0.0f, 0.0f, 0.0f };
			yang_->SpawnAt(yangPos, hitDir);
		}
		yang_->Update(dt);
	}
	if (sphere_ != nullptr)
	{
		if (!sphere_->IsActive())
		{
			sphere_->Activate();
			victimSource_->SetPosition(spherePos);
			sphere_->Play(spherePos, ExecuteSphereRadius(kVictimSize_), victimSource_.get());
		}
		sphere_->Update(dt);
	}
	if (lesserYang_ != nullptr)
	{
		if (!lesserYang_->IsActive())
		{
			lesserYang_->Activate();
			// 少阳环的圆心在黑球前方。hitDir 预览不需要击退，传零。RingLesserYang 只把它存下来。
			const XMFLOAT3 hitDir{ 0.0f, 0.0f, 0.0f };
			lesserYang_->SpawnAt(lesserYangPos, hitDir);
		}
		lesserYang_->Update(dt);
	}
	if (ember_ != nullptr)
	{
		if (!ember_->IsActive())
		{
			ember_->Activate();
		}
		ember_->ShowAt(emberPos);
		ember_->Update(dt);
	}
	if (fireball_ != nullptr)
	{
		if (!fireball_->IsActive())
		{
			fireball_->Activate();
		}
		// 起点和终点相同。火球就地拱起一次，不要每帧重新起飞。
		if (!fireball_->IsPlaying())
		{
			fireball_->Play(fireballPos, fireballPos, 3, 1.0f);
		}
		fireball_->Update(dt);
	}
	if (solar_ != nullptr)
	{
		if (!solar_->IsActive())
		{
			solar_->Activate();
		}
		if (solar_->HasRecorded())
		{
			solar_->Deactivate();
			solar_->Activate();
		}
		if (!solar_->IsPlaying())
		{
			solar_->Play(solarPos, 0.0f);
		}
		solar_->Update(dt);
	}
	if (pillar_ != nullptr)
	{
		if (!pillar_->IsActive())
		{
			pillar_->Activate();
		}
		if (!pillar_->IsPlaying())
		{
			pillar_->Play(pillarPos);
		}
		pillar_->Update(dt);
	}

	// 跟战斗一样：主摄像机看原点，F2 操作的是窗口里选中的受控摄像机。
	cameras_.Update(dt, { 0.0f, 0.0f, 0.0f }, &wnd_);
	if (field_ != nullptr)
	{
		field_->Update(dt);
	}
}

void PreviewScene::Submit()
{
	LightSourceCodex::Get().BindDirectional(wnd_.Gfx());
	Camera& viewCam = cameras_.GetActiveCamera();
	LightSourceCodex::Get().BindPoints(wnd_.Gfx(), viewCam.GetMatrix());
	gameRG_.BindMainCamera(viewCam);
	gameRG_.BindShadowCamera(viewCam);
	gameRG_.BindDirectionalLight(viewCam, LightSourceCodex::Get().GetDirection());

	cameras_.Submit(Chan::main);
	if (field_ != nullptr)
	{
		field_->Submit();
	}
	if (ball_ != nullptr)
	{
		ball_->Submit();
	}
	if (yin_ != nullptr && yin_->IsActive())
	{
		yin_->Submit();
	}
	if (yang_ != nullptr && yang_->IsActive())
	{
		yang_->Submit();
	}
	if (sphere_ != nullptr && sphere_->IsActive())
	{
		sphere_->Submit();
	}
	if (lesserYang_ != nullptr && lesserYang_->IsActive())
	{
		lesserYang_->Submit();
	}
	if (ember_ != nullptr && ember_->IsActive())
	{
		ember_->Submit();
	}
	if (fireball_ != nullptr && fireball_->IsActive())
	{
		fireball_->Submit();
	}
	if (solar_ != nullptr && solar_->IsActive())
	{
		solar_->Submit();
	}
	if (pillar_ != nullptr && pillar_->IsActive())
	{
		pillar_->Submit();
	}
	gameRG_.Execute(wnd_.Gfx());

#ifdef _DEBUG
	// 和战斗相同的摄像机窗口。用来把画面和受控镜头都换成 Observer。
	cameras_.SpawnWindow(wnd_.Gfx());
	// 阴影窗口。里面有导出平行光阴影图的按钮。
	gameRG_.RenderWindows(wnd_.Gfx());
#endif
}
