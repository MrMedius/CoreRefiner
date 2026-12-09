#pragma once
#include "Graphics.h"

#include <vector>

class ObjectBase;
class TitleText;
class TitlePrompt;
namespace Rgph
{
	class RenderGraph;
}

class TitleManager
{
public:
	TitleManager(Graphics& gfx, Rgph::RenderGraph& rg);
	void Update(float dt);
	void Submit();

	void RefreshText();
	void SetPromptVisible(bool visible) noexcept;
	void SetTitleAboveUi(bool above) noexcept;

private:
	[[nodiscard]] std::size_t CountBalls_() const noexcept;
	Graphics& gfx_;
	Rgph::RenderGraph& rg_;

	std::vector<ObjectBase*> objects;

	std::vector<ObjectBase*> arcs;
	float yaw_{ 0.0f };

	TitleText* title_{ nullptr };
	TitlePrompt* prompt_{ nullptr };
	bool showPrompt_{ true };

	float spawnWait_{ 0.0f };
};
