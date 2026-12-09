#pragma once
#include "ObjectBase.h"
#include "IModuleNode.h"

namespace Rgph
{
	class RenderGraph;
}

// 一颗漂浮球。玻璃球和图标挂在同一个变换上，分界线和旋转对齐。
class TitleNodeBall : public ObjectBase
{
public:
	TitleNodeBall(Graphics& gfx, Rgph::RenderGraph& rg, Object_Type_Tag tag = Title_NodeBall);
	void OnEnable(void) override {}
	void Update(float dt) override;
	void Submit(void) override;
	// 玻璃球半径。图标半宽是它的 0.9 倍。
	void SetRadius(float radius) noexcept;
	// 图标和玻璃球的左右颜色一起换。
	void Show(ModuleNodeLabel primary, ModuleNodeLabel material, bool fused);

private:
	class Glass;
	class Icon;

	Glass* glass_{ nullptr };
	Icon* icon_{ nullptr };

	float radius_{ 3.0f };
	float yaw_{ 0.0f };
	// 平面半宽是缩放的一半。1.8 倍半径时，半宽是半径的 0.9。
	static constexpr float kIconScale_{ 1.8f };
	// 临时自转，度每秒换算后的弧度。用来看分界线是否一起转。
	static constexpr float kSpin_{ 25.0f * 3.14159265f / 180.0f };
};
