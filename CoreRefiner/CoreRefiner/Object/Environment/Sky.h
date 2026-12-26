#pragma once
#include "EnvironmentBase.h"
#include "RenderGraph.h"
#include "Sphere.h"
#include "BindableCommon.h"
#include "Channels.h"
#include "VisualComponent.h"
#include "ConstantBuffers.h"
#include "TimeCbuf_PS.h"

#include <random>
#include <string>

// 把观察投影写进顶点 b0。天空不使用物体变换。
class SkyViewProjCbuf : public Bind::Bindable
{
public:
	explicit SkyViewProjCbuf(Graphics& gfx)
		:
		buf_(gfx, 0u)
	{}

	void Bind(Graphics& gfx) noxnd override
	{
		ViewProj data{};
		data.viewProj = DirectX::XMMatrixTranspose(gfx.GetCamera() * gfx.GetProjection());
		buf_.Update(gfx, data);
		buf_.Bind(gfx);
	}

private:
	// 和 SkyDirection_VS 的 b0 一样，只有一块视图投影。
	struct ViewProj
	{
		DirectX::XMMATRIX viewProj;
	};
	static_assert(sizeof(ViewProj) == 64u);

	Bind::VertexConstantBuffer<ViewProj> buf_;
};

// 战斗天空的球。顶点只提供方向。不写阴影，不碰撞。不写本地盒，剔除时照常绘制。
class Sky_Shape : public Drawable
{
public:
	// shaderName 是三张天空像素着色器里的一张。
	Sky_Shape(Graphics& gfx, const std::string& shaderName)
	{
		using namespace Bind;

		auto model = Sphere::Make();
		// 镜头在球里面。单位球盒子会被视锥判成在外面。清掉本地盒，查询失败后继续画。
		ClearLocalBounds();
		pVertices = VertexBuffer::Resolve(gfx, "$skySphere", model.vertices);
		pIndices = IndexBuffer::Resolve(gfx, "$skySphere", model.indices);
		pTopology = Topology::Resolve(gfx, D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

		Technique shade("Shade", Chan::main);
		{
			Step only("skybox");
			auto vs = VertexShader::Resolve(gfx, "SkyDirection_VS.cso");
			only.AddBindable(InputLayout::Resolve(gfx, model.vertices.GetLayout(), *vs));
			only.AddBindable(std::move(vs));
			only.AddBindable(PixelShader::Resolve(gfx, shaderName));
			// 三张天空着色器都读累计时间。
			only.AddBindable(std::make_shared<TimeCbuf_PS>(gfx));
			only.AddBindable(std::make_shared<SkyViewProjCbuf>(gfx));
			// 镜头在球里面。两面都画，才不会被背面剔掉。
			only.AddBindable(Rasterizer::Resolve(gfx, true));
			shade.AddStep(std::move(only));
		}
		AddTechnique(std::move(shade));
	}

	DirectX::XMMATRIX GetTransformXM() const noexcept override
	{
		// 天空不跟物体走。方向由观察投影决定，所以这里保持单位变换。
		return DirectX::XMMatrixIdentity();
	}
};

// 战斗里的一块天空。进入准备时随机选一张着色器。
class Sky : public EnvironmentBase
{
public:
	Sky(Graphics& gfx, Rgph::RenderGraph& rg, Object_Type_Tag tag = environment_Sky)
		:
		EnvironmentBase(tag)
	{
		static const char* kShaders[3] = {
			"SkyStarSea_PS.cso",
			"SkyGalaxy_PS.cso",
			"SkyCluster_PS.cso",
		};
		std::mt19937 rng{ std::random_device{}() };
		std::uniform_int_distribution<int> pick(0, 2);
		auto shape = std::make_unique<Sky_Shape>(gfx, kShaders[pick(rng)]);
		shape->LinkTechniques(rg);
		// 只画到天空步骤。不写阴影。
		AddComponent<VisualComponent>(std::move(shape), Chan::main, false, false);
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

	void OnCollide(CharacterBase* other) override
	{
		(void)other;
	}
};
