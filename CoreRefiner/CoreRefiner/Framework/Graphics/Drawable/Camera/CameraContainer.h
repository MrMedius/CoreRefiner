#pragma once
#include "Framework/Window/Window.h"
#include <vector>
#include <memory>

class Camera;
class Graphics;
namespace Rgph
{
	class RenderGraph;
}

class CameraContainer
{
public:
	CameraContainer(Graphics& gfx);
	void Bind( Graphics& gfx );
	Camera& AddCamera( std::shared_ptr<Camera> pCam );
	Camera* operator->();
	~CameraContainer();
	void Update(float dt, DirectX::XMFLOAT3 pos, Window* wnd) noexcept;
	// 进入时把 Game Camera 直接放到跟随这个点的轨道上。
	void SnapFollow(DirectX::XMFLOAT3 pos) noexcept;
	void Submit(size_t channels) const;
	void Reset();
	void SpawnWindow(Graphics& gfx);
	void LinkTechniques(Rgph::RenderGraph& rg);
	Camera& GetActiveCamera();
	Camera& GameCamera() noexcept;
	void SetActiveCamera(Camera& cam) noexcept;
private:
	Camera& GetControlledCamera();
private:
	std::vector<std::shared_ptr<Camera>> cameras;
	int active = 0;
	int controlled = 0;

	// Camera Follow
	float FollowRadius = 50.0f;
	float FollowPitch = DirectX::XM_PI / 4.0f;
	// 每秒靠近跟随点的比例。60 帧时乘 dt 后仍大约每帧靠近 10%。
	float FollowLerp = 6.0f;
	// 相机正在跟着的点。每帧向玩家位置靠近一部分。
	DirectX::XMFLOAT3 FollowTarget{ 0.0f,40.0f,0.0f };




	// Screen Effects
public:
	void SetScreenShake(int frames, float minRange, float maxRange);
	void SetScreenFroze(int frames);
	bool GetScreenFroze(void) const { return FrozeScreen; }
private:
	void ScreenShake(void);
	void ScreenFroze(void);
private:
	// Camera Shake
	int ShakeFrames{ 0 };
	float ShakeMinRange{ 0.0f };
	float ShakeMaxRange{ 0.0f };

	// Frame Freeze
	int FrozeFrames{ 0 };
	bool FrozeScreen{ false };
};