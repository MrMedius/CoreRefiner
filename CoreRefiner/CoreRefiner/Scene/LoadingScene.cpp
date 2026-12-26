#include "LoadingScene.h"

#include "Camera.h"
#include "Channels.h"
#include "DeferredDisableQueue.h"
#include "ObjectBase.h"
#include "ObjectCodex.h"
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
	// 相机指示器和视锥线框链到加载页这张图。不链的话提交进不了队列。
	cameras_.LinkTechniques(titleRG_);
}

LoadingScene::~LoadingScene()
{
	StopQueue_();
}

void LoadingScene::OnEnter()
{
	// 开始页和加载页共用这张图。进来时丢掉上一页的层级结果，这一帧不按旧图剔除。
	titleRG_.InvalidateDepthHi();
	// 上一场可能还有等着关掉的对象。清空之前先处理完。
	DeferredDisableQueue::Get().Flush();
	LightSourceCodex::Get().Directional().SetAmbientIntensity(kAmbient);
	BorrowLight_();
	if (cam_ != nullptr)
	{
		cameras_.SetActiveCamera(*cam_);
	}
	PlaceHome_();
	// 上一轮的线程如果还在，先停掉。打开游戏时这里还没有线程。
	StopQueue_();
	filled_ = false;
	finished_ = 0;
	// 先按标签清到 count 之前，再接目标场景的准备。进入时记下，中途改目标不重算。
	clearCount_ = static_cast<int>(Object_Type_Tag::count);
	prepareScene_ = nullptr;
	int prepareCount = 0;
	if (const std::optional<SceneId> target = director_.Target())
	{
		if (IScene* scene = director_.Find(*target))
		{
			if (scene != this)
			{
				prepareScene_ = scene;
				prepareCount = scene->PrepareCount();
			}
		}
	}
	if (prepareCount < 0)
	{
		prepareCount = 0;
	}
	stepCount_ = clearCount_ + prepareCount;
	postedIndex_ = -1;
	{
		std::lock_guard<std::mutex> lock(queueMutex_);
		queueGate_ = QueueGate::Idle;
	}
	queue_ = std::thread([this] { QueueSteps_(); });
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
	// 先停排队，再删这一页的进度条和灰色。
	StopQueue_();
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
	if (cam_ != nullptr)
	{
		// 和标题菜单打开时一样。以家为中心轻轻偏，不吃屏幕边缘。
		const int mouseX = InputCodex::Get().MouseX();
		const int mouseY = InputCodex::Get().MouseY();
		rig_.Follow(dt, mouseX, mouseY);
	}
	int index = -1;
	{
		std::lock_guard<std::mutex> lock(queueMutex_);
		if (queueGate_ == QueueGate::Posted)
		{
			index = postedIndex_;
		}
	}
	if (index >= 0)
	{
		// 设备和对象只在主线程上动。锁已经放开。
		RunStep_(index);
		{
			std::lock_guard<std::mutex> lock(queueMutex_);
			postedIndex_ = -1;
			queueGate_ = QueueGate::Idle;
		}
		queueCv_.notify_one();
		finished_ += 1;
		if (pManager_ != nullptr && stepCount_ > 0)
		{
			pManager_->SetProgress(static_cast<float>(finished_) / static_cast<float>(stepCount_));
		}
	}
	if (pManager_ != nullptr)
	{
		pManager_->Update(dt);
	}
	// 全部做完的这一帧先画出满条。下一帧再进入目标。
	if (stepCount_ > 0 && finished_ >= stepCount_)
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
	// 只提交非当前相机。勾选 Camera Indicator 或 Frustum Indicator 后才会真正画。
	cameras_.Submit(Chan::main);
	// 战斗会把标记链到另一张图。这里链回标题图，壳才收得到这盏灯的影子。
	LightSourceCodex::Get().Points().LinkMarkers(wnd_.Gfx(), titleRG_);
	LightSourceCodex::Get().Points().SubmitMarkers(wnd_.Gfx());
	titleRG_.Execute(wnd_.Gfx());

#ifdef _DEBUG
	// 加载页原来没有摄像机窗口。没有它就勾不上指示器，提交了也看不见。
	cameras_.SpawnWindow(wnd_.Gfx());
	// 和开始页同一张导出窗口。点光和预通道深度放在一起。
	titleRG_.RenderWindows(wnd_.Gfx());
#endif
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

void LoadingScene::QueueSteps_()
{
	for (int i = 0; i < stepCount_; ++i)
	{
		std::unique_lock<std::mutex> lock(queueMutex_);
		queueCv_.wait(lock, [this] { return queueGate_ == QueueGate::Idle || queueGate_ == QueueGate::Stop; });
		if (queueGate_ == QueueGate::Stop)
		{
			return;
		}
		postedIndex_ = i;
		queueGate_ = QueueGate::Posted;
		queueCv_.notify_one();
		queueCv_.wait(lock, [this] { return queueGate_ == QueueGate::Idle || queueGate_ == QueueGate::Stop; });
		if (queueGate_ == QueueGate::Stop)
		{
			return;
		}
	}
}

void LoadingScene::StopQueue_()
{
	{
		std::lock_guard<std::mutex> lock(queueMutex_);
		queueGate_ = QueueGate::Stop;
	}
	queueCv_.notify_all();
	if (queue_.joinable())
	{
		queue_.join();
	}
}

void LoadingScene::RunStep_(int index)
{
	if (index < 0 || index >= stepCount_)
	{
		return;
	}
	if (index < clearCount_)
	{
		const auto tag = static_cast<Object_Type_Tag>(index);
		// 背景壳和进度条是这一页自己的。扫到只占一格，离开时再清。
		if (tag == load_Shell || tag == load_Bar)
		{
			return;
		}
		// 池里没有这一号也算一步。有就整号删掉，玩家和场地同样删。
		ObjectCodex::ClearTag(tag);
		return;
	}
	// 清号之后的步。目标场景自己决定这一步造什么。结算和预览没有步。
	if (prepareScene_ != nullptr)
	{
		prepareScene_->PrepareStep(index - clearCount_);
	}
}
