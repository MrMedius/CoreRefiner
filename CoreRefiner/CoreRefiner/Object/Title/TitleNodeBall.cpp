#include "TitleNodeBall.h"

#include "BindableCommon.h"
#include "Canvas3D.h"
#include "CanvasTexture.h"
#include "Channels.h"
#include "Drawable.h"
#include "IconAtlas.h"
#include "Plane.h"
#include "Sphere.h"
#include "VisualComponent.h"
#include "Title/TitleNodeRecipe.h"
#include "Title/TitleRefineFlash.h"
#include "Title/TitleShell.h"
#include "ObjectCodex.h"
#include "Framework/Helpers/Mathematics/Math.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <memory>
#include <random>

// 单位球。世界半径由缩放决定。只进 lambertianTrans。不写阴影。
class TitleNodeBall::Glass : public Drawable
{
public:
	// 左右轮廓色。和 TitleNodeGlass_PS 的 b11 对齐，共 32 字节。w 不用。
	struct Colors
	{
		DirectX::XMFLOAT4 left{ 1.0f, 1.0f, 1.0f, 1.0f };
		DirectX::XMFLOAT4 right{ 1.0f, 1.0f, 1.0f, 1.0f };
	};

	explicit Glass(Graphics& gfx)
	{
		using namespace Bind;

		auto model = Sphere::Make();
		// 单位球半径 1。世界半径由物体缩放写入，世界盒跟着缩放和自转走。
		SetLocalBounds({ -1.0f, -1.0f, -1.0f }, { 1.0f, 1.0f, 1.0f });
		pVertices = VertexBuffer::Resolve(gfx, "$titleNodeGlass", model.vertices);
		pIndices = IndexBuffer::Resolve(gfx, "$titleNodeGlass", model.indices);
		pTopology = Topology::Resolve(gfx, D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

		Technique shade("Shade", Chan::main);
		{
			Step only("lambertianTrans");
			auto vs = VertexShader::Resolve(gfx, "TitleNodeGlass_VS.cso");
			only.AddBindable(InputLayout::Resolve(gfx, model.vertices.GetLayout(), *vs));
			only.AddBindable(std::move(vs));
			only.AddBindable(PixelShader::Resolve(gfx, "TitleNodeGlass_PS.cso"));
			only.AddBindable(std::make_shared<ColorCbuf>(gfx, this));
			only.AddBindable(std::make_shared<TransformCbuf>(gfx));
			// 背面剔除。镜头在球外，看得到朝外的那一面。
			only.AddBindable(Rasterizer::Resolve(gfx, false));
			only.AddBindable(Blender::Resolve(gfx, true));
			shade.AddStep(std::move(only));
		}
		AddTechnique(std::move(shade));
	}

	DirectX::XMMATRIX GetTransformXM() const noexcept override
	{
		return trans.GetTransformXM();
	}

	void SetColors(DirectX::XMFLOAT4 left, DirectX::XMFLOAT4 right) noexcept
	{
		colors_.left = left;
		colors_.right = right;
	}

	const Colors& GetColors() const noexcept
	{
		return colors_;
	}

private:
	// 每只球自己的 b11。绘制时写下当前左右颜色。
	class ColorCbuf : public Bind::Bindable
	{
	public:
		ColorCbuf(Graphics& gfx, const Glass* owner)
			:
			owner_(owner),
			buf_(gfx, Colors{}, 11u)
		{}

		void Bind(Graphics& gfx) noxnd override
		{
			buf_.Update(gfx, owner_->GetColors());
			buf_.Bind(gfx);
		}

	private:
		const Glass* owner_;
		Bind::PixelConstantBuffer<Colors> buf_;
	};

	Colors colors_{};
	static_assert(sizeof(Colors) == 32u);
};

// 球里的节点图标。和玻璃球共用一个物体的旋转。颜色进 lambertian，点阴影只留下图标形状。
class TitleNodeBall::Icon : public Canvas3D
{
public:
	// 节点图是 16×16。
	static constexpr unsigned kTexSize_{ 16u };

	explicit Icon(Graphics& gfx)
		:
		Canvas3D(gfx, kTexSize_, kTexSize_)
	{
		using namespace Bind;
		techniques.clear();
		Clear(Colors::None);

		auto model = Plane::Make();
		// 单位平面在 XY 上，从 -0.5 到 0.5。大小由 SetRadius 单独写入，不跟物体缩放。
		SetLocalBounds({ -0.5f, -0.5f, 0.0f }, { 0.5f, 0.5f, 0.0f });
		auto canvas = std::make_shared<CanvasTexture>(gfx);
		auto sampler = Sampler::Resolve(gfx, Sampler::Type::Point, Sampler::Address::Clamp);
		auto tcb = std::make_shared<TransformCbuf>(gfx);

		Technique shade("Shade", Chan::main);
		{
			Step only("lambertian");
			auto vs = VertexShader::Resolve(gfx, "TitleIcon_VS.cso");
			only.AddBindable(canvas);
			only.AddBindable(sampler);
			only.AddBindable(InputLayout::Resolve(gfx, model.vertices.GetLayout(), *vs));
			only.AddBindable(std::move(vs));
			only.AddBindable(PixelShader::Resolve(gfx, "TitleIcon_PS.cso"));
			// 双面。转到镜头背面时也能看见。
			only.AddBindable(Rasterizer::Resolve(gfx, true));
			only.AddBindable(tcb);
			shade.AddStep(std::move(only));
		}
		AddTechnique(std::move(shade));

		Technique map("ShadowMap", Chan::shadow, true);
		{
			Step draw("pointShadow");
			auto vs = VertexShader::Resolve(gfx, "Marker_VS.cso");
			draw.AddBindable(canvas);
			draw.AddBindable(sampler);
			draw.AddBindable(InputLayout::Resolve(gfx, model.vertices.GetLayout(), *vs));
			draw.AddBindable(std::move(vs));
			// 透明像素不写深度，影子是图标形状，不是一块方板。
			draw.AddBindable(PixelShader::Resolve(gfx, "ShadowClipTex_PS.cso"));
			draw.AddBindable(tcb);
			draw.AddBindable(Rasterizer::Resolve(gfx, true));
			map.AddStep(std::move(draw));
		}
		AddTechnique(std::move(map));
	}

	// fused 为假时整张画 primary。为真时左半 primary、右半 material。颜色用各自的种类色。
	void Show(ModuleNodeLabel primary, ModuleNodeLabel material, bool fused)
	{
		Clear(Colors::None);
		if (!fused)
		{
			IconAtlas::BlitIcon(*this, NodeIconAtlas::Get(primary), KindColor(primary));
			return;
		}
		IconAtlas::BlitIcon(*this, NodeIconAtlas::Get(primary), KindColor(primary), 0u, 8u);
		IconAtlas::BlitIcon(*this, NodeIconAtlas::Get(material), KindColor(material), 8u, 16u);
	}

	// 种类色。玻璃球的左右轮廓用同一份。
	static Color KindColor(ModuleNodeLabel label)
	{
		const std::size_t index = ToIndex(KindOf(label));
		if (index < ModuleNodeKindCount())
		{
			return ModuleNodeKindFill::kFill[index];
		}
		return ModuleNodeKindFill::kFill[ToIndex(ModuleNodeKind::Other)];
	}
};

TitleNodeBall::TitleNodeBall(Graphics& gfx, Rgph::RenderGraph& rg, Object_Type_Tag tag)
	:
	ObjectBase(tag),
	gfx_(&gfx),
	rg_(&rg)
{
	{
		auto glass = std::make_unique<Glass>(gfx);
		glass->LinkTechniques(rg);
		glass_ = glass.get();
		AddComponent<VisualComponent>(std::move(glass), Chan::main, false, true);
	}
	{
		auto icon = std::make_unique<Icon>(gfx);
		icon->LinkTechniques(rg);
		icon_ = icon.get();
		// 不跟着物体缩放。半宽要接近球半径，平面得单独放大。
		AddComponent<VisualComponent>(std::move(icon), Chan::main | Chan::shadow, false, false);
	}
	SetRadius(radius_);
}

void TitleNodeBall::SetRadius(float radius) noexcept
{
	radius_ = radius;
	SetSize({ radius, radius, radius });
	if (icon_ != nullptr)
	{
		const float width = radius * kIconScale_;
		icon_->SetScale({ width, width, 1.0f });
	}
}

void TitleNodeBall::Show(ModuleNodeLabel primary, ModuleNodeLabel material, bool fused)
{
	id_.primary = primary;
	id_.material = material;
	id_.fused = fused;
	if (icon_ != nullptr)
	{
		icon_->Show(primary, material, fused);
	}
	if (glass_ == nullptr)
	{
		return;
	}
	const DirectX::XMFLOAT4 left = Icon::KindColor(primary).ToFloat4();
	const DirectX::XMFLOAT4 right = fused
		? Icon::KindColor(material).ToFloat4()
		: left;
	glass_->SetColors(left, right);
}

namespace
{
	// 和 TitleManager 的星海中心、半瓣跨度、实壁内半径相同。
	constexpr float kHalfSpan = PI / 6.0f;
	constexpr float kHollowCenters[3] = { PI / 3.0f, PI, 5.0f * PI / 3.0f };
	// 实壁中心 0°、120°、240°。和 TitleManager 一致。切口算实壁。
	constexpr float kSolidCenters[3] = { 0.0f, 2.0f * PI / 3.0f, 4.0f * PI / 3.0f };
	constexpr float kShellInner = 80.0f;
	// 星海外半径。和 TitleManager 的白瓣外圈 100 再加厚度 1 相同。
	constexpr float kSkyOuter = 101.0f;
	// 球的近侧离星海外表面再留一点，生成时整颗在窗外。
	constexpr float kOutsideGap = 2.0f;
	// 比原来的 2.5 到 6 更开。8 仍放得进 60 度镂空。
	constexpr float kRadiusMin = 1.5f;
	constexpr float kRadiusMax = 4.0f;
	constexpr float kSpeedMin = 8.0f;
	constexpr float kSpeedMax = 16.0f;
	constexpr float kSpeedLow = 5.0f;
	constexpr float kSpeedHigh = 20.0f;
	constexpr float kAccelMin = -3.0f;
	constexpr float kAccelMax = 3.0f;
	constexpr float kTurnMin = 6.0f * PI / 180.0f;
	constexpr float kTurnMax = 15.0f * PI / 180.0f;
	constexpr float kSpinMax = 40.0f * PI / 180.0f;
	// 碰到镂空后大约 0.4 秒缩没。这段时间往外多走二十上下，能看见飘进窗。
	constexpr float kSuckTime = 0.4f;
	constexpr float kSuckAccel = 80.0f;
	constexpr float kSuckOut = 40.0f;

	[[nodiscard]] float Distance_(DirectX::XMFLOAT3 pos) noexcept
	{
		return std::sqrt(pos.x * pos.x + pos.y * pos.y + pos.z * pos.z);
	}

	[[nodiscard]] float Dot_(DirectX::XMFLOAT3 a, DirectX::XMFLOAT3 b) noexcept
	{
		return a.x * b.x + a.y * b.y + a.z * b.z;
	}

	// 质量用半径的立方。半径为 0 时不除。
	[[nodiscard]] float Mass_(float radius) noexcept
	{
		return radius * radius * radius;
	}

	[[nodiscard]] std::mt19937& Rng_()
	{
		static std::mt19937 rng{ std::random_device{}() };
		return rng;
	}

	[[nodiscard]] DirectX::XMFLOAT3 Normalized_(DirectX::XMFLOAT3 v) noexcept
	{
		DirectX::XMFLOAT3 out{};
		DirectX::XMStoreFloat3(&out, DirectX::XMVector3Normalize(DirectX::XMLoadFloat3(&v)));
		return out;
	}

	[[nodiscard]] DirectX::XMFLOAT3 Cross_(DirectX::XMFLOAT3 a, DirectX::XMFLOAT3 b) noexcept
	{
		DirectX::XMFLOAT3 out{};
		DirectX::XMStoreFloat3(
			&out,
			DirectX::XMVector3Cross(DirectX::XMLoadFloat3(&a), DirectX::XMLoadFloat3(&b)));
		return out;
	}

	// 经度 0 在 +Z，增大转向 +X。纬度 0 是北极。
	[[nodiscard]] DirectX::XMFLOAT3 SpherePoint_(float radius, float lat, float lon) noexcept
	{
		const float sl = std::sin(lat);
		return {
			radius * sl * std::sin(lon),
			radius * std::cos(lat),
			radius * sl * std::cos(lon),
		};
	}

	// 收到 -PI 到 PI。经度相减之后用来比较扇区。
	[[nodiscard]] float WrapPi_(float angle) noexcept
	{
		const float turn = 2.0f * PI;
		angle = std::fmod(angle, turn);
		if (angle > PI)
		{
			angle -= turn;
		}
		else if (angle <= -PI)
		{
			angle += turn;
		}
		return angle;
	}

	// 扣掉壳偏航之后，离某一片实壁中心不超过 30 度。
	[[nodiscard]] bool InSolid_(float lon) noexcept
	{
		for (float center : kSolidCenters)
		{
			if (std::fabs(WrapPi_(lon - center)) <= kHalfSpan)
			{
				return true;
			}
		}
		return false;
	}

	// 把 v 绕 axis 转 radians。axis 要是单位向量。
	[[nodiscard]] DirectX::XMFLOAT3 Rotated_(DirectX::XMFLOAT3 v, DirectX::XMFLOAT3 axis, float radians) noexcept
	{
		const DirectX::XMVECTOR q = DirectX::XMQuaternionRotationAxis(DirectX::XMLoadFloat3(&axis), radians);
		DirectX::XMFLOAT3 out{};
		DirectX::XMStoreFloat3(&out, DirectX::XMVector3Rotate(DirectX::XMLoadFloat3(&v), q));
		return out;
	}
}

float TitleNodeBall::ShellYaw_() const noexcept
{
	TitleShell* shell = ObjectCodex::FindFirstActiveObjectByTag<TitleShell>(title_Shell);
	if (shell == nullptr)
	{
		return launchYaw_;
	}
	return shell->GetTransform().GetRotationRaw().y;
}

void TitleNodeBall::BeginCruise_() noexcept
{
	const float arrived = Distance_(velocity_);
	if (arrived < 1e-3f)
	{
		const DirectX::XMFLOAT3 pos = GetPosition();
		const float dist = Distance_(pos);
		heading_ = dist > 1e-4f
			? DirectX::XMFLOAT3{ -pos.x / dist, -pos.y / dist, -pos.z / dist }
			: DirectX::XMFLOAT3{ 0.0f, -1.0f, 0.0f };
		speed_ = (std::max)(speed_, kSpeedLow);
	}
	else
	{
		heading_ = { velocity_.x / arrived, velocity_.y / arrived, velocity_.z / arrived };
		speed_ = std::clamp(arrived, kSpeedLow, kSpeedHigh);
	}
	// 转弯轴贴着刚进来的方向。入场时壳在转，这个方向要到此刻才知道。
	const DirectX::XMFLOAT3 helper = std::fabs(heading_.y) < 0.9f
		? DirectX::XMFLOAT3{ 0.0f, 1.0f, 0.0f }
		: DirectX::XMFLOAT3{ 1.0f, 0.0f, 0.0f };
	DirectX::XMFLOAT3 turnSide = Cross_(heading_, helper);
	if (Distance_(turnSide) < 1e-3f)
	{
		turnSide = Cross_(heading_, { 1.0f, 0.0f, 0.0f });
	}
	turnSide = Normalized_(turnSide);
	const float turnAround = turnAround_;
	const DirectX::XMFLOAT3 turnBinormal = Normalized_(Cross_(turnSide, heading_));
	turnAxis_ = Normalized_({
		turnSide.x * std::cos(turnAround) + turnBinormal.x * std::sin(turnAround),
		turnSide.y * std::cos(turnAround) + turnBinormal.y * std::sin(turnAround),
		turnSide.z * std::cos(turnAround) + turnBinormal.z * std::sin(turnAround),
	});
	velocity_ = { heading_.x * speed_, heading_.y * speed_, heading_.z * speed_ };
}

void TitleNodeBall::BeginSuck_() noexcept
{
	const DirectX::XMFLOAT3 pos = GetPosition();
	const float dist = Distance_(pos);
	const DirectX::XMFLOAT3 outward = dist > 1e-4f
		? DirectX::XMFLOAT3{ pos.x / dist, pos.y / dist, pos.z / dist }
		: DirectX::XMFLOAT3{ 0.0f, 1.0f, 0.0f };
	const float outwardSpeed =
		velocity_.x * outward.x + velocity_.y * outward.y + velocity_.z * outward.z;
	// 切向留一点。朝内的分量丢掉，并保证有往外的速度，不然会缩在墙里。
	const float radial = outwardSpeed > kSuckOut ? outwardSpeed : kSuckOut;
	velocity_ = {
		(velocity_.x - outward.x * outwardSpeed) * 0.25f + outward.x * radial,
		(velocity_.y - outward.y * outwardSpeed) * 0.25f + outward.y * radial,
		(velocity_.z - outward.z * outwardSpeed) * 0.25f + outward.z * radial,
	};
	motion_ = Motion::Sucked;
	suckTime_ = 0.0f;
	suckRadius_ = radius_;
}

void TitleNodeBall::RespondToShell_() noexcept
{
	const DirectX::XMFLOAT3 pos = GetPosition();
	const float dist = Distance_(pos);
	const float limit = (std::max)(1.0f, kShellInner - radius_);
	// 表面还没碰到内壁。场地中间不缩、不消失。
	if (dist <= limit || dist < 1e-4f)
	{
		return;
	}
	// 经度 0 在 +Z。扣掉弧面自己的偏航，才和实壁、镂空对得上。
	const float lon = WrapPi_(std::atan2(pos.x, pos.z) - ShellYaw_());
	if (!InSolid_(lon))
	{
		BeginSuck_();
		return;
	}
	const float scale = limit / dist;
	const DirectX::XMFLOAT3 placed{ pos.x * scale, pos.y * scale, pos.z * scale };
	const DirectX::XMFLOAT3 normal{ placed.x / limit, placed.y / limit, placed.z / limit };
	const float outwardSpeed =
		velocity_.x * normal.x + velocity_.y * normal.y + velocity_.z * normal.z;
	if (outwardSpeed > 0.0f)
	{
		velocity_.x -= 2.0f * outwardSpeed * normal.x;
		velocity_.y -= 2.0f * outwardSpeed * normal.y;
		velocity_.z -= 2.0f * outwardSpeed * normal.z;
	}
	SyncCourse_();
	SetPosition(placed);
}

void TitleNodeBall::SyncCourse_() noexcept
{
	const float speed = Distance_(velocity_);
	if (speed <= 1e-3f)
	{
		return;
	}
	heading_ = { velocity_.x / speed, velocity_.y / speed, velocity_.z / speed };
	speed_ = std::clamp(speed, kSpeedLow, kSpeedHigh);
	velocity_ = { heading_.x * speed_, heading_.y * speed_, heading_.z * speed_ };
}

void TitleNodeBall::BounceBalls_()
{
	const std::vector<TitleNodeBall*> balls =
		ObjectCodex::FindActiveObjectsByTag<TitleNodeBall>(title_NodeBall);
	for (TitleNodeBall* other : balls)
	{
		// 同一对只由地址较小的一颗处理，避免两颗各推一次。
		if (other == nullptr || !std::less<TitleNodeBall*>{}(this, other))
		{
			continue;
		}
		if (other->motion_ != Motion::Free)
		{
			continue;
		}
		const DirectX::XMFLOAT3 pos = GetPosition();
		const DirectX::XMFLOAT3 otherPos = other->GetPosition();
		DirectX::XMFLOAT3 gap{
			otherPos.x - pos.x,
			otherPos.y - pos.y,
			otherPos.z - pos.z,
		};
		const float dist = Distance_(gap);
		const float reach = radius_ + other->radius_;
		const float overlap = reach - dist;
		if (overlap <= 0.0f)
		{
			continue;
		}
		const DirectX::XMFLOAT3 normal = dist > 1e-4f
			? DirectX::XMFLOAT3{ gap.x / dist, gap.y / dist, gap.z / dist }
			: DirectX::XMFLOAT3{ 1.0f, 0.0f, 0.0f };
		const float mass = (std::max)(Mass_(radius_), 1e-3f);
		const float otherMass = (std::max)(Mass_(other->radius_), 1e-3f);
		const float inv = 1.0f / mass;
		const float otherInv = 1.0f / otherMass;
		const float share = overlap / (inv + otherInv);
		SetPosition({
			pos.x - normal.x * share * inv,
			pos.y - normal.y * share * inv,
			pos.z - normal.z * share * inv,
		});
		other->SetPosition({
			otherPos.x + normal.x * share * otherInv,
			otherPos.y + normal.y * share * otherInv,
			otherPos.z + normal.z * share * otherInv,
		});
		// 正在靠近才炼成或加冲量。已经分开的只推开重叠。
		const float closing = Dot_(velocity_, normal) - Dot_(other->velocity_, normal);
		if (closing > 1e-3f)
		{
			std::uniform_int_distribution<int> coin(0, 1);
			const bool selfSubject = radius_ > other->radius_
				|| (radius_ == other->radius_ && coin(Rng_()) == 0);
			TitleNodeBall* subject = selfSubject ? this : other;
			TitleNodeBall* material = selfSubject ? other : this;
			TitleNodeRecipe::Id id{};
			// 合成球不参与炼成。有一边已经是合成结果就只弹开。
			if (!subject->id_.fused && !material->id_.fused
				&& TitleNodeRecipe::TryRefine(subject->id_.primary, material->id_.primary, id))
			{
				// 光的中心用主体种类色，外圈用素材种类色。进化产物的颜色不拿来画这层光。
				DirectX::XMFLOAT4 inner = Icon::KindColor(subject->id_.primary).ToFloat4();
				DirectX::XMFLOAT4 outer = Icon::KindColor(material->id_.primary).ToFloat4();
				inner.w = 1.0f;
				outer.w = 1.0f;
				BeginRefine_(other, id, inner, outer);
				return;
			}
			const float impulse = 2.0f * closing / (inv + otherInv);
			velocity_ = {
				velocity_.x - normal.x * impulse * inv,
				velocity_.y - normal.y * impulse * inv,
				velocity_.z - normal.z * impulse * inv,
			};
			other->velocity_ = {
				other->velocity_.x + normal.x * impulse * otherInv,
				other->velocity_.y + normal.y * impulse * otherInv,
				other->velocity_.z + normal.z * impulse * otherInv,
			};
			SyncCourse_();
			other->SyncCourse_();
		}
	}
}

void TitleNodeBall::BeginRefine_(TitleNodeBall* other, const TitleNodeRecipe::Id& id, DirectX::XMFLOAT4 inner, DirectX::XMFLOAT4 outer)
{
	motion_ = Motion::Refining;
	other->motion_ = Motion::Refining;
	partner_ = other;
	resultId_ = id;
	const DirectX::XMFLOAT3 pos = GetPosition();
	const DirectX::XMFLOAT3 otherPos = other->GetPosition();
	resultPos_ = {
		(pos.x + otherPos.x) * 0.5f,
		(pos.y + otherPos.y) * 0.5f,
		(pos.z + otherPos.z) * 0.5f,
	};
	// 两颗都从现在的位置收到这个中心。时间与光升到最亮相同。
	refineOrigin_ = pos;
	refineTime_ = 0.0f;
	other->resultPos_ = resultPos_;
	other->refineOrigin_ = otherPos;
	other->refineTime_ = 0.0f;
	const float mass = (std::max)(Mass_(radius_), 1e-3f);
	const float otherMass = (std::max)(Mass_(other->radius_), 1e-3f);
	const float total = mass + otherMass;
	resultVel_ = {
		(velocity_.x * mass + other->velocity_.x * otherMass) / total,
		(velocity_.y * mass + other->velocity_.y * otherMass) / total,
		(velocity_.z * mass + other->velocity_.z * otherMass) / total,
	};
	const float coverThis = Distance_({
		resultPos_.x - pos.x,
		resultPos_.y - pos.y,
		resultPos_.z - pos.z,
	}) + radius_;
	const float coverOther = Distance_({
		resultPos_.x - otherPos.x,
		resultPos_.y - otherPos.y,
		resultPos_.z - otherPos.z,
	}) + other->radius_;
	const float cover = coverThis > coverOther ? coverThis : coverOther;
	if (gfx_ == nullptr || rg_ == nullptr)
	{
		return;
	}
	flash_ = ObjectCodex::SpawnPooled<TitleRefineFlash>(title_RefineFlash, *gfx_, *rg_);
	flash_->Play(resultPos_, cover, inner, outer);
}

void TitleNodeBall::Appear(DirectX::XMFLOAT3 pos, DirectX::XMFLOAT3 velocity, const TitleNodeRecipe::Id& id)
{
	std::mt19937& rng = Rng_();
	std::uniform_real_distribution<float> radiusDist(kRadiusMin, kRadiusMax);
	std::uniform_real_distribution<float> aroundDist(0.0f, 2.0f * PI);
	std::uniform_real_distribution<float> turnDist(kTurnMin, kTurnMax);
	std::uniform_real_distribution<float> accelDist(kAccelMin, kAccelMax);
	std::uniform_real_distribution<float> spinDist(-kSpinMax, kSpinMax);
	partner_ = nullptr;
	flash_ = nullptr;
	suckTime_ = 0.0f;
	SetPosition(pos);
	SetRadius(radiusDist(rng));
	velocity_ = velocity;
	turnAround_ = aroundDist(rng);
	turnRate_ = turnDist(rng) * (aroundDist(rng) < PI ? 1.0f : -1.0f);
	accel_ = accelDist(rng);
	spin_ = { spinDist(rng), spinDist(rng), spinDist(rng) };
	SetRotation({ aroundDist(rng), aroundDist(rng), aroundDist(rng) });
	BeginCruise_();
	motion_ = Motion::Free;
	Show(id.primary, id.material, id.fused);
}

bool TitleNodeBall::PollPeak_()
{
	if (motion_ != Motion::Refining || flash_ == nullptr)
	{
		return false;
	}
	// 光还在、峰值还没到，就继续停着。
	// 长帧会把上升和淡出放进同一次更新。光随后关掉，再要求它仍活动的话，两颗球会一直停住。
	if (flash_->IsActive() && !flash_->ConsumePeak())
	{
		return false;
	}
	// 最亮时两颗都已经在中心。结果也出现在这里。
	SetPosition(resultPos_);
	if (partner_ != nullptr && partner_->IsActive())
	{
		partner_->SetPosition(resultPos_);
	}
	if (gfx_ != nullptr && rg_ != nullptr)
	{
		TitleNodeBall* born = ObjectCodex::SpawnPooled<TitleNodeBall>(title_NodeBall, *gfx_, *rg_);
		born->Appear(resultPos_, resultVel_, resultId_);
	}
	if (partner_ != nullptr && partner_->IsActive())
	{
		partner_->RequestDisable();
	}
	partner_ = nullptr;
	flash_ = nullptr;
	RequestDisable();
	return true;
}

void TitleNodeBall::Launch(float shellYaw)
{
	std::mt19937& rng = Rng_();
	std::uniform_real_distribution<float> radiusDist(kRadiusMin, kRadiusMax);
	std::uniform_int_distribution<int> hollowDist(0, 2);
	const float radius = radiusDist(rng);
	const float spawnRadius = kSkyOuter + kOutsideGap + radius;
	// 球心要落在这一瓣里面，不要压在切口或极点上。极点处三条镂空叠在一起。
	const float margin = std::asin((std::min)(radius / spawnRadius, 0.45f));
	const float halfLon = kHalfSpan - margin;
	std::uniform_real_distribution<float> lonDist(-halfLon, halfLon);
	std::uniform_real_distribution<float> latDist(margin, PI - margin);
	std::uniform_real_distribution<float> aroundDist(0.0f, 2.0f * PI);

	entryLat_ = latDist(rng);
	// 先记下相对这扇窗的经度。壳每帧还在转，世界经度到 Update 里再加。
	entryLon_ = kHollowCenters[hollowDist(rng)] + lonDist(rng);
	launchYaw_ = shellYaw;
	const DirectX::XMFLOAT3 pos = SpherePoint_(spawnRadius, entryLat_, entryLon_ + shellYaw);
	const float dist = Distance_(pos);
	heading_ = dist > 1e-4f
		? DirectX::XMFLOAT3{ -pos.x / dist, -pos.y / dist, -pos.z / dist }
		: DirectX::XMFLOAT3{ 0.0f, -1.0f, 0.0f };

	std::uniform_real_distribution<float> turnDist(kTurnMin, kTurnMax);
	turnAround_ = aroundDist(rng);
	turnRate_ = turnDist(rng) * (aroundDist(rng) < PI ? 1.0f : -1.0f);
	std::uniform_real_distribution<float> speedDist(kSpeedMin, kSpeedMax);
	std::uniform_real_distribution<float> accelDist(kAccelMin, kAccelMax);
	speed_ = speedDist(rng);
	accel_ = accelDist(rng);
	velocity_ = { heading_.x * speed_, heading_.y * speed_, heading_.z * speed_ };
	std::uniform_real_distribution<float> spinDist(-kSpinMax, kSpinMax);
	spin_ = { spinDist(rng), spinDist(rng), spinDist(rng) };
	// 入场先保持一个朝向。自转等进壳再开始。
	SetRotation({ aroundDist(rng), aroundDist(rng), aroundDist(rng) });

	const ModuleNodeLabel label = TitleNodeRecipe::RandomBasicLabel(rng);
	partner_ = nullptr;
	flash_ = nullptr;
	suckTime_ = 0.0f;
	suckRadius_ = radius;
	SetPosition(pos);
	SetRadius(radius);
	SetMotion(Motion::Entering);
	Show(label, label, false);
}

void TitleNodeBall::MoveToCenter_(float dt) noexcept
{
	refineTime_ += dt;
	const float rise = TitleRefineFlash::RiseSeconds();
	const float t = rise > 1e-4f ? (std::min)(refineTime_ / rise, 1.0f) : 1.0f;
	SetPosition({
		refineOrigin_.x + (resultPos_.x - refineOrigin_.x) * t,
		refineOrigin_.y + (resultPos_.y - refineOrigin_.y) * t,
		refineOrigin_.z + (resultPos_.z - refineOrigin_.z) * t,
	});
}

void TitleNodeBall::Update(float dt)
{
	// 峰值到了就留下结果球并关掉自己。光继续淡出，不在这里关。
	if (PollPeak_())
	{
		ObjectBase::Update(dt);
		return;
	}
	switch (motion_)
	{
	case Motion::Entering:
	{
		// 入场只沿这扇窗往里收，不转弯、不自转。
		const DirectX::XMFLOAT3 oldPos = GetPosition();
		const float radiusNow = Distance_(oldPos);
		const float radiusNext = (std::max)(0.0f, radiusNow - speed_ * dt);
		const DirectX::XMFLOAT3 pos = SpherePoint_(radiusNext, entryLat_, entryLon_ + ShellYaw_());
		SetPosition(pos);
		if (dt > 1e-6f)
		{
			velocity_ = {
				(pos.x - oldPos.x) / dt,
				(pos.y - oldPos.y) / dt,
				(pos.z - oldPos.z) / dt,
			};
		}
		// 整颗进到内半径才改成自由，并接上弯的飞行。
		if (radiusNext + radius_ <= kShellInner)
		{
			motion_ = Motion::Free;
			BeginCruise_();
		}
		break;
	}
	case Motion::Sucked:
	{
		const DirectX::XMFLOAT3 oldPos = GetPosition();
		const float dist = Distance_(oldPos);
		const DirectX::XMFLOAT3 outward = dist > 1e-4f
			? DirectX::XMFLOAT3{ oldPos.x / dist, oldPos.y / dist, oldPos.z / dist }
			: DirectX::XMFLOAT3{ 0.0f, 1.0f, 0.0f };
		velocity_ = {
			velocity_.x + outward.x * kSuckAccel * dt,
			velocity_.y + outward.y * kSuckAccel * dt,
			velocity_.z + outward.z * kSuckAccel * dt,
		};
		SetPosition({
			oldPos.x + velocity_.x * dt,
			oldPos.y + velocity_.y * dt,
			oldPos.z + velocity_.z * dt });
		const DirectX::XMFLOAT3 rot = GetRotation();
		SetRotation({
			rot.x + spin_.x * dt,
			rot.y + spin_.y * dt,
			rot.z + spin_.z * dt });
		suckTime_ += dt;
		if (suckTime_ >= kSuckTime)
		{
			RequestDisable();
		}
		else
		{
			SetRadius(suckRadius_ * (1.0f - suckTime_ / kSuckTime));
		}
		break;
	}
	case Motion::Free:
	{
		// 飞行转弯和自转都不带动对方。和别的球的碰撞在移动之后。
		speed_ = std::clamp(speed_ + accel_ * dt, kSpeedLow, kSpeedHigh);
		heading_ = Normalized_(Rotated_(heading_, turnAxis_, turnRate_ * dt));
		velocity_ = { heading_.x * speed_, heading_.y * speed_, heading_.z * speed_ };
		const DirectX::XMFLOAT3 pos = GetPosition();
		SetPosition({
			pos.x + velocity_.x * dt,
			pos.y + velocity_.y * dt,
			pos.z + velocity_.z * dt });
		const DirectX::XMFLOAT3 rot = GetRotation();
		SetRotation({
			rot.x + spin_.x * dt,
			rot.y + spin_.y * dt,
			rot.z + spin_.z * dt });
		BounceBalls_();
		// 这一帧刚进入炼成就不要撞壁。撞镂空会把发起的球吸走，另一颗会停在原地。
		if (motion_ == Motion::Free)
		{
			RespondToShell_();
		}
		break;
	}
	case Motion::Refining:
		MoveToCenter_(dt);
		break;
	}
	ObjectBase::Update(dt);
}

void TitleNodeBall::Submit(void)
{
	ObjectBase::Submit();
}
