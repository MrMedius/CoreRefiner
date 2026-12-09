#pragma once
#include "Camera.h"
#include "Graphics.h"

#include <cmath>

// 开始页的镜头。只改 Title Camera 的位置和朝向，不碰 Game Camera。
class TitleCameraRig
{
public:
	void Bind(Camera& cam) noexcept
	{
		cam_ = &cam;
	}

	::Camera& GetCamera() noexcept
	{
		return *cam_;
	}

	// 半径 30，theta 0，phi π。在 (0, 0, -30)，朝 +Z，正对 0° 实壁。
	void GoHome() noexcept
	{
		returning_ = false;
		arrived_ = false;
		theta_ = 0.0f;
		phi_ = kPi_;
		Apply_();
	}

	// 沿最短的 phi 转回家。已经在家就立刻到位。
	void BeginReturn() noexcept
	{
		if (returning_)
		{
			return;
		}
		phiDelta_ = WrapPi_(kPi_ - phi_);
		thetaDelta_ = -theta_;
		if (std::fabs(phiDelta_) < 1.0e-4f && std::fabs(thetaDelta_) < 1.0e-4f)
		{
			theta_ = 0.0f;
			phi_ = kPi_;
			arrived_ = true;
			Apply_();
			return;
		}
		fromTheta_ = theta_;
		fromPhi_ = phi_;
		returnT_ = 0.0f;
		returning_ = true;
	}

	bool IsReturning() const noexcept { return returning_; }

	// 这一帧刚回到家。只取一次。
	bool ConsumeArrived() noexcept
	{
		const bool arrived = arrived_;
		arrived_ = false;
		return arrived;
	}

	// edge 为真时，鼠标进屏幕外圈才转。回正途中不转。
	void Update(float dt, int mouseX, int mouseY, bool edge) noexcept
	{
		if (returning_)
		{
			Return_(dt);
		}
		else if (edge)
		{
			Turn_(dt, mouseX, mouseY);
		}
		Apply_();
	}

	// 界面开着时用。以家为中心，按鼠标相对屏幕中心轻轻偏。不吃边缘。
	void Follow(float dt, int mouseX, int mouseY) noexcept
	{
		if (returning_)
		{
			Return_(dt);
		}
		else
		{
			Follow_(dt, mouseX, mouseY);
		}
		Apply_();
	}

private:
	static float WrapPi_(float angle) noexcept
	{
		const float turn = kPi_ * 2.0f;
		float wrapped = std::fmod(angle + kPi_, turn);
		if (wrapped < 0.0f)
		{
			wrapped += turn;
		}
		return wrapped - kPi_;
	}

	void Return_(float dt) noexcept
	{
		returnT_ += dt / kReturnTime_;
		float u = returnT_;
		if (u > 1.0f)
		{
			u = 1.0f;
		}
		// 两头慢、中间快。
		const float e = u * u * (3.0f - 2.0f * u);
		theta_ = fromTheta_ + thetaDelta_ * e;
		phi_ = fromPhi_ + phiDelta_ * e;
		if (u >= 1.0f)
		{
			returning_ = false;
			theta_ = 0.0f;
			phi_ = kPi_;
			arrived_ = true;
		}
	}

	void Follow_(float dt, int mouseX, int mouseY) noexcept
	{
		const float width = static_cast<float>(SCREEN_WIDTH);
		const float height = static_cast<float>(SCREEN_HEIGHT);
		float nx = 0.0f;
		float ny = 0.0f;
		if (width > 0.0f && height > 0.0f)
		{
			// 屏幕中心是 0。右和上是正。出了屏幕也停在两端。
			nx = (static_cast<float>(mouseX) / width) * 2.0f - 1.0f;
			ny = 1.0f - (static_cast<float>(mouseY) / height) * 2.0f;
		}
		if (nx > 1.0f)
		{
			nx = 1.0f;
		}
		else if (nx < -1.0f)
		{
			nx = -1.0f;
		}
		if (ny > 1.0f)
		{
			ny = 1.0f;
		}
		else if (ny < -1.0f)
		{
			ny = -1.0f;
		}

		// 往右看 phi 增大。屏幕上方 ny 为正，theta 增大，视线往上看。
		const float targetPhi = kPi_ + nx * kFollowPhi_;
		const float targetTheta = ny * kFollowTheta_;
		const float blend = 1.0f - std::exp(-dt / kFollowTime_);
		theta_ += (targetTheta - theta_) * blend;
		phi_ += WrapPi_(targetPhi - phi_) * blend;
	}

	void Turn_(float dt, int mouseX, int mouseY) noexcept
	{
		const float width = static_cast<float>(SCREEN_WIDTH);
		const float height = static_cast<float>(SCREEN_HEIGHT);
		const float bandX = kEdge_ * width;
		const float bandY = kEdge_ * height;
		const float x = static_cast<float>(mouseX);
		const float y = static_cast<float>(mouseY);

		float yaw = 0.0f;
		if (x < bandX)
		{
			yaw = -((bandX - x) / bandX);
		}
		else if (x > width - bandX)
		{
			yaw = (x - (width - bandX)) / bandX;
		}

		// 屏幕上方 y 小。正 theta 把镜头放到下方，视线往上看。
		float pitch = 0.0f;
		if (y < bandY)
		{
			pitch = (bandY - y) / bandY;
		}
		else if (y > height - bandY)
		{
			pitch = -((y - (height - bandY)) / bandY);
		}

		phi_ += yaw * kMaxSpeed_ * dt;
		theta_ += pitch * kMaxSpeed_ * dt;
		if (theta_ > kThetaLimit_)
		{
			theta_ = kThetaLimit_;
		}
		else if (theta_ < -kThetaLimit_)
		{
			theta_ = -kThetaLimit_;
		}

		const float turn = kPi_ * 2.0f;
		phi_ = std::fmod(phi_, turn);
		if (phi_ < 0.0f)
		{
			phi_ += turn;
		}
	}

	void Apply_() noexcept
	{
		if (cam_ == nullptr)
		{
			return;
		}
		const float cp = std::cos(theta_);
		const float sp = std::sin(theta_);
		const float cy = std::cos(phi_);
		const float sy = std::sin(phi_);
		cam_->SetPos({ kRadius_ * cp * sy, kRadius_ * -sp, kRadius_ * cp * cy });
		// x 是 pitch，y 是 yaw。偏航再转半圈，前方从这里指向原点。
		cam_->SetRot({ -theta_, phi_ + kPi_, 0.0f });
	}

	::Camera* cam_{ nullptr };
	float theta_{ 0.0f };
	float phi_{ 3.14159265f };
	bool returning_{ false };
	bool arrived_{ false };
	float returnT_{ 0.0f };
	float fromTheta_{ 0.0f };
	float fromPhi_{ 3.14159265f };
	float thetaDelta_{ 0.0f };
	float phiDelta_{ 0.0f };

	// 和原来开始页的半径一样。小于实壁内半径。
	static constexpr float kRadius_{ 30.0f };
	static constexpr float kPi_{ 3.14159265f };
	// 屏幕外圈。每边的 30%。
	static constexpr float kEdge_{ 0.3f };
	// 贴边时每秒 60 度。圈内按深入程度缩小。
	static constexpr float kMaxSpeed_{ 60.0f * kPi_ / 180.0f };
	// 上下各 70 度。左右可以转满一圈。
	static constexpr float kThetaLimit_{ 70.0f * kPi_ / 180.0f };
	// 从任意朝向转回家的时间。
	static constexpr float kReturnTime_{ 0.5f };
	// 界面打开时，相对家位置最多偏这么多。
	static constexpr float kFollowPhi_{ 9.0f * kPi_ / 180.0f };
	static constexpr float kFollowTheta_{ 6.0f * kPi_ / 180.0f };
	// 跟到目标角大约用的时间。
	static constexpr float kFollowTime_{ 0.15f };
};
