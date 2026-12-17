#include "TitleManager.h"

#include "ObjectBase.h"
#include "ObjectCodex.h"
#include "HierarchySpawn.h"
#include "RenderGraph.h"
#include "Title/TitleNodeBall.h"
#include "Title/TitlePrompt.h"
#include "Title/TitleRefineFlash.h"
#include "Title/TitleShell.h"
#include "Title/TitleText.h"
#include "Framework/Helpers/Mathematics/Math.h"

#include <random>
#include <string>

namespace
{
	// 每秒 10 度。
	constexpr float kYawSpeed = 10.0f * PI / 180.0f;
	// 一瓣 60 度。起始经度比中心早半瓣。
	constexpr float kHalfSpan = PI / 6.0f;
	// 三片实壁中心：0°、120°、240°。
	constexpr float kCenters[3] = { 0.0f, 2.0f * PI / 3.0f, 4.0f * PI / 3.0f };
	// 三片星海中心：60°、180°、300°。
	constexpr float kSkyCenters[3] = { PI / 3.0f, PI, 5.0f * PI / 3.0f };
	// 白瓣内 80、外 100。星海内圈贴着白瓣外圈，厚度 1。
	constexpr float kSolidInner = 80.0f;
	constexpr float kSolidOuter = 100.0f;
	constexpr float kSkyThickness = 1.0f;
	constexpr float kSkyInner = kSolidOuter;
	constexpr float kSkyOuter = kSolidOuter + kSkyThickness;
	const char* kLitShader = "TitleShell_PS.cso";
	// 标题初始位置。改这里。半径要小于实壁内半径 80，影子才落在内壁上。
	constexpr float kTitleX = 0.0f;
	constexpr float kTitleY = 20.0f;
	constexpr float kTitleZ = 40.0f;
	// 提示在标题下方。旋转全 0，平面 -Z 指向原点。家位置正对这行字。
	constexpr float kPromptX = 0.0f;
	constexpr float kPromptY = -20.0f;
	constexpr float kPromptZ = 40.0f;
	// 60° 星海，180° 银河，300° 坍缩
	const char* kSkyShaders[3] = {
		"SkyStarSea_PS.cso",
		"SkyGalaxy_PS.cso",
		"SkyCluster_PS.cso",
	};
	constexpr std::size_t kMaxBalls = 100u;
	constexpr float kSpawnMin = 0.0f;
	constexpr float kSpawnMax = 0.1f;

	constexpr int kBallWarmup = static_cast<int>(kMaxBalls) + 5;
	constexpr int kFlashWarmup = 20;
}

TitleManager::TitleManager(Graphics& gfx, Rgph::RenderGraph& rg)
	:
	gfx_(gfx),
	rg_(rg)
{
	for (int i = 0; i < kPrepareCount; ++i)
	{
		PrepareStep(i);
	}
}

void TitleManager::PrepareStep(int index)
{
	switch (index)
	{
	case 0:
		RebuildBackground();
		break;
	case 1:
		WarmupBalls();
		break;
	case 2:
		WarmupFlashes();
		break;
	default:
		break;
	}
}

void TitleManager::RebuildBackground()
{
	// 旧地址可能已经随池清掉。只丢名单，不调用。
	objects.clear();
	arcs.clear();
	title_ = nullptr;
	prompt_ = nullptr;
	// 这些是标题自己的。先删掉再造，避免和上一场留下的叠在一起。
	ObjectCodex::ClearTag(title_Shell);
	ObjectCodex::ClearTag(title_Text);
	ObjectCodex::ClearTag(title_Prompt);
	for (int i = 0; i < 3; ++i)
	{
		// 实壁和星海都是厚瓣，只换像素着色器。两份地址：一份进总表，一份进弧面表。
		ObjectBase* solid = ObjectCodex::AcquirePersistent<TitleShell>(title_Shell, gfx_, rg_, kCenters[i] - kHalfSpan, kSolidInner, kSolidOuter, std::string(kLitShader));
		objects.push_back(solid);
		arcs.push_back(solid);
		ObjectBase* sky = ObjectCodex::AcquirePersistent<TitleShell>(title_Shell, gfx_, rg_, kSkyCenters[i] - kHalfSpan, kSkyInner, kSkyOuter, std::string(kSkyShaders[i]));
		objects.push_back(sky);
		arcs.push_back(sky);
	}
	// 不挂在实壁上。挂上会跟着那一瓣转。位置盖掉 TitleText 构造里的默认值。
	title_ = ObjectCodex::AcquirePersistent<TitleText>(title_Text, gfx_, rg_);
	title_->GetTransform().SetPosition(kTitleX, kTitleY, kTitleZ);
	title_->Update(0.0f);
	objects.push_back(title_);

	prompt_ = ObjectCodex::AcquirePersistent<TitlePrompt>(title_Prompt, gfx_, rg_);
	prompt_->SetHome(kPromptX, kPromptY, kPromptZ);
	prompt_->Update(0.0f);
	objects.push_back(prompt_);
}

void TitleManager::WarmupBalls()
{
	// 先造好再关掉。不进 objects，取出时才补进表。
	HierarchySpawn::WarmupPool<TitleNodeBall>(title_NodeBall, kBallWarmup, gfx_, rg_);
}

void TitleManager::WarmupFlashes()
{
	HierarchySpawn::WarmupPool<TitleRefineFlash>(title_RefineFlash, kFlashWarmup, gfx_, rg_);
}

void TitleManager::RefreshText()
{
	if (title_ != nullptr)
	{
		title_->RefreshText();
	}
	if (prompt_ != nullptr)
	{
		prompt_->RefreshText();
	}
}

void TitleManager::SetPromptVisible(bool visible) noexcept
{
	showPrompt_ = visible;
}

void TitleManager::SetTitleAboveUi(bool above) noexcept
{
	if (title_ != nullptr)
	{
		title_->SetAboveUi(above);
	}
}

void TitleManager::Update(float dt)
{
	yaw_ -= kYawSpeed * dt;
	for (ObjectBase* arc : arcs)
	{
		if (arc == nullptr || !arc->IsActive() || arc->GetParent() != nullptr)
		{
			continue;
		}
		// x 是 pitch，y 是 yaw。只绕 Y。挂到父物体上的不再写。
		arc->GetTransform().SetRotationRaw({ 0.0f, yaw_, 0.0f });
	}
	spawnWait_ -= dt;
	if (spawnWait_ <= 0.0f && CountBalls_() < kMaxBalls)
	{
		// 关掉的球会从池里复用。地址已经在 objects 里时不要再推进去。
		TitleNodeBall* ball = ObjectCodex::SpawnPooled<TitleNodeBall>(title_NodeBall, gfx_, rg_);
		if (!Listed_(ball))
		{
			objects.push_back(ball);
		}
		ball->Launch(yaw_);
		std::uniform_real_distribution<float> wait(kSpawnMin, kSpawnMax);
		static std::mt19937 rng{ std::random_device{}() };
		spawnWait_ = wait(rng);
	}
	for (ObjectBase* object : objects)
	{
		if (object != nullptr && object->IsActive())
		{
			object->Update(dt);
		}
	}
	// 炼成结果和炼成光是球放进池里的。这里补进同一张表，不另做一套管理。
	AdoptNew_(dt);
}

void TitleManager::Submit()
{
	for (ObjectBase* object : objects)
	{
		if (object == nullptr || !object->IsActive())
		{
			continue;
		}
		// 提示跟着阶段走。关掉时字和点阴影一起不交。
		if (object == prompt_ && !showPrompt_)
		{
			continue;
		}
		object->Submit();
	}
}

void TitleManager::Dismiss()
{
	for (TitleRefineFlash* flash : ObjectCodex::FindObjectsByTag<TitleRefineFlash>(title_RefineFlash))
	{
		if (flash != nullptr)
		{
			flash->Deactivate();
		}
	}
	for (TitleNodeBall* ball : ObjectCodex::FindObjectsByTag<TitleNodeBall>(title_NodeBall))
	{
		if (ball != nullptr)
		{
			ball->Deactivate();
		}
	}
	// 壳、字和提示还在池里。这里只丢掉地址，不调用。
	objects.clear();
	arcs.clear();
	title_ = nullptr;
	prompt_ = nullptr;
}

void TitleManager::Reclaim()
{
	if (!objects.empty() || title_ != nullptr || prompt_ != nullptr)
	{
		return;
	}
	for (TitleShell* shell : ObjectCodex::FindActiveObjectsByTag<TitleShell>(title_Shell))
	{
		if (shell == nullptr)
		{
			continue;
		}
		objects.push_back(shell);
		arcs.push_back(shell);
	}
	title_ = ObjectCodex::FindFirstActiveObjectByTag<TitleText>(title_Text);
	if (title_ != nullptr)
	{
		objects.push_back(title_);
	}
	prompt_ = ObjectCodex::FindFirstActiveObjectByTag<TitlePrompt>(title_Prompt);
	if (prompt_ != nullptr)
	{
		objects.push_back(prompt_);
	}
}

bool TitleManager::Listed_(const ObjectBase* object) const noexcept
{
	for (ObjectBase* listed : objects)
	{
		if (listed == object)
		{
			return true;
		}
	}
	return false;
}

void TitleManager::AdoptNew_(float dt)
{
	auto take = [this, dt](ObjectBase* object)
	{
		if (object == nullptr || !object->IsActive() || Listed_(object))
		{
			return;
		}
		objects.push_back(object);
		object->Update(dt);
	};
	for (TitleNodeBall* ball : ObjectCodex::FindActiveObjectsByTag<TitleNodeBall>(title_NodeBall))
	{
		take(ball);
	}
	for (TitleRefineFlash* flash : ObjectCodex::FindActiveObjectsByTag<TitleRefineFlash>(title_RefineFlash))
	{
		take(flash);
	}
}

std::size_t TitleManager::CountBalls_() const noexcept
{
	std::size_t count = 0;
	for (ObjectBase* object : objects)
	{
		if (object != nullptr && object->IsActive() && object->GetTag() == title_NodeBall)
		{
			++count;
		}
	}
	return count;
}
