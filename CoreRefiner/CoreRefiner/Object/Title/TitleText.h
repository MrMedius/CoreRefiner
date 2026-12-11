#pragma once
#include "ObjectBase.h"

class Canvas;
class Canvas3DRipples;
class VisualComponent;

namespace Rgph
{
	class RenderGraph;
}

// 开始页的三层标题。后是波纹底，中是实心字，前是波纹字。初始位置由 TitleManager 在构造时写入。
class TitleText : public ObjectBase
{
public:
	TitleText(Graphics& gfx, Rgph::RenderGraph& rg, Object_Type_Tag tag = Title_Text);
	void OnEnable(void) override {}
	void Update(float dt) override;
	void Submit(void) override;
	// 按当前语言重画实心字和前层波纹字。
	void RefreshText();
	// above 为真时三层都画在界面之后。为假时和场景一起写深度。
	void SetAboveUi(bool above) noexcept;

private:
	// 三块同步到同一个世界变换之后，再把中层和前层往球心挪一点。
	void PlaceLayers_();

	VisualComponent* back_{ nullptr };
	VisualComponent* solid_{ nullptr };
	VisualComponent* front_{ nullptr };
	Canvas3DRipples* backRipple_{ nullptr };
	Canvas* solidCanvas_{ nullptr };
	Canvas* frontCanvas_{ nullptr };
};
