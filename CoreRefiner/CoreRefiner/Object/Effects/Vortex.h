#pragma once
#include "EffectBase.h"
#include "Drawable.h"
#include "Plane.h"
#include "Flame_Shape.h"
#include "BindableCommon.h"
#include "Channels.h"
#include "RenderGraph.h"
#include "GraphicsThrowMacros.h"

#include <algorithm>
#include <cstring>
#include <memory>

namespace Bind
{
	// 顶点着色器这一帧要的中心和蓄力进度。
	class VortexStateCbuf : public Bindable
	{
	public:
		explicit VortexStateCbuf(Graphics& gfx)
		{
			INFOMAN(gfx);
			D3D11_BUFFER_DESC bd = {};
			bd.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
			bd.Usage = D3D11_USAGE_DYNAMIC;
			bd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
			bd.ByteWidth = sizeof(State);
			GFX_THROW_INFO(GetDevice(gfx)->CreateBuffer(&bd, nullptr, &buffer_));
		}

		// center 是漩涡中心。progress 是 0 到 1。count 是颗数。
		void SetState(DirectX::XMFLOAT3 center, float progress, float count) noexcept
		{
			center_ = center;
			progress_ = progress;
			count_ = count;
		}

		void Bind(Graphics& gfx) noxnd override
		{
			INFOMAN_NOHR(gfx);
			State state{};
			state.center = center_;
			state.progress = progress_;
			state.count = count_;

			D3D11_MAPPED_SUBRESOURCE mapped{};
			GFX_THROW_INFO_ONLY(GetContext(gfx)->Map(buffer_.Get(), 0u, D3D11_MAP_WRITE_DISCARD, 0u, &mapped));
			std::memcpy(mapped.pData, &state, sizeof(State));
			GetContext(gfx)->Unmap(buffer_.Get(), 0u);
			GFX_THROW_INFO_ONLY(GetContext(gfx)->VSSetConstantBuffers(kSlot_, 1u, buffer_.GetAddressOf()));
		}

	private:
		// 和 VortexState 逐项对齐。
		struct State
		{
			DirectX::XMFLOAT3 center{};
			float progress{ 0.0f };
			float count{ 0.0f };
			float pad[3]{};
		};
		static_assert(sizeof(State) == 32u);

		// 顶点着色器的 b1。b0 是变换。
		static constexpr UINT kSlot_{ 1u };
		DirectX::XMFLOAT3 center_{ 0.0f, 0.0f, 0.0f };
		float progress_{ 0.0f };
		float count_{ 0.0f };
		Microsoft::WRL::ComPtr<ID3D11Buffer> buffer_;
	};
}

// 漩涡粒子。面片朝向镜头，位置由着色器按进度收向中心。
class VortexParticles : public Drawable
{
public:
	explicit VortexParticles(Graphics& gfx)
	{
		using namespace Bind;
		auto model = Plane::Make2D(1, 1);
		const std::string geometryTag = "$vortex.particles";
		pVertices = VertexBuffer::Resolve(gfx, geometryTag, model.vertices);
		pIndices = IndexBuffer::Resolve(gfx, geometryTag, model.indices);
		pTopology = Topology::Resolve(gfx, D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

		auto vs = VertexShader::Resolve(gfx, "Vortex_VS.cso");
		state_ = std::make_shared<VortexStateCbuf>(gfx);

		Technique shade("Shade", Chan::main);
		{
			Step only("lambertianTrans");
			only.AddBindable(InputLayout::Resolve(gfx, model.vertices.GetLayout(), *vs));
			only.AddBindable(vs);
			only.AddBindable(PixelShader::Resolve(gfx, "Vortex_PS.cso"));
			only.AddBindable(Rasterizer::Resolve(gfx, true));
			only.AddBindable(Blender::Resolve(gfx, true));
			only.AddBindable(std::make_shared<TransformCbuf>(gfx));
			only.AddBindable(state_);
			shade.AddStep(std::move(only));
		}
		AddTechnique(std::move(shade));
		SetPosition({ 0.0f, 0.0f, 0.0f });
		SetRotationRad(0.0f, 0.0f, 0.0f);
		SetScale({ 1.0f, 1.0f, 1.0f });
	}

	DirectX::XMMATRIX GetTransformXM() const noexcept override
	{
		return trans.GetTransformXM();
	}

	// center、progress 交给着色器。颗数用 kCount_。
	void SetState(DirectX::XMFLOAT3 center, float progress) noexcept
	{
		if (state_ != nullptr)
		{
			state_->SetState(center, progress, static_cast<float>(kCount_));
		}
	}

	bool IsInstanced() const noexcept override { return true; }
	UINT GetInstanceCount() const noexcept override { return kCount_; }

private:
	// 一次画出的颗数。
	static constexpr UINT kCount_{ 1024u };
	std::shared_ptr<Bind::VortexStateCbuf> state_;
};

// 太阳特效 1。几条旋臂从四周收向中心，中心是逐渐变大的白火焰。播完由 IsFinished 告诉调用方。
class Vortex : public EffectBase
{
public:
	Vortex(Graphics& gfx, Rgph::RenderGraph& rg)
		:
		EffectBase(effect_Vortex)
	{
		particles_ = std::make_unique<VortexParticles>(gfx);
		particles_->LinkTechniques(rg);
		flame_ = std::make_unique<Flame_Shape>(gfx);
		flame_->LinkTechniques(rg);
		// 外侧和内侧都是白的。停着时火舌朝上。
		flame_->SetBodyColor({ 1.0f, 1.0f, 1.0f, 0.75f });
		flame_->SetCoreColor({ 1.0f, 1.0f, 1.0f, 1.0f });
		flame_->SetMotion(center_, { 0.0f, 0.0f, 0.0f });
		flame_->SetSize(kFlame0_);
	}

	// 不从这里开始。调用方用 Play。
	void SpawnAt(XMFLOAT3 pos, bool flip) override
	{
		(void)pos;
		(void)flip;
	}

	// pos 是漩涡中心。从头播放这一次蓄力。
	void Play(XMFLOAT3 pos)
	{
		center_ = pos;
		SetPosition(center_);
		age_ = 0.0f;
		finished_ = false;
		playing_ = true;
		Push_();
	}

	// 为真时这一次还在收。
	bool IsPlaying() const noexcept { return playing_; }
	// 为真时这一次已经收完。下一次 Play 会清掉。
	bool IsFinished() const noexcept { return finished_; }

	// 取出时清掉上一轮。
	void OnEnable(void) override
	{
		playing_ = false;
		finished_ = false;
		age_ = 0.0f;
	}

	void OnCollide(CharacterBase* other) override
	{
		(void)other;
	}

	void Update(float dt) override
	{
		if (playing_)
		{
			age_ += dt;
			if (age_ >= kSeconds_)
			{
				age_ = kSeconds_;
				playing_ = false;
				finished_ = true;
				RequestDisable();
			}
			Push_();
		}
		ObjectBase::Update(dt);
	}

	void Submit(void) override
	{
		if (playing_ || finished_)
		{
			if (particles_ != nullptr)
			{
				particles_->Submit(Chan::main);
			}
			if (flame_ != nullptr)
			{
				flame_->Submit(Chan::main);
			}
		}
		ObjectBase::Submit();
	}

private:
	// 把当前进度写给旋臂，并把中心火焰放大到这一帧的尺寸。
	void Push_() noexcept
	{
		const float progress = std::clamp(age_ / kSeconds_, 0.0f, 1.0f);
		const float flameSize = kFlame0_ + (kFlame1_ - kFlame0_) * progress;
		if (particles_ != nullptr)
		{
			particles_->SetState(center_, progress);
		}
		if (flame_ != nullptr)
		{
			flame_->SetMotion(center_, { 0.0f, 0.0f, 0.0f });
			flame_->SetSize(flameSize);
		}
	}

	std::unique_ptr<VortexParticles> particles_;
	// 中心的白火焰。尺寸随蓄力变大。
	std::unique_ptr<Flame_Shape> flame_;
	// 这一次的中心。
	XMFLOAT3 center_{ 0.0f, 0.0f, 0.0f };
	// 已经播放的秒数。
	float age_{ 0.0f };
	// 为真时还在收。
	bool playing_{ false };
	// 为真时已经收完。
	bool finished_{ false };
	// 一次蓄力的秒数。
	static constexpr float kSeconds_{ 1.0f };
	// 中心火焰开始和结束时的尺度。火舌的高低粗细都乘它。
	static constexpr float kFlame0_{ 0.01f };
	static constexpr float kFlame1_{ 0.6f };
};
