#pragma once
#include "Graphics.h"

#include "ButtonCanvasComponent.h"

#include "UiRoot.h"
#include "Canvas2D.h"
#include "UiCopy.h"

#include "Channels.h"

#include <memory>
#include <functional>

class UI_Title
{
public:
	UI_Title(Graphics& gfx, Rgph::RenderGraph& rg)
	{
		unsigned centerX = SCREEN_WIDTH / 2u;
		unsigned centerY = SCREEN_HEIGHT / 2u;

		{
			// 全屏半透明黑。矩形默认是白的，清成黑。三维标题在界面之后画，不会被这层盖住。
			dim_ = std::make_unique<Canvas2D>(gfx, SCREEN_WIDTH, SCREEN_HEIGHT);
			dim_->SetPosition(DirectX::XMFLOAT3{ static_cast<float>(centerX), static_cast<float>(centerY), 0.0f });
			dim_->SetScale(DirectX::XMFLOAT3{ static_cast<float>(SCREEN_WIDTH), static_cast<float>(SCREEN_HEIGHT), 1.0f });
			dim_->Clear(Color(Colors::Black, 128u));
			dim_->LinkTechniques(rg);
		}
		{
			unsigned spacingY = SCREEN_HEIGHT / 20u;
			unsigned btnWidth = SCREEN_WIDTH / 8u;
			unsigned btnHeight = SCREEN_HEIGHT / 15u;

			Ui::ButtonCanvasStyle style{};
			style.primaryFont = Text::FontSource::System(L"Microsoft YaHei UI");

			btnA_ = std::make_unique<Ui::ButtonCanvasComponent>(
				gfx, 501u,
				static_cast<float>(centerX),
				static_cast<float>(centerY + spacingY * 2u),
				static_cast<float>(btnWidth),
				static_cast<float>(btnHeight),
				style);
			btnB_ = std::make_unique<Ui::ButtonCanvasComponent>(
				gfx, 502u,
				static_cast<float>(centerX),
				static_cast<float>(centerY + spacingY * 4u),
				static_cast<float>(btnWidth),
				static_cast<float>(btnHeight),
				style);
			btnC_ = std::make_unique<Ui::ButtonCanvasComponent>(
				gfx, 503u,
				static_cast<float>(centerX),
				static_cast<float>(centerY + spacingY * 6u),
				static_cast<float>(btnWidth),
				static_cast<float>(btnHeight),
				style);

			btnA_->Button().SetOnClick([this] { if (onNewGame_) onNewGame_(); });
			btnB_->Button().SetOnClick([this] { if (onSettings_) onSettings_(); });
			btnC_->Button().SetOnClick([this] { PostQuitMessage(0); });

			RefreshLabels();

			uiRoot = std::make_unique<Ui::UiRoot>();
			uiRoot->Clear();
			btnA_->RegisterTo(*uiRoot);
			btnB_->RegisterTo(*uiRoot);
			btnC_->RegisterTo(*uiRoot);

			uiRoot->RebuildTabOrder();
			uiRoot->InitLinkTechniques(rg);
		}
	}
	~UI_Title() = default;

	void Show() noexcept { visible_ = true; }
	void Hide() noexcept { visible_ = false; }
	bool IsVisible() const noexcept { return visible_; }

	void Update(float dt)
	{
		(void)dt;
		// 收起时不读按钮。下一次显示前，这次按键不会点到按钮上。
		if (!visible_ || uiRoot == nullptr)
		{
			return;
		}
		uiRoot->UpdateAfterInput();
	}

	void Submit(void)
	{
		if (!visible_)
		{
			return;
		}
		// 暗底在按钮前面。三维标题不在这条 pass 里。
		if (dim_ != nullptr)
		{
			dim_->Submit(Chan::ui);
		}
		if (uiRoot != nullptr)
		{
			uiRoot->Submit(Chan::ui);
		}
	}

	// 按当前语言刷 New Game / Settings / Quit。
	void RefreshLabels()
	{
		if (btnA_ != nullptr)
		{
			btnA_->Button().SetLabel(GetUiCopy("title.new_game"));
		}
		if (btnB_ != nullptr)
		{
			btnB_->Button().SetLabel(GetUiCopy("title.settings"));
		}
		if (btnC_ != nullptr)
		{
			btnC_->Button().SetLabel(GetUiCopy("title.quit"));
		}
	}

	void SetOnNewGame(std::function<void()> cb) { onNewGame_ = std::move(cb); }
	void SetOnSettings(std::function<void()> cb) { onSettings_ = std::move(cb); }

private:
	std::unique_ptr<Canvas2D> dim_;
	// 这一步默认还显示。收回放到后面的步骤。
	bool visible_{ true };

	std::unique_ptr<Ui::UiRoot> uiRoot;

	std::unique_ptr<Ui::ButtonCanvasComponent> btnA_{};
	std::unique_ptr<Ui::ButtonCanvasComponent> btnB_{};
	std::unique_ptr<Ui::ButtonCanvasComponent> btnC_{};

	std::function<void()> onNewGame_{};
	std::function<void()> onSettings_{};
};