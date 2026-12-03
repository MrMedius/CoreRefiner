#include "TransformCbuf.h"

namespace Bind
{
	TransformCbuf::TransformCbuf(Graphics& gfx, UINT slot)
	{
		if (!pVcbuf)
		{
			pVcbuf = std::make_unique<VertexConstantBuffer<Transforms>>(gfx, slot);
		}
	}

	void TransformCbuf::Bind(Graphics& gfx) noxnd
	{
		INFOMAN_NOHR(gfx);
		GFX_THROW_INFO_ONLY(UpdateBindImpl(gfx, GetTransforms(gfx)));
	}

	void TransformCbuf::InitializeParentReference(const Drawable& parent) noexcept
	{
		pParent = &parent;
	}

	std::unique_ptr<CloningBindable> TransformCbuf::Clone() const noexcept
	{
		return std::make_unique<TransformCbuf>(*this);
	}

	void TransformCbuf::UpdateBindImpl(Graphics& gfx, const Transforms& tf) noxnd
	{
		assert(pParent != nullptr);
		pVcbuf->Update(gfx, tf);
		pVcbuf->Bind(gfx);
	}

	TransformCbuf::Transforms TransformCbuf::GetTransforms(Graphics& gfx) noxnd
	{
		assert(pParent != nullptr);
		const auto model = pParent->GetTransformXM();
		const auto view = gfx.GetCamera();
		const auto modelView = model * view;
		Transforms tf{};
		tf.model = DirectX::XMMatrixTranspose(model);
		tf.modelView = DirectX::XMMatrixTranspose(modelView);
		tf.modelViewProj = DirectX::XMMatrixTranspose(modelView * gfx.GetProjection());
		// 视图矩阵的列是镜头的右和上。特效用这块缓冲，不用各自再传。
		DirectX::XMFLOAT4X4 stored{};
		DirectX::XMStoreFloat4x4(&stored, view);
		DirectX::XMStoreFloat3(
			&tf.camRight,
			DirectX::XMVector3Normalize(DirectX::XMVectorSet(stored._11, stored._21, stored._31, 0.0f)));
		DirectX::XMStoreFloat3(
			&tf.camUp,
			DirectX::XMVector3Normalize(DirectX::XMVectorSet(stored._12, stored._22, stored._32, 0.0f)));
		return tf;
	}

	std::unique_ptr<VertexConstantBuffer<TransformCbuf::Transforms>> TransformCbuf::pVcbuf;
}