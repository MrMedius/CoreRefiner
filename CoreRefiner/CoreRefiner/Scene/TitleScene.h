#pragma once
#include "IScene.h"
#include "JsonTextCopy.h"
#include "CameraContainer.h"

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

private:
	void RefreshIfLanguageChanged_();
	void PlaceMainCamera_() noexcept;
	// 借原点那盏投影灯。已经借到就只刷新参数。
	void BorrowLight_();

	Window& wnd_;
	SceneDirector& director_;
	Rgph::TitleRenderGraph& titleRG_;
	// 开始页的实壁、窗口和标题。构造时创建，离开开始页不释放。
	std::unique_ptr<TitleManager> pTitleManager_;
	CameraContainer cameras_;
	std::unique_ptr<UI_Title> uiTitle_;

	float theta_{ 0.0f };
	float phi_{ 3.14159265f };
	static constexpr float kCameraRadius_{ 30.0f };

	Language language_{ Language::Zh };
	// 原点那盏灯在点光源表里的编号。离开开始页就清空。
	std::optional<std::uint32_t> light_;
};
