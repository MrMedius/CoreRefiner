#pragma once
#include "Canvas.h"
#include "Graphics.h"

#include <DirectXMath.h>

// 三维波纹画布。参数和像素着色器与 Canvas2DRipples 相同，变换走三维。
class Canvas3DRipples : public Canvas
{
public:
	struct Params
	{
		DirectX::XMFLOAT4 bgColor{ 0.0f, 0.0f, 0.0f, 0.0f };
		DirectX::XMFLOAT4 ringColor{ 0.0f, 0.8f, 0.0f, 0.5f };
		float period{ 3.0f };
		float thickness{ 0.05f };
		float ringCount{ 3.0f };
		float aspect{ 1.0f };
	};

	Canvas3DRipples(Graphics& gfx, unsigned width, unsigned height);
	~Canvas3DRipples() override = default;

	void SetParams(const Params& params) noexcept { params_ = params; }
	[[nodiscard]] const Params& GetParams() const noexcept { return params_; }
	Params& GetParams() noexcept { return params_; }
	// above 为真时画在界面之后。为假时和场景一起写深度，玻璃球才能挡住它。
	void SetAboveUi(bool above) noexcept;

	static Params MakeDefaultParams(unsigned width, unsigned height) noexcept;

private:
	class ParamsCbuf;
	Params params_{};
};
