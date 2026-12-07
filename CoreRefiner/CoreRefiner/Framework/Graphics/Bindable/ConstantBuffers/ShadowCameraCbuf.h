#pragma once
#include "Bindable.h"
#include "ConstantBuffers.h"

class Camera;

namespace Bind
{
	class ShadowCameraCbuf : public Bindable
	{
	protected:
		struct Transform
		{
			DirectX::XMMATRIX ViewProj;
		};
	public:
		// slot 是顶点寄存器。默认 b5，和 VShadow.hlsli 的旧阴影矩阵一致。
		// 步骤 23 起主绘制 pass 不再绑定。步骤 26 删除这个类。
		ShadowCameraCbuf(Graphics& gfx, UINT slot = 5u);
		void Bind(Graphics& gfx) noxnd override;
		void Update(Graphics& gfx);
		void SetCamera(const Camera* pCamera) noexcept;
	private:
		std::unique_ptr<VertexConstantBuffer<Transform>> pVcbuf;
		const Camera* pCamera = nullptr;
	};
}