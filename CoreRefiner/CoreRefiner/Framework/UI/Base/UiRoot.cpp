#include "UiRoot.h"

#include "IUiComponent.h"
#include "IUiPopupConsumer.h"
#include "InputCodex.h"

namespace Ui
{
	void UiRoot::Clear() noexcept
	{
		components_.clear();
		focus_.ClearTabOrder();

		dominance_ = UiInputDominance::Mouse;
		pointerPrimaryWasDown_ = false;
		hasLastPointer_ = false;
	}

	void UiRoot::AddUiComponent(IUiComponent* component)
	{
		if (component == nullptr)
			return;
		components_.push_back(component);
	}

	void UiRoot::RebuildTabOrder()
	{
		std::vector<FocusHandle> order;
		order.reserve(components_.size());
		for (IUiComponent* c : components_)
		{
			if (c->IsFocusable() && c->GetFocusHandle() != kInvalidFocusHandle)
				order.push_back(c->GetFocusHandle());
		}
		focus_.SetTabOrder(std::move(order));
	}

	void UiRoot::InitLinkTechniques(Rgph::RenderGraph& rg)
	{
		for (IUiComponent* c : components_)
			c->LinkTechniques(rg);
		// 控件画布默认是白的。挂上绘制图时先按当前文字画一次。
		SyncViews();
	}

	void UiRoot::SyncViews()
	{
		for (IUiComponent* c : components_)
		{
			if (c != nullptr)
			{
				c->SyncView();
			}
		}
	}

	void UiRoot::StripPointerForWidgets_(UiInputFrame& out) noexcept
	{
		out.pointer.logicalX = 0.0f;
		out.pointer.logicalY = 0.0f;
		out.pointer.insideLogicalSurface = false;
		out.pointer.primaryDown = false;
		out.pointer.primaryPressed = false;
		out.pointer.primaryReleased = false;
	}

	void UiRoot::StripPrimaryPointer_(UiInputFrame& out) noexcept
	{
		out.pointer.primaryDown = false;
		out.pointer.primaryPressed = false;
		out.pointer.primaryReleased = false;
	}

	IUiPopupConsumer* UiRoot::FindOpenPopup_() const noexcept
	{
		for (IUiComponent* c : components_)
		{
			auto* popup = dynamic_cast<IUiPopupConsumer*>(c);
			if (popup != nullptr && popup->IsPopupOpen())
				return popup;
		}
		return nullptr;
	}

	IUiComponent* UiRoot::PopupAsComponent_(IUiPopupConsumer* popup) const noexcept
	{
		if (popup == nullptr)
			return nullptr;
		return dynamic_cast<IUiComponent*>(popup);
	}

	void UiRoot::UpdateAfterInput()
	{
		const UiInputFrame m = mouse_.BuildFrame(true);
		const UiInputFrame kbd = keyboard_.BuildFrame();
		const UiInputFrame pad = gamepad_.BuildFrame();

		const bool nonPointerSemantic =
			kbd.navigation.tabNext || kbd.navigation.tabPrev
			|| kbd.navigation.navUp || kbd.navigation.navDown
			|| kbd.action.confirmDown || kbd.action.confirmPressed || kbd.action.cancelPressed
			|| pad.navigation.tabNext || pad.navigation.tabPrev
			|| pad.navigation.navUp || pad.navigation.navDown
			|| pad.action.confirmDown || pad.action.confirmPressed || pad.action.cancelPressed;

		const bool inside = m.pointer.insideLogicalSurface;
		bool movedEnough = false;
		if (inside && hasLastPointer_)
		{
			const float dx = m.pointer.logicalX - lastPointerLogicalX_;
			const float dy = m.pointer.logicalY - lastPointerLogicalY_;
			const float thr = kMouseMoveDominanceThresholdPx;
			movedEnough = (dx * dx + dy * dy > thr * thr);
		}
		const bool mouseDownEdge = inside && m.pointer.primaryDown && !pointerPrimaryWasDown_;

		const UiInputDominance prev = dominance_;
		if (dominance_ == UiInputDominance::Mouse && nonPointerSemantic)
			dominance_ = UiInputDominance::NonPointer;
		else if (dominance_ == UiInputDominance::NonPointer && (movedEnough || mouseDownEdge))
			dominance_ = UiInputDominance::Mouse;

		if (dominance_ != prev)
		{
			if (dominance_ == UiInputDominance::Mouse)
				ResetToMouseDominantState_();
			else
				ResetToNonPointerDominantState_();
		}

		if (inside)
		{
			lastPointerLogicalX_ = m.pointer.logicalX;
			lastPointerLogicalY_ = m.pointer.logicalY;
			hasLastPointer_ = true;
		}
		else
			hasLastPointer_ = false;

		pointerPrimaryWasDown_ = m.pointer.primaryDown;

		UiInputFrame frame = m;
		MergeUiInputFramesOr(frame, kbd);
		MergeUiInputFramesOr(frame, pad);

		UiInputFrame widgetFrame = frame;
		if (dominance_ == UiInputDominance::NonPointer)
			StripPointerForWidgets_(widgetFrame);

		IUiPopupConsumer* const openPopup = FindOpenPopup_();
		IUiComponent* const popupComponent = PopupAsComponent_(openPopup);

		const bool popupBlocksUnderlying = openPopup != nullptr
			&& widgetFrame.pointer.insideLogicalSurface
			&& openPopup->BlocksUnderlyingPointerAt(
				widgetFrame.pointer.logicalX,
				widgetFrame.pointer.logicalY);

		UiInputFrame navigationFrame = frame;
		if (openPopup != nullptr)
			openPopup->OnPopupInput(navigationFrame, focus_);

		focus_.ApplyNavigation(navigationFrame);

		// 上键和下键分开问。多行输入栏到顶只放走上键，到底只放走下键。
		IUiComponent* focusedConsumer = nullptr;
		IUiComponent* fallbackConsumer = nullptr;
		for (IUiComponent* c : components_)
		{
			const bool consumeUp = c->ConsumesNavUp();
			const bool consumeDown = c->ConsumesNavDown();
			if (!consumeUp && !consumeDown)
				continue;

			if (focus_.IsFocused(c->GetFocusHandle()))
			{
				focusedConsumer = c;
				break;
			}

			if (fallbackConsumer == nullptr)
				fallbackConsumer = c;
		}

		if (focusedConsumer != nullptr)
		{
			if (frame.navigation.navUp)
			{
				if (focusedConsumer->ConsumesNavUp())
					focus_.RequestFocus(focusedConsumer->GetFocusHandle());
				else
					focus_.FocusPrev();
			}
			if (frame.navigation.navDown)
			{
				if (focusedConsumer->ConsumesNavDown())
					focus_.RequestFocus(focusedConsumer->GetFocusHandle());
				else
					focus_.FocusNext();
			}
		}
		else if (fallbackConsumer != nullptr && (frame.navigation.navUp || frame.navigation.navDown))
			focus_.RequestFocus(fallbackConsumer->GetFocusHandle());
		else
		{
			if (frame.navigation.navUp)
				focus_.FocusPrev();
			if (frame.navigation.navDown)
				focus_.FocusNext();
		}

		if (popupBlocksUnderlying
			&& dominance_ == UiInputDominance::Mouse
			&& popupComponent != nullptr)
		{
			const FocusHandle popupFocus = popupComponent->GetFocusHandle();
			if (popupFocus != kInvalidFocusHandle)
				focus_.RequestFocus(popupFocus);
		}

		TextInputFrame drainedText{};
		InputCodex::Get().DrainTextFrame(drainedText);
		widgetFrame.text.commitUtf8 = std::move(drainedText.commitUtf8);
		widgetFrame.text.imeCompositionUtf8 = std::move(drainedText.imeCompositionUtf8);
		widgetFrame.text.imeCompositionActive = drainedText.imeCompositionActive;

		bool textInputActive = false;
		for (IUiComponent* c : components_)
		{
			if (!focus_.IsFocused(c->GetFocusHandle()))
				continue;
			if (c->ConsumesTextInput())
			{
				textInputActive = true;
				break;
			}
		}
		InputCodex::Get().SetTextCaptureRequested(textInputActive);

		for (IUiComponent* c : components_)
		{
			UiInputFrame componentFrame = widgetFrame;
			if (popupBlocksUnderlying && c != popupComponent)
				StripPointerForWidgets_(componentFrame);

			c->Update(componentFrame, focus_);
			c->SyncView();
		}
	}

	void UiRoot::ResetToMouseDominantState_()
	{
		focus_.ClearFocus();
		for (IUiComponent* c : components_)
			c->ResetPointerInteraction();
	}

	void UiRoot::ResetToNonPointerDominantState_()
	{
		for (IUiComponent* c : components_)
			c->ResetPointerInteraction();
	}

	void UiRoot::Submit(const std::size_t channelMask) const
	{
		IUiComponent* const popupComponent = PopupAsComponent_(FindOpenPopup_());

		for (const IUiComponent* c : components_)
		{
			if (popupComponent != nullptr && c == popupComponent)
				continue;
			c->Submit(channelMask);
		}

		if (popupComponent != nullptr)
			popupComponent->Submit(channelMask);
	}
}
