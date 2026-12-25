#pragma once
#include "Framework/Window/ConditionalNoexcept.h"

class Drawable;
class Graphics;
class Step;

namespace Rgph
{
	class Job
	{
	public:
		Job(const class Step* pStep, const class Drawable* pDrawable);
		void Execute(class Graphics& gfx) const noxnd;
		// 绑上这个任务的网格和步骤。深度预通道在这之后改绑空像素着色器。
		void Bind(class Graphics& gfx) const noxnd;
		// 按这个任务的网格发出绘制。要先 Bind。
		void Draw(class Graphics& gfx) const noxnd;
		// 这个任务要画的外形。Pass 用它读包围盒，决定这一帧画不画。
		[[nodiscard]] const class Drawable* GetDrawable() const noexcept;
	private:
		// 这个任务绑定的外形。Execute 时先绑它的网格。
		const class Drawable* pDrawable;
		// 这个任务所属的绘制步骤。Execute 时再绑步骤自己的着色器和常量。
		const class Step* pStep;
	};
}