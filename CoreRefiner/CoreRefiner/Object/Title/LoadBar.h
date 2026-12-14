#pragma once

#include <memory>

class Graphics;

namespace Rgph
{
	class RenderGraph;
}

// 加载页上的白色三维进度条。外框固定，中间的填充按进度变宽。
// 颜色画在界面之后，灰色挡在壳和进度条中间。影子仍写进点阴影。
class LoadBar
{
public:
	// gfx 是设备。rg 是标题渲染图，用来把外框和填充链进去。
	LoadBar(Graphics& gfx, Rgph::RenderGraph& rg);
	~LoadBar();

	LoadBar(const LoadBar&) = delete;
	LoadBar& operator=(const LoadBar&) = delete;

	// progress 是 0 到 1。0 是空的，1 是填满。超出范围会收进这个区间。
	void SetProgress(float progress) noexcept;
	// 提交外框和填充。颜色走界面之后的通道，影子走点阴影。
	void Submit() const;

private:
	// 外框四条和中间填充。定义在 cpp，这里只留指针。
	struct Pieces;
	// 五块方条。外框四条，填充一条。
	std::unique_ptr<Pieces> pieces_;
};
