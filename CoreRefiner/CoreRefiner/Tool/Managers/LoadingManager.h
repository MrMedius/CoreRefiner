#pragma once

#include <memory>

class Graphics;
class LoadBar;
class Canvas2D;

namespace Rgph
{
	class RenderGraph;
}

// 加载页上画出来的东西。背景壳、进度条和灰色挡板都是这一页自己的。
// 镜头和灯留在 LoadingScene。
class LoadingManager
{
public:
	// gfx 是设备。rg 是标题渲染图。构造时只记下它们，进度条和灰色在进入时再造。
	LoadingManager(Graphics& gfx, Rgph::RenderGraph& rg);
	~LoadingManager();

	LoadingManager(const LoadingManager&) = delete;
	LoadingManager& operator=(const LoadingManager&) = delete;

	// 进入加载页时调用。造出背景壳、进度条和灰色挡板。在主线程。
	void Prepare();
	// 离开加载页时调用。清掉背景壳和进度条，释放灰色挡板。在主线程。
	void Release();
	// 有标题壳时抄一次它的偏航，避免进入加载页时跳回 0。不留那份地址。
	void SyncYawFromShells() noexcept;
	// 按标题的转速更新壳的偏航，并把旋转抄到外形上。
	void Update(float dt);
	// progress 是 0 到 1，交给进度条的填充。
	void SetProgress(float progress) noexcept;
	// 提交壳、灰色挡板和进度条。不提交标题字、提示和球。
	void Submit();

private:
	// 造出这一页的 3 片实壁和 3 片星海。标签是 load_Shell。
	void BuildShells_();
	// 把 yaw_ 写到没有父物体的活动壳上，再更新外形。dt 是这一帧的秒数。
	void TurnShells_(float dt);

	// 设备。进入时用来造进度条和灰色。
	Graphics& gfx_;
	// 标题渲染图。进度条和灰色在进入时链上去。
	Rgph::RenderGraph& rg_;
	// 壳当前的偏航，单位弧度。
	float yaw_{ 0.0f };
	// 白色三维进度条。在对象池里，标签是 load_Bar。池拥有它，这里只留地址。
	LoadBar* bar_{ nullptr };
	// 全屏半透明黑。和标题菜单的暗底同一张做法，挡在壳和进度条中间。
	std::unique_ptr<Canvas2D> dim_;
};
