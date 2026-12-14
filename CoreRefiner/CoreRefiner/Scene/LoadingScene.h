#pragma once
#include "IScene.h"
#include "CameraContainer.h"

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
	// 转动壳。镜头不跟鼠标。
	void Update(float dt) override;
	// 提交壳和原点灯，再执行标题渲染图。
	void Submit() override;

private:
	// 借原点那盏点光源。参数与标题相同。
	void BorrowLight_();
	// 把加载镜头放到标题的家位置 (0, 0, -30)，朝向原点。
	void PlaceHome_() noexcept;

	// 窗口。提交时要用它的设备。
	Window& wnd_;
	// 场景导演。这一步先留着，切换路由时再用。
	SceneDirector& director_;
	// 和标题共用的渲染图。
	Rgph::TitleRenderGraph& titleRG_;
	// 壳的转动和提交。不另造一套壳。
	std::unique_ptr<LoadingManager> pManager_;
	// 这一页自己的镜头。不使用标题那一份。
	CameraContainer cameras_;
	// 家位置上的那颗镜头。不跟鼠标。
	Camera* cam_{ nullptr };
	// 原点那盏灯在点光源表里的编号。离开时清空。
	std::optional<std::uint32_t> light_;
};
