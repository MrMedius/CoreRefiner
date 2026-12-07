#pragma once
#include "Graphics.h"
#include "SolidSphere.h"
#include "ConstantBuffers.h"
#include "Framework/Window/ConditionalNoexcept.h"

namespace Rgph
{
	class RenderGraph;
}

class Camera;

class PointLight
{
public:
	PointLight(Graphics& gfx, DirectX::XMFLOAT3 pos = { 10.0f,9.0f,2.5f }, float radius = 0.5f);
	void Update(float dt, DirectX::XMFLOAT3 pos) noexcept;
	void SpawnControlWindow() noexcept;
	void Reset() noexcept;
	void Submit(size_t channels) const noxnd;
	void Bind(Graphics& gfx, DirectX::FXMMATRIX view) const noexcept;
	void LinkTechniques(Rgph::RenderGraph&);
	std::shared_ptr<Camera> ShareCamera() const noexcept;
private:
	// 和 Light.hlsli 里的 PointLightCBuf 逐项对齐。pos 上传前变到观察空间，对应 viewLightPos。
	struct PointLightCBuf
	{
		// 观察空间位置。对应着色器里的 viewLightPos。
		alignas(16) DirectX::XMFLOAT3 pos;
		// 环境光。
		alignas(16) DirectX::XMFLOAT3 ambient;
		// 光的颜色。
		alignas(16) DirectX::XMFLOAT3 diffuseColor;
		// 强度。
		float diffuseIntensity;
		// 距离衰减的常数项、一次项、二次项。
		float attConst;
		float attLin;
		float attQuad;
	};
private:
	PointLightCBuf home;
	PointLightCBuf cbData;
	mutable SolidSphere mesh;
	mutable Bind::PixelConstantBuffer<PointLightCBuf> cbuf;
	std::shared_ptr<Camera> pCamera;
};