#pragma once
#include "Bindable.h"
#include "DepthStencil.h"

class Surface;

namespace Bind
{
	class OutputOnlyDepthStencil;
	class OutputOnlyRenderTarget;

	class CubeTexture : public Bindable
	{
	public:
		CubeTexture(Graphics& gfx, const std::string& path, UINT slot = 0);

		void Bind(Graphics& gfx) noxnd override;
		void SetSlot(UINT s) noexcept { slot = s; }

		static std::shared_ptr<CubeTexture> Resolve(Graphics& gfx, const std::string& path, UINT slot = 0);
		static std::string GenerateUID(const std::string& path, UINT slot = 0);
		std::string GetUID() const noexcept override;

	private:
		unsigned int slot;
	protected:
		std::string path;
		Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> pTextureView;
	};


	class CubeTargetTexture : public Bindable
	{
	public:
		CubeTargetTexture(Graphics& gfx, UINT width, UINT height, UINT slot = 0, DXGI_FORMAT format = DXGI_FORMAT::DXGI_FORMAT_B8G8R8A8_UNORM);
		void Bind(Graphics& gfx) noxnd override;
		std::shared_ptr<OutputOnlyRenderTarget> GetRenderTarget(size_t index) const;
	private:
		unsigned int slot;
	protected:
		Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> pTextureView;
		std::vector<std::shared_ptr<OutputOnlyRenderTarget>> renderTargets;
	};

	class DepthCubeTexture : public Bindable
	{
	public:
		DepthCubeTexture(Graphics& gfx, UINT size, UINT slot = 0);
		void Bind(Graphics& gfx) noxnd override;
		std::shared_ptr<OutputOnlyDepthStencil> GetDepthBuffer(size_t index) const;
	private:
		unsigned int slot;
	protected:
		Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> pTextureView;
		std::vector<std::shared_ptr<OutputOnlyDepthStencil>> depthBuffers;
	};


	class DepthCubeTextureArray : public Bindable
	{
	public:
		DepthCubeTextureArray(Graphics& gfx, UINT size, UINT cubeCount, UINT slot = 5u);
		void Bind(Graphics& gfx) noxnd override;
		std::shared_ptr<OutputOnlyDepthStencil> GetDepthBuffer(UINT cube, UINT face) const;
	private:
		unsigned int slot;
		UINT cubeCount_;
		Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> pTextureView;
		std::vector<std::shared_ptr<OutputOnlyDepthStencil>> depthBuffers;
	};
}