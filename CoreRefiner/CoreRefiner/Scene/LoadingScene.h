#pragma once
#include "IScene.h"
#include "CameraContainer.h"
#include "TitleCameraRig.h"

#include <cstdint>
#include <memory>
#include <optional>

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
	// 转动壳，并把经过时间换成 0 到 1。镜头按标题菜单打开时的方式轻轻跟鼠标。
	void Update(float dt) override;
	// 提交壳、灰色挡板、进度条和原点灯，再执行标题渲染图。
	void Submit() override;

private:
	// 借原点那盏点光源。参数与标题相同。
	void BorrowLight_();
	// 把加载镜头放回家位置。跟鼠标的偏移也从这里清掉。
	void PlaceHome_() noexcept;

	// 窗口。提交时要用它的设备。
	Window& wnd_;
	// 场景导演。走满后用它进入事先记下的目标。
	SceneDirector& director_;
	// 和标题共用的渲染图。
	Rgph::TitleRenderGraph& titleRG_;
	// 壳的转动和提交，以及进度条、灰色挡板。不另造一套壳。
	std::unique_ptr<LoadingManager> pManager_;
	// 这一页已经过的秒数。用来把进度从 0 走到 1。进入时清零。
	float elapsed_{ 0.0f };
	// 进度已经到 1。这一帧先把满条画出来，下一帧再离开。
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
