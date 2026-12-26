#pragma once
#include "EnvironmentBase.h"
#include "RenderGraph.h"
#include "Cube.h"
#include "BindableCommon.h"
#include "Channels.h"
#include "VisualComponent.h"
#include "BoxColliderComponent.h"

// 场地自己的半透明方块。尺寸在构造时烤进网格，只给 Field 用。
class Field_Shape : public Drawable
{
public:
	// size 是方块三边的世界尺寸。
	Field_Shape(Graphics& gfx, DirectX::XMFLOAT3 size)
	{
		using namespace Bind;
		namespace dx = DirectX;

		auto model = Cube::Make();
		model.Transform(dx::XMMatrixScaling(size.x, size.y, size.z));
		// 单位立方体从 -0.5 到 0.5，尺寸烤进网格后，本地盒是半边长。外形缩放保持 1，世界盒只跟位置和朝向走。
		SetLocalBounds(
			{ -size.x * 0.5f, -size.y * 0.5f, -size.z * 0.5f },
			{ size.x * 0.5f, size.y * 0.5f, size.z * 0.5f });
		const auto geometryTag = "$cube." + std::to_string(size.x);
		pVertices = VertexBuffer::Resolve(gfx, geometryTag, model.vertices);
		pIndices = IndexBuffer::Resolve(gfx, geometryTag, model.indices);
		pTopology = Topology::Resolve(gfx, D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

		{
			Technique shade("Shade", Chan::main);
			Step only("lambertianTrans");

			// 受光并采样平行光阴影。顶点要交出世界坐标。半透明和混合方式不变。
			auto pvs = VertexShader::Resolve(gfx, "SolidLit_VS.cso");
			only.AddBindable(InputLayout::Resolve(gfx, model.vertices.GetLayout(), *pvs));
			only.AddBindable(std::move(pvs));
			only.AddBindable(PixelShader::Resolve(gfx, "SolidTransLitShadow_PS.cso"));

			// 像素 b0。48 字节。颜色、透明度、高光颜色、权重和光泽都交给半透明着色器。
			struct PSColorConstant
			{
				// 场地的半透明蓝。
				dx::XMFLOAT4 color = { 0.0f, 0.0f, 0.5f, 0.5f };
				// 高光颜色。
				dx::XMFLOAT3 specularColor = { 1.0f, 1.0f, 1.0f };
				// 高光权重。
				float specularWeight = 0.5f;
				// 光泽。越大亮斑越窄。
				float specularGloss = 16.0f;
				// 补齐到 16 字节，让整份缓冲是 48 字节。
				float padGloss[3]{};
			} colorConst;
			static_assert(sizeof(PSColorConstant) == 48u);
			only.AddBindable(PixelConstantBuffer<PSColorConstant>::Resolve(gfx, colorConst, 0u));
			only.AddBindable(std::make_shared<TransformCbuf>(gfx));
			only.AddBindable(Rasterizer::Resolve(gfx, false));
			only.AddBindable(Blender::Resolve(gfx, true));

			shade.AddStep(std::move(only));
			AddTechnique(std::move(shade));
		}
		{
			// 写入平行光阴影图。只画深度，不采样阴影。
			Technique map{ "DirShadow", Chan::shadow, true };
			Step draw("dirShadow");
			auto pvs = VertexShader::Resolve(gfx, "Shadow_VS.cso");
			draw.AddBindable(InputLayout::Resolve(gfx, model.vertices.GetLayout(), *pvs));
			draw.AddBindable(std::move(pvs));
			draw.AddBindable(NullPixelShader::Resolve(gfx));
			draw.AddBindable(std::make_shared<TransformCbuf>(gfx));
			map.AddStep(std::move(draw));
			AddTechnique(std::move(map));
		}
		{
			// 写入点光源阴影图。只画深度，不采样阴影。
			Technique map{ "PointShadow", Chan::shadow, true };
			Step draw("pointShadow");
			auto pvs = VertexShader::Resolve(gfx, "Shadow_VS.cso");
			draw.AddBindable(InputLayout::Resolve(gfx, model.vertices.GetLayout(), *pvs));
			draw.AddBindable(std::move(pvs));
			draw.AddBindable(NullPixelShader::Resolve(gfx));
			draw.AddBindable(std::make_shared<TransformCbuf>(gfx));
			map.AddStep(std::move(draw));
			AddTechnique(std::move(map));
		}
	}

	// dt 是这一帧的秒数。把网格绕三轴各转一度。
	void Update(float dt)
	{
		(void)dt;
		trans.RotateDegreeToRad(1.0f, 1.0f, 1.0f);
	}

	DirectX::XMMATRIX GetTransformXM() const noexcept override
	{
		return trans.GetTransformXM();
	}
};

class Field : public EnvironmentBase
{
public:
	Field(Graphics& gfx, Rgph::RenderGraph& rg, XMFLOAT3 position, XMFLOAT3 size, bool onCollision, Object_Type_Tag tag = environment_Field)
		:
		EnvironmentBase(tag)
	{
		// parameters init
		SetPosition(position);
		SetSize(size);

		// graphics init — VisualComponent owns the Drawable (mesh baked to size; syncScale=false)
		{
			auto shape = std::make_unique<Field_Shape>(gfx, size);
			shape->LinkTechniques(rg);
			AddComponent<VisualComponent>(std::move(shape), Chan::main | Chan::shadow, false, false);
		}

		// BoxColliderComponent + FromWorldMatrix (do not SetCollisionSize — it would overwrite matrix half)
		DirectX::XMFLOAT3 localHalf{ 0.5f, 0.5f, 0.5f };
		pCollider_ = AddComponent<BoxColliderComponent>(ColliderSyncMode::FromWorldMatrix, localHalf);
		pCollider_->SetEnabled(onCollision);
		pCollider_->LinkDebugWire(gfx, rg, XMFLOAT3(1.0f, 0.0f, 0.0f), "wireFieldBox");
	}
	void OnEnable(void) override {}
	void Update(float dt) override
	{
		ObjectBase::Update(dt);
	}
	void Submit(void) override
	{
		ObjectBase::Submit();
	}
	void OnCollide(CharacterBase* other) override {}
private:
	BoxColliderComponent* pCollider_{ nullptr };
};
