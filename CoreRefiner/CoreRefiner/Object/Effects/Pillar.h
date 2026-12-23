#pragma once
#include "EffectBase.h"
#include "EnemyBase.h"
#include "Cylinder.h"
#include "Drawable.h"
#include "BindableCommon.h"
#include "Channels.h"
#include "RenderGraph.h"

#include <memory>

// 一根白色圆柱。网格高 1、直径 1，粗细和高度由调用方缩放。
// 轴心透、轮廓白，算法和黑球外圈一样。
class PillarBeam : public Drawable
{
public:
	explicit PillarBeam(Graphics& gfx)
	{
		using namespace Bind;

		auto model = Cylinder::Make();
		// 单位圆柱半径 0.5、半高 0.5。粗细和高度由外形缩放写入，世界盒跟着缩放走。
		SetLocalBounds({ -0.5f, -0.5f, -0.5f }, { 0.5f, 0.5f, 0.5f });
		pVertices = VertexBuffer::Resolve(gfx, "$pillar.cylinder", model.vertices);
		pIndices = IndexBuffer::Resolve(gfx, "$pillar.cylinder", model.indices);
		pTopology = Topology::Resolve(gfx, D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

		Technique shade("Shade", Chan::main);
		{
			Step only("lambertianTrans");
			auto vs = VertexShader::Resolve(gfx, "Pillar_VS.cso");
			only.AddBindable(InputLayout::Resolve(gfx, model.vertices.GetLayout(), *vs));
			only.AddBindable(std::move(vs));
			only.AddBindable(PixelShader::Resolve(gfx, "Pillar_PS.cso"));
			only.AddBindable(std::make_shared<TransformCbuf>(gfx));
			only.AddBindable(Rasterizer::Resolve(gfx, false));
			only.AddBindable(Blender::Resolve(gfx, true));
			shade.AddStep(std::move(only));
		}
		AddTechnique(std::move(shade));
		{
			// 写入平行光阴影图。只画深度，不采样阴影。
			Technique map{ "DirShadow", Chan::shadow, true };
			Step draw("dirShadow");
			auto shadowVs = VertexShader::Resolve(gfx, "Shadow_VS.cso");
			draw.AddBindable(InputLayout::Resolve(gfx, model.vertices.GetLayout(), *shadowVs));
			draw.AddBindable(std::move(shadowVs));
			draw.AddBindable(NullPixelShader::Resolve(gfx));
			draw.AddBindable(std::make_shared<TransformCbuf>(gfx));
			map.AddStep(std::move(draw));
			AddTechnique(std::move(map));
		}
		{
			// 写入点光源阴影图。只画深度，不采样阴影。
			Technique map{ "PointShadow", Chan::shadow, true };
			Step draw("pointShadow");
			auto shadowVs = VertexShader::Resolve(gfx, "Shadow_VS.cso");
			draw.AddBindable(InputLayout::Resolve(gfx, model.vertices.GetLayout(), *shadowVs));
			draw.AddBindable(std::move(shadowVs));
			draw.AddBindable(NullPixelShader::Resolve(gfx));
			draw.AddBindable(std::make_shared<TransformCbuf>(gfx));
			map.AddStep(std::move(draw));
			AddTechnique(std::move(map));
		}
	}

	DirectX::XMMATRIX GetTransformXM() const noexcept override
	{
		return trans.GetTransformXM();
	}
};

// 太阳特效 3。一根很长的白光柱，上端留在画面外，下端伸进画面落到头顶，然后收窄直到消失。
// 水平位置跟着这个敌人。不扣血。
class Pillar : public EffectBase
{
public:
	Pillar(Graphics& gfx, Rgph::RenderGraph& rg)
		:
		EffectBase(effect_YangPillar)
	{
		beam_ = std::make_unique<PillarBeam>(gfx);
		beam_->LinkTechniques(rg);
	}

	// 不从这里开始。调用方用 Play。
	void SpawnAt(XMFLOAT3 pos, bool flip) override
	{
		(void)pos;
		(void)flip;
	}

	// enemy 是这一根柱要跟着的敌人。柱底从他头顶上方落下。空的就不播。
	void Play(EnemyBase* enemy)
	{
		if (enemy == nullptr)
		{
			target_ = nullptr;
			playing_ = false;
			RequestDisable();
			return;
		}
		const XMFLOAT3 pos = enemy->GetWorldPosition();
		// 敌人的缩放以中心为原点，半高就是头顶。
		Play({ pos.x, pos.y + enemy->GetSize().y * 0.5f, pos.z });
		target_ = enemy;
	}

	// head 是柱底要落到的世界坐标。不跟着敌人，预览用这个。
	void Play(XMFLOAT3 head)
	{
		target_ = nullptr;
		anchor_ = head;
		age_ = 0.0f;
		landed_ = false;
		playing_ = true;
		SetPosition(anchor_);
		Place_();
	}

	// 为真时这根柱还在落下或收窄。
	bool IsPlaying() const noexcept { return playing_; }
	// 为真时柱底已经落到头顶。收窄期间仍为真，下一轮 Play 清掉。
	bool HasLanded() const noexcept { return landed_; }

	// 取出时清掉上一轮的敌人和落地状态。
	void OnEnable(void) override
	{
		playing_ = false;
		landed_ = false;
		age_ = 0.0f;
		target_ = nullptr;
	}

	// 这根柱不挡碰撞。
	void OnCollide(CharacterBase* other) override
	{
		(void)other;
	}

	// 跟着敌人的水平位置下落。落到头顶后变细，细完关掉。
	void Update(float dt) override
	{
		if (playing_)
		{
			age_ += dt;
			Follow_();
			if (age_ >= kFallSeconds_)
			{
				landed_ = true;
			}
			Place_();
			if (age_ >= kFallSeconds_ + kNarrowSeconds_)
			{
				playing_ = false;
				RequestDisable();
			}
		}
		ObjectBase::Update(dt);
	}

	// 还在播就画出这根柱。主通道着色，阴影通道写入平行光阴影图。
	void Submit(void) override
	{
		if (playing_ && beam_ != nullptr)
		{
			beam_->Submit(Chan::main | Chan::shadow);
		}
		ObjectBase::Submit();
	}

private:
	// 敌人还活着时，只把他当前的 x 和 z 抄过来。y 保持 Play 时的头顶高度。
	void Follow_() noexcept
	{
		if (target_ == nullptr || !target_->IsActive() || target_->GetIsDeath() || target_->GetHpCurrent() <= 0.0f)
		{
			return;
		}
		const XMFLOAT3 pos = target_->GetWorldPosition();
		anchor_.x = pos.x;
		anchor_.z = pos.z;
		SetPosition(anchor_);
	}

	// 按年龄把柱底从头顶上方移到头顶，落地后再把粗细收到 0。
	void Place_() noexcept
	{
		if (beam_ == nullptr)
		{
			return;
		}
		float fall = kFallSeconds_ > 0.0f ? age_ / kFallSeconds_ : 1.0f;
		if (fall > 1.0f)
		{
			fall = 1.0f;
		}
		const float bottom = anchor_.y + kDrop_ * (1.0f - fall);
		float width = kWidth_;
		if (age_ > kFallSeconds_)
		{
			float narrow = kNarrowSeconds_ > 0.0f ? (age_ - kFallSeconds_) / kNarrowSeconds_ : 1.0f;
			if (narrow > 1.0f)
			{
				narrow = 1.0f;
			}
			width = kWidth_ * (1.0f - narrow);
		}
		beam_->SetPosition({ anchor_.x, bottom + kHeight_ * 0.5f, anchor_.z });
		beam_->SetScale({ width, kHeight_, width });
	}

	// 这一根白色圆柱。
	std::unique_ptr<PillarBeam> beam_;
	// 这一根柱跟着的敌人。他关掉或死了，柱就停在最后的水平位置。
	EnemyBase* target_{ nullptr };
	// x、z 是当前跟着的水平位置。y 是 Play 时记下的头顶高度，之后不改。
	XMFLOAT3 anchor_{ 0.0f, 0.0f, 0.0f };
	// 从 Play 起算的秒数。
	float age_{ 0.0f };
	// 为真时这根柱还在落下或收窄。
	bool playing_{ false };
	// 为真时柱底已经落到头顶。
	bool landed_{ false };
	// 光柱长度。落地后上端仍在画面外。柱心在柱底往上半长的地方。
	static constexpr float kHeight_{ 200.0f };
	// 刚出现时，柱底比落点高出的距离。下端从画面外伸进来。
	static constexpr float kDrop_{ 80.0f };
	// 落下时的直径。盖住边长 2 的敌人。收窄时从这里收到 0。
	static constexpr float kWidth_{ 2.5f };
	// 从上方落到头顶用的秒数。
	static constexpr float kFallSeconds_{ 0.35f };
	// 落地后收到消失用的秒数。
	static constexpr float kNarrowSeconds_{ 0.25f };
};
