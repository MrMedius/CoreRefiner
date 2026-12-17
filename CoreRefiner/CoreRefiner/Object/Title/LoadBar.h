#pragma once

#include "ObjectBase.h"

#include <memory>

namespace Rgph
{
	class RenderGraph;
}

class LoadBar : public ObjectBase
{
public:
	// gfx 是设备。rg 是标题渲染图，用来把外框和填充链进去。tag 默认是 load_Bar。
	LoadBar(Graphics& gfx, Rgph::RenderGraph& rg, Object_Type_Tag tag = load_Bar);
	~LoadBar() override;

	LoadBar(const LoadBar&) = delete;
	LoadBar& operator=(const LoadBar&) = delete;

	void OnEnable(void) override {}
	// dt 是这一帧的秒数。进度不在这里变，只转给组件。
	void Update(float dt) override;
	// 提交外框和填充。颜色走界面之后的通道，影子走点阴影。
	void Submit(void) override;
	// progress 是 0 到 1。0 是空的，1 是填满。超出范围会收进这个区间。
	void SetProgress(float progress) noexcept;

private:
	// 外框四条和中间填充。定义在 cpp，这里只留指针。
	struct Pieces;
	// 五块方条。外框四条，填充一条。
	std::unique_ptr<Pieces> pieces_;
};
