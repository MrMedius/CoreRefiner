#include "PreviewScene.h"

#include "Ball.h"
#include "Enemy_T_Shape.h"
#include "Player_Shape.h"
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

#include <cmath>

namespace
{
	// 测试外形的整边长。和 Enemy_T 交给 SetCollisionSize 的是同一个数。
	constexpr XMFLOAT3 kVictimSize_{ 2.0f, 2.0f, 2.0f };
	// 测试外形的 yaw。副本应停在这个朝向。
	constexpr float kVictimYaw_{ 0.7f };
	// 测试灯绕原点的水平半径。场地顶面在 y = 2，灯放在 y = 6。
	constexpr float kTestOrbitRadius_{ 20.0f };
	constexpr float kTestHeight_{ 10.0f };
	// 灯光最远距离。三盏灯的范围在场地中心重叠。
	constexpr float kTestLightRadius_{ 100.0f };
	constexpr float kTestIntensity_{ 3.0f };
	// 绕圈角速度，弧度每秒。
	constexpr float kTestAngularSpeed_{ 0.6f };
	// 和登记处新灯的默认衰减相同：常数、一次、二次。
	constexpr float kTestAttConst_{ 1.0f };
	constexpr float kTestAttLin_{ 0.014f };
	constexpr float kTestAttQuad_{ 0.0007f };
	// 场地中心在原点，高度 4，顶面在 y = 2。
	constexpr float kFieldTopY_{ 2.0f };
	// 和战斗里的玩家、敌人尺寸相同。
	constexpr XMFLOAT3 kPreviewPlayerSize_{ 3.0f, 3.0f, 3.0f };
	constexpr XMFLOAT3 kPreviewEnemySize_{ 2.0f, 2.0f, 2.0f };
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
	// 点光小球挂到这张渲染图。战斗用的是同一张。
	LightSourceCodex::Get().Points().LinkMarkers(wnd_.Gfx(), gameRG_);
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

	// 身体网格尖在本地 y = -1.5。放到顶面上，头和身体用同一个位置。
	const XMFLOAT3 playerPos{ 0.0f, kFieldTopY_ + kPreviewPlayerSize_.y * 0.5f, 0.0f };
	previewHead_ = std::make_unique<Player_Head>(wnd.Gfx(), kPreviewPlayerSize_);
	previewBody_ = std::make_unique<Player_Body>(wnd.Gfx(), kPreviewPlayerSize_);
	previewHead_->LinkTechniques(gameRG_);
	previewBody_->LinkTechniques(gameRG_);
	previewHead_->SetPosition(playerPos);
	previewBody_->SetPosition(playerPos);

	// 方块中心比顶面高出半边。三只分开站，方便看不同颜色的灯。
	const XMFLOAT3 enemyPositions[3] = {
		{ 8.0f, kFieldTopY_ + kPreviewEnemySize_.y * 0.5f, 4.0f },
		{ -8.0f, kFieldTopY_ + kPreviewEnemySize_.y * 0.5f, 4.0f },
		{ 0.0f, kFieldTopY_ + kPreviewEnemySize_.y * 0.5f, -8.0f },
	};
	for (int i = 0; i < 3; ++i)
	{
		previewEnemies_[static_cast<std::size_t>(i)] = std::make_unique<Enemy_T_Shape>(wnd.Gfx(), kPreviewEnemySize_);
		previewEnemies_[static_cast<std::size_t>(i)]->LinkTechniques(gameRG_);
		previewEnemies_[static_cast<std::size_t>(i)]->SetPosition(enemyPositions[i]);
	}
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
	// 点光源还掉，平行光留着。编号清空，下次进入再借。
	LightSourceCodex::Get().Reset();
	testLights_ = {};
	freeLight_.reset();
	testLightAngle_ = 0.0f;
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
	UpdateTestLights_(dt);
	if (field_ != nullptr)
	{
		field_->Update(dt);
	}
}

void PreviewScene::UpdateTestLights_(float dt) noexcept
{
	testLightAngle_ += dt * kTestAngularSpeed_;
	auto& lights = LightSourceCodex::Get().Points();
	// 红、绿、蓝。重叠处会加成另一种颜色。
	const DirectX::XMFLOAT3 colors[3] = {
		{ 1.0f, 1.0f, 0.0f },
		{ 0.0f, 1.0f, 0.0f },
		{ 1.0f, 1.0f, 0.0f },
	};
	for (int i = 0; i < 3; ++i)
	{
		if (!testLights_[static_cast<std::size_t>(i)].has_value())
		{
			testLights_[static_cast<std::size_t>(i)] = lights.Acquire();
		}
		if (!testLights_[static_cast<std::size_t>(i)].has_value())
		{
			continue;
		}
		// 彼此相隔三分之一圈。高度在场地顶面之上。
		const float angle = testLightAngle_ + static_cast<float>(i) * (2.0f * 3.14159265f / 3.0f);
		const DirectX::XMFLOAT3 position{
			std::cos(angle) * kTestOrbitRadius_,
			kTestHeight_,
			std::sin(angle) * kTestOrbitRadius_,
		};
		lights.Set(
			*testLights_[static_cast<std::size_t>(i)],
			position,
			colors[i],
			kTestIntensity_,
			kTestLightRadius_,
			kTestAttConst_,
			kTestAttLin_,
			kTestAttQuad_,
			false);
	}
	// 只借一次，沿用点光源的默认位置和强度。之后只由光源窗口改。
	if (!freeLight_.has_value())
	{
		freeLight_ = lights.Acquire();
	}
}

void PreviewScene::Submit()
{
	Camera& viewCam = cameras_.GetActiveCamera();
	LightSourceCodex::Get().BindLightSources(wnd_.Gfx(), viewCam.GetMatrix());
	gameRG_.BindMainCamera(viewCam);
	gameRG_.BindShadowCamera(viewCam);
	gameRG_.BindDirectionalLight(viewCam, LightSourceCodex::Get().Directional().GetDirection());

	cameras_.Submit(Chan::main);
	if (field_ != nullptr)
	{
		field_->Submit();
	}
	// 不调用 Update，头和身体不会自己转。主画面和平行光阴影都提交。
	if (previewHead_ != nullptr)
	{
		previewHead_->Submit(Chan::main | Chan::shadow);
	}
	if (previewBody_ != nullptr)
	{
		previewBody_->Submit(Chan::main | Chan::shadow);
	}
	for (const auto& enemy : previewEnemies_)
	{
		if (enemy != nullptr)
		{
			enemy->Submit(Chan::main | Chan::shadow);
		}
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
	LightSourceCodex::Get().Points().SubmitMarkers(wnd_.Gfx());
	gameRG_.Execute(wnd_.Gfx());

#ifdef _DEBUG
	// 和战斗相同的摄像机窗口。用来把画面和受控镜头都换成 Observer。
	cameras_.SpawnWindow(wnd_.Gfx());
	// 光源窗口。预览的三盏测试灯在这里调。
	LightSourceCodex::Get().SpawnControlWindow();
	// 阴影窗口。里面有导出平行光阴影图的按钮。
	gameRG_.RenderWindows(wnd_.Gfx());
#endif
}
