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
#include "Title/TitleShell.h"
#include "ObjectCodex.h"
#include "Framework/Helpers/Mathematics/Math.h"

#include <algorithm>
#include <cmath>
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
	ObjectBase(tag)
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
	constexpr float kShellInner = 80.0f;
	// 星海外半径。和 TitleManager 的白瓣外圈 100 再加厚度 1 相同。
	constexpr float kSkyOuter = 101.0f;
	// 球的近侧离星海外表面再留一点，生成时整颗在窗外。
	constexpr float kOutsideGap = 2.0f;
	// 比原来的 2.5 到 6 更开。8 仍放得进 60 度镂空。
	constexpr float kRadiusMin = 1.5f;
	constexpr float kRadiusMax = 8.0f;
	constexpr float kSpeedMin = 8.0f;
	constexpr float kSpeedMax = 16.0f;
	constexpr float kSpeedLow = 5.0f;
	constexpr float kSpeedHigh = 20.0f;
	constexpr float kAccelMin = -3.0f;
	constexpr float kAccelMax = 3.0f;
	constexpr float kTurnMin = 6.0f * PI / 180.0f;
	constexpr float kTurnMax = 15.0f * PI / 180.0f;
	constexpr float kSpinMax = 40.0f * PI / 180.0f;

	[[nodiscard]] float Distance_(DirectX::XMFLOAT3 pos) noexcept
	{
		return std::sqrt(pos.x * pos.x + pos.y * pos.y + pos.z * pos.z);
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
	TitleShell* shell = ObjectCodex::FindFirstActiveObjectByTag<TitleShell>(Title_Shell);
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
	SetPosition(pos);
	SetRadius(radius);
	SetMotion(Motion::Entering);
	Show(label, label, false);
}

void TitleNodeBall::Update(float dt)
{
	// 炼成中停住。入场只沿这扇窗往里收，不转弯、不自转。
	if (motion_ == Motion::Entering)
	{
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
	}
	else if (motion_ != Motion::Refining)
	{
		// 飞行转弯和自转都不带动对方。撞壁和互撞以后再写在这里。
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
	}
	const DirectX::XMFLOAT3 pos = GetPosition();
	const float dist = Distance_(pos);
	// 已经进过场又飞出内半径，名额让出来。入场时球心在窗外，不能在这里关掉。实壁反弹以后再改这条。
	if (motion_ == Motion::Free && dist > kShellInner)
	{
		RequestDisable();
	}
	ObjectBase::Update(dt);
}

void TitleNodeBall::Submit(void)
{
	ObjectBase::Submit();
}
