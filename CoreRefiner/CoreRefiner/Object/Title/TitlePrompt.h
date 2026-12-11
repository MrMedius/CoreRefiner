#pragma once
#include "ObjectBase.h"

class Canvas;

namespace Rgph
{
	class RenderGraph;
}

// 观赏阶段的「按下任意按键」。回归一开始就不再提交。位置由 TitleManager 写入。
class TitlePrompt : public ObjectBase
{
public:
	TitlePrompt(Graphics& gfx, Rgph::RenderGraph& rg, Object_Type_Tag tag = Title_Prompt);
	void OnEnable(void) override {}
	void Update(float dt) override;
	void Submit(void) override;
	// 按当前语言重画。背景保持透明，影子只留在字上。
	void RefreshText();
	// 浮动的中心。局部 Y 在这点上下走。
	void SetHome(float x, float y, float z) noexcept;

private:
	Canvas* canvas_{ nullptr };
	float homeX_{ 0.0f };
	float homeY_{ 0.0f };
	float homeZ_{ 0.0f };
	float time_{ 0.0f };
};
