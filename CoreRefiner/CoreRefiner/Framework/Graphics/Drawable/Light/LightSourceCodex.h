#pragma once
#include "Light/DirectionalLight.h"
#include "Light/PointLights.h"

// 光源登记处。只留平行光和点光源这两份，事情都在各自的类上。
class LightSourceCodex
{
public:
	// --- 通用 ---

	static LightSourceCodex& Get() noexcept;
	~LightSourceCodex();

	LightSourceCodex(const LightSourceCodex&) = delete;
	LightSourceCodex& operator=(const LightSourceCodex&) = delete;

	// 绑定所有光源
	void BindLightSources(Graphics& gfx, DirectX::FXMMATRIX view) const noexcept;

	// 重置光源内容
	void Reset() noexcept;

	// 调试窗口。先选类型，再画对应的灯。
	void SpawnControlWindow() noexcept;

	// --- 平行光 ---

	// 全程序这一盏平行光。
	DirectionalLight& Directional() noexcept
	{
		return directional_;
	}
	const DirectionalLight& Directional() const noexcept
	{
		return directional_;
	}

	// --- 点光 ---

	// 全部点光源。
	PointLights& Points() noexcept
	{
		return points_;
	}
	const PointLights& Points() const noexcept
	{
		return points_;
	}

private:
	LightSourceCodex() = default;

	// --- 通用 ---

	// 0 是平行光，1 是点光。
	int controlKind_{ 0 };

	// --- 平行光 ---

	DirectionalLight directional_{};

	// --- 点光 ---

	PointLights points_{};
};
