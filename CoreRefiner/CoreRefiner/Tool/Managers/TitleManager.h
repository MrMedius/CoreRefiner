#pragma once
#include "Graphics.h"

#include <memory>
#include <vector>

class ObjectBase;
class TitleText;
class TitlePrompt;
class TitleNodeBall;
namespace Rgph
{
	class RenderGraph;
}

class TitleManager
{
public:
	TitleManager(Graphics& gfx, Rgph::RenderGraph& rg);
	~TitleManager();
	void Update(float dt);
	void Submit();

	void RefreshText();
	void SetPromptVisible(bool visible) noexcept;
	void SetTitleAboveUi(bool above) noexcept;

private:
	Graphics& gfx_;
	Rgph::RenderGraph& rg_;

	std::vector<ObjectBase*> objects;

	std::vector<ObjectBase*> arcs;
	float yaw_{ 0.0f };

	TitleText* title_{ nullptr };
	TitlePrompt* prompt_{ nullptr };
	bool showPrompt_{ true };
	// 临时的一颗球。玻璃和图标在同一个物体上。后面换成成群飘入的球后删掉。
	std::unique_ptr<TitleNodeBall> testBall_;
};
