#include "TitleManager.h"

#include "ObjectBase.h"
#include "ObjectCodex.h"
#include "RenderGraph.h"
#include "Title/TitleNodeBall.h"
#include "Title/TitlePrompt.h"
#include "Title/TitleShell.h"
#include "Title/TitleText.h"
#include "Framework/Helpers/Mathematics/Math.h"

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
}

TitleManager::TitleManager(Graphics& gfx, Rgph::RenderGraph& rg)
	:
	gfx_(gfx),
	rg_(rg)
{
	// 三面墙壁和三个背景
	for (int i = 0; i < 3; ++i)
	{
		// 实壁和星海都是厚瓣，只换像素着色器。两份地址：一份进总表，一份进弧面表。
		ObjectBase* solid = ObjectCodex::AcquirePersistent<TitleShell>(Title_Shell, gfx_, rg_, kCenters[i] - kHalfSpan, kSolidInner, kSolidOuter, std::string(kLitShader));
		objects.push_back(solid);
		arcs.push_back(solid);
		ObjectBase* sky = ObjectCodex::AcquirePersistent<TitleShell>(Title_Shell, gfx_, rg_, kSkyCenters[i] - kHalfSpan, kSkyInner, kSkyOuter, std::string(kSkyShaders[i]));
		objects.push_back(sky);
		arcs.push_back(sky);
	}
	// 不挂在实壁上。挂上会跟着那一瓣转。位置盖掉 TitleText 构造里的默认值。
	title_ = ObjectCodex::AcquirePersistent<TitleText>(Title_Text, gfx_, rg_);
	title_->GetTransform().SetPosition(kTitleX, kTitleY, kTitleZ);
	objects.push_back(title_);

	prompt_ = ObjectCodex::AcquirePersistent<TitlePrompt>(Title_Prompt, gfx_, rg_);
	prompt_->SetHome(kPromptX, kPromptY, kPromptZ);
	objects.push_back(prompt_);

	// 家位置的镜头在 (0, 0, -30)，朝 +Z。原点这颗在正前方。左绿右紫，用来看分界线。
	// 球心和原点的点光重合。图标面片穿过光源，阴影近平面是 0.5，六个面都没有面积，所以这颗暂时没有影子。
	testBall_ = std::make_unique<TitleNodeBall>(gfx_, rg_);
	testBall_->GetTransform().SetPosition(0.0f, 0.0f, 0.0f);
	testBall_->SetRadius(3.0f);
	testBall_->Show(ModuleNodeLabel::Rule_Child, ModuleNodeLabel::Element_Yin, true);
	objects.push_back(testBall_.get());
}

// 测试球的类型在这个 cpp 里才完整，析构放在这里。
TitleManager::~TitleManager() = default;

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
	for (ObjectBase* object : objects)
	{
		if (object != nullptr && object->IsActive())
		{
			object->Update(dt);
		}
	}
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
