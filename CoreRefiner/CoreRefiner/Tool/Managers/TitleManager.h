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
	// 关掉漂浮球和炼成光，灯在各自的 Deactivate 里还掉。离开开始页时，在光源 Reset 之前调用。
	void Dismiss();

private:
	[[nodiscard]] std::size_t CountBalls_() const noexcept;
	[[nodiscard]] bool Listed_(const ObjectBase* object) const noexcept;
	// 这一帧才放进池里的球和光，补进对象表并更新一次。
	void AdoptNew_(float dt);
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
