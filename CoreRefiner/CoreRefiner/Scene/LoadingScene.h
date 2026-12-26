#pragma once
#include "IScene.h"
#include "CameraContainer.h"
#include "TitleCameraRig.h"

#include <condition_variable>
#include <cstdint>
#include <memory>
#include <mutex>
#include <optional>
#include <thread>

class Window;
class SceneDirector;
class LoadingManager;

namespace Rgph
{
	class TitleRenderGraph;
}

// 加载页。镜头和原点灯在这里。壳的转动和提交在 LoadingManager。
class LoadingScene : public IScene
{
public:
	// wnd 是窗口。director 是场景导演，之后用来离开加载页。titleRG 是和标题共用的渲染图。
	LoadingScene(Window& wnd, SceneDirector& director, Rgph::TitleRenderGraph& titleRG);
	~LoadingScene() override;

	LoadingScene(const LoadingScene&) = delete;
	LoadingScene& operator=(const LoadingScene&) = delete;

	void OnEnter() override;
	void OnLeave() override;
	// 转动壳。有排好的一步就做掉，并把完成的步数换成 0 到 1。镜头按标题菜单打开时的方式轻轻跟鼠标。
	void Update(float dt) override;
	// 提交壳、灰色挡板、进度条、原点灯和非当前相机的指示器，再执行标题渲染图。
	void Submit() override;

private:
	// 借原点那盏点光源。参数与标题相同。
	void BorrowLight_();
	// 把加载镜头放回家位置。跟鼠标的偏移也从这里清掉。
	void PlaceHome_() noexcept;
	// 按顺序把步号交给主线程，每交一步都等到主线程做完。不碰设备和对象。
	void QueueSteps_();
	// 通知排队线程停下并等待它结束。离开加载页和析构时调用。
	void StopQueue_();
	// 做线程交来的这一步。前面的步号是标签，后面的步号交给目标场景准备。
	void RunStep_(int index);

	// 排队状态。Idle 表示线程可以交下一步。Posted 表示主线程还没做完。Stop 表示要求线程退出。
	enum class QueueGate
	{
		Idle,
		Posted,
		Stop
	};

	// 窗口。提交时要用它的设备。
	Window& wnd_;
	// 场景导演。走满后用它进入事先记下的目标。
	SceneDirector& director_;
	// 和标题共用的渲染图。
	Rgph::TitleRenderGraph& titleRG_;
	// 壳的转动和提交，以及进度条、灰色挡板。不另造一套壳。
	std::unique_ptr<LoadingManager> pManager_;
	// 按顺序交步号的线程。离开时停掉。
	std::thread queue_;
	// 保护 queueGate_ 和 postedIndex_。
	std::mutex queueMutex_;
	// 线程和主线程互相等对方处理完一步时用。
	std::condition_variable queueCv_;
	// 当前排队状态。
	QueueGate queueGate_{ QueueGate::Idle };
	// 线程交出来、主线程还没做的步号。没有待做的步时是 -1。
	int postedIndex_{ -1 };
	// 清号的格数，等于 count。准备从这之后开始。
	int clearCount_{ 0 };
	// 清号之后接受准备的场景。没有目标，或目标就是加载页时是空。
	IScene* prepareScene_{ nullptr };
	// 这一轮一共多少步。清号格数加上目标的准备步数。进入时记下，进度用它当除数。
	int stepCount_{ 0 };
	// 主线程已经做完的步数。进入时归零。
	int finished_{ 0 };
	// 步已经全部做完。这一帧先把满条画出来，下一帧再离开。
	bool filled_{ false };
	// 这一页自己的镜头。不使用标题那一份，也不更新容器里的 Game Camera。
	CameraContainer cameras_;
	// 家位置上的那颗镜头。
	Camera* cam_{ nullptr };
	// 和标题菜单打开时同一套轻轻跟随。以家为中心，不吃屏幕边缘。
	TitleCameraRig rig_;
	// 原点那盏灯在点光源表里的编号。离开时清空。
	std::optional<std::uint32_t> light_;
};
