#pragma once
#include "EffectBase.h"
#include "Canvas3D.h"
#include "CanvasTexture.h"
#include "Drawable.h"
#include "Plane.h"
#include "BindableCommon.h"
#include "Channels.h"
#include "RenderGraph.h"
#include "GraphicsThrowMacros.h"

#include <algorithm>
#include <cmath>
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

		// 顶点着色器的 b11。b0 是变换。
		static constexpr UINT kSlot_{ 11u };
		DirectX::XMFLOAT3 center_{ 0.0f, 0.0f, 0.0f };
		float progress_{ 0.0f };
		float count_{ 0.0f };
		Microsoft::WRL::ComPtr<ID3D11Buffer> buffer_;
	};
}

// 漩涡粒子。面片朝向镜头，位置由着色器按进度收向中心。
class VortexParticles : public Canvas3D
{
public:
	explicit VortexParticles(Graphics& gfx)
		:
		Canvas3D(gfx, kMaskSize_, kMaskSize_)
	{
		using namespace Bind;

		// 丢掉基类的默认通道。形状用这张共用的圆，透明度从圆心淡到边上。
		techniques.clear();
		ApplyForm(Canvas::Ellipse);
		PaintFalloff_();

		auto model = Plane::Make2D(1, 1);
		const std::string geometryTag = "$vortex.particles";
		pVertices = VertexBuffer::Resolve(gfx, geometryTag, model.vertices);
		pIndices = IndexBuffer::Resolve(gfx, geometryTag, model.indices);
		pTopology = Topology::Resolve(gfx, D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

		auto vs = VertexShader::Resolve(gfx, "Vortex_VS.cso");
		state_ = std::make_shared<VortexStateCbuf>(gfx);
		// 颜色和阴影共用这张圆。透明角两边都丢掉。
		auto canvas = std::make_shared<CanvasTexture>(gfx);
		auto sampler = Sampler::Resolve(gfx, Sampler::Type::Point, Sampler::Address::Clamp);

		Technique shade("Shade", Chan::main);
		{
			Step only("lambertianTrans");
			only.AddBindable(canvas);
			only.AddBindable(sampler);
			only.AddBindable(InputLayout::Resolve(gfx, model.vertices.GetLayout(), *vs));
			only.AddBindable(vs);
			only.AddBindable(PixelShader::Resolve(gfx, "Vortex_PS.cso"));
			only.AddBindable(Rasterizer::Resolve(gfx, true));
			only.AddBindable(Blender::Resolve(gfx, Blender::Mode::Additive));
			only.AddBindable(std::make_shared<TransformCbuf>(gfx));
			only.AddBindable(state_);
			shade.AddStep(std::move(only));
		}
		AddTechnique(std::move(shade));
		{
			// 写入平行光阴影图。粒子位置由漩涡顶点着色器算，深度和看见的粒子对齐。不采样阴影。
			Technique map{ "DirShadow", Chan::shadow, true };
			Step draw("dirShadow");
			auto shadowVs = VertexShader::Resolve(gfx, "Vortex_VS.cso");
			draw.AddBindable(canvas);
			draw.AddBindable(sampler);
			draw.AddBindable(InputLayout::Resolve(gfx, model.vertices.GetLayout(), *shadowVs));
			draw.AddBindable(std::move(shadowVs));
			draw.AddBindable(std::make_shared<TransformCbuf>(gfx));
			draw.AddBindable(state_);
			// 圆外和淡到几乎没有的像素不写深度。和颜色通道用同一张遮罩。
			draw.AddBindable(PixelShader::Resolve(gfx, "ShadowClipTex_PS.cso"));
			// 这一次绘制双面写入。pass 会在下一个物体前绑回带偏移的光栅。
			draw.AddBindable(Rasterizer::Resolve(gfx, true));
			map.AddStep(std::move(draw));
			AddTechnique(std::move(map));
		}
		{
			// 写入点光源阴影图。粒子位置由漩涡顶点着色器算，深度和看见的粒子对齐。不采样阴影。
			Technique map{ "PointShadow", Chan::shadow, true };
			Step draw("pointShadow");
			auto shadowVs = VertexShader::Resolve(gfx, "Vortex_VS.cso");
			draw.AddBindable(canvas);
			draw.AddBindable(sampler);
			draw.AddBindable(InputLayout::Resolve(gfx, model.vertices.GetLayout(), *shadowVs));
			draw.AddBindable(std::move(shadowVs));
			draw.AddBindable(std::make_shared<TransformCbuf>(gfx));
			draw.AddBindable(state_);
			// 圆外和淡到几乎没有的像素不写深度。和颜色通道用同一张遮罩。
			draw.AddBindable(PixelShader::Resolve(gfx, "ShadowClipTex_PS.cso"));
			// 这一次绘制双面写入。pass 会在下一个物体前绑回带偏移的光栅。
			draw.AddBindable(Rasterizer::Resolve(gfx, true));
			map.AddStep(std::move(draw));
			AddTechnique(std::move(map));
		}
		SetPosition({ 0.0f, 0.0f, 0.0f });
		SetRotationRad(0.0f, 0.0f, 0.0f);
		SetScale({ 1.0f, 1.0f, 1.0f });
		// 还没写入中心时，先按原点写出能盖住整团的盒子。
		RefreshBounds_({ 0.0f, 0.0f, 0.0f });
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
		// 中心变了，盒子跟着中心走。进度只把粒子收向中心，盒子仍按最外圈算。
		RefreshBounds_(center);
	}

	bool IsInstanced() const noexcept override { return true; }
	UINT GetInstanceCount() const noexcept override { return kCount_; }

private:
	// center 是漩涡中心。外形变换是单位，本地盒就是世界盒。
	void RefreshBounds_(DirectX::XMFLOAT3 center) noexcept
	{
		// 水平 10 盖住外径 8、散开和单颗大小。竖直 5 盖住倾角带来的高低。
		constexpr float kBoundXZ_ = 10.0f;
		constexpr float kBoundY_ = 5.0f;
		SetLocalBounds(
			{ center.x - kBoundXZ_, center.y - kBoundY_, center.z - kBoundXZ_ },
			{ center.x + kBoundXZ_, center.y + kBoundY_, center.z + kBoundXZ_ });
	}

	// 一次画出的颗数。
	static constexpr UINT kCount_{ 1024u };
	// 整团共用的圆遮罩边长。
	static constexpr unsigned kMaskSize_{ 32u };

	// 圆外保持全透。圆内从圆心的不透明淡到边上。
	void PaintFalloff_() noexcept
	{
		const unsigned width = GetCanvasWidth();
		const unsigned height = GetCanvasHeight();
		const float cx = (static_cast<float>(width) - 1.0f) * 0.5f;
		const float cy = (static_cast<float>(height) - 1.0f) * 0.5f;
		const float rx = static_cast<float>(width) * 0.5f;
		const float ry = static_cast<float>(height) * 0.5f;
		for (unsigned y = 0u; y < height; ++y)
		{
			for (unsigned x = 0u; x < width; ++x)
			{
				if (GetPixel(x, y).GetA() == 0u)
				{
					continue;
				}
				const float nx = (static_cast<float>(x) + 0.5f - cx) / rx;
				const float ny = (static_cast<float>(y) + 0.5f - cy) / ry;
				float falloff = 1.0f - sqrtf(nx * nx + ny * ny);
				if (falloff < 0.0f)
				{
					falloff = 0.0f;
				}
				const auto alpha = static_cast<unsigned char>(falloff * 255.0f);
				PutPixel(x, y, Color(255u, 255u, 255u, alpha));
			}
		}
	}
	std::shared_ptr<Bind::VortexStateCbuf> state_;
};

// 太阳特效 1。几条旋臂从四周收向中心。中心的白火焰由太阳带着，不在这里。播完由 IsFinished 告诉调用方。
class Vortex : public EffectBase
{
public:
	Vortex(Graphics& gfx, Rgph::RenderGraph& rg)
		:
		EffectBase(effect_Vortex)
	{
		particles_ = std::make_unique<VortexParticles>(gfx);
		particles_->LinkTechniques(rg);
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
	// 蓄力进度。0 刚开始，1 已经收完。太阳用它放大中心火焰。
	float Progress() const noexcept
	{
		return std::clamp(age_ / kSeconds_, 0.0f, 1.0f);
	}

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

	// 播放中或刚收完时画出旋臂。主通道着色，阴影通道写入平行光阴影图。
	void Submit(void) override
	{
		if ((playing_ || finished_) && particles_ != nullptr)
		{
			particles_->Submit(Chan::main | Chan::shadow);
		}
		ObjectBase::Submit();
	}

private:
	// 把当前进度写给旋臂。
	void Push_() noexcept
	{
		if (particles_ != nullptr)
		{
			particles_->SetState(center_, Progress());
		}
	}

	std::unique_ptr<VortexParticles> particles_;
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
};
