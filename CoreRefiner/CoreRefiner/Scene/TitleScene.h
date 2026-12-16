#pragma once
#include "IScene.h"
#include "JsonTextCopy.h"
#include "CameraContainer.h"
#include "TitleCameraRig.h"

#include <functional>
#include <memory>
#include <optional>

class SceneDirector;
class Window;
class UI_Title;
class TitleManager;

namespace Rgph
{
	class TitleRenderGraph;
}

enum class TitlePhase
{
	View,   // 观赏。界面未出现，可以边缘转头。
	Return, // 回归。正在转回家，界面仍不出现。
	Ready   // 准备。界面已显示。
};

class TitleScene : public IScene
{
public:
	TitleScene(Window& wnd, SceneDirector& director, Rgph::TitleRenderGraph& titleRG, std::function<void()> onSettings);
	~TitleScene() override;

	TitleScene(const TitleScene&) = delete;
	TitleScene& operator=(const TitleScene&) = delete;

	void OnEnter() override;
	void OnLeave() override;
	void Update(float dt) override;
	void Submit() override;
	// 背景、标题球、炼成光，共三步。
	int PrepareCount() const override { return 3; }
	void PrepareStep(int index) override;

private:
	void RefreshIfLanguageChanged_();
	void BorrowLight_();

	Window& wnd_;
	SceneDirector& director_;
	Rgph::TitleRenderGraph& titleRG_;

	std::unique_ptr<TitleManager> pTitleManager_;
	CameraContainer cameras_;
	TitleCameraRig rig_;
	std::unique_ptr<UI_Title> uiTitle_;

	Language language_{ Language::Zh };
	TitlePhase phase_{ TitlePhase::View };
	// 原点那盏灯在点光源表里的编号。离开开始页就清空。
	std::optional<std::uint32_t> light_;
	// 界面显示后的闲置秒数。达到临界值后收回。
	float idle_{ 0.0f };
	// 唤出的鼠标键还按着时，不把它交给按钮。
	bool blockUi_{ false };
};
