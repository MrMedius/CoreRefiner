#pragma once
#include "ConstantBuffers.h"
#include "Drawable.h"
#include <DirectXMath.h>

namespace Bind
{
	class TransformCbuf : public CloningBindable
	{
	protected:
		struct Transforms
		{
			DirectX::XMMATRIX model;
			DirectX::XMMATRIX modelView;
			DirectX::XMMATRIX modelViewProj;
			// 镜头右轴。特效用来把面片转向镜头。
			DirectX::XMFLOAT3 camRight{};
			float pad0{ 0.0f };
			// 镜头上轴。和右轴一起求出视线。
			DirectX::XMFLOAT3 camUp{};
			float pad1{ 0.0f };
		};
		// 三块矩阵再加右轴、上轴。和 Transform.hlsli 的字节数一致。
		static_assert(sizeof(Transforms) == 224u);
	public:
		// slot 是顶点寄存器。默认 b0，和 Transform.hlsli 一致。
		TransformCbuf(Graphics& gfx, UINT slot = 0u);
		void Bind(Graphics& gfx) noxnd override;
		void InitializeParentReference(const Drawable& parent) noexcept override;
		std::unique_ptr<CloningBindable> Clone() const noexcept override;
	protected:
		void UpdateBindImpl(Graphics& gfx, const Transforms& tf) noxnd;
		Transforms GetTransforms(Graphics& gfx) noxnd;
	private:
		static std::unique_ptr<VertexConstantBuffer<Transforms>> pVcbuf;
		const Drawable* pParent = nullptr;
	};
}