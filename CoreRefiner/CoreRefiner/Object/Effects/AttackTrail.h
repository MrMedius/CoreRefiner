#pragma once
#include "EffectBase.h"
#include "Canvas3D.h"
#include "Plane.h"
#include "BindableCommon.h"
#include "CanvasTexture.h"
#include "Channels.h"
#include "RenderGraph.h"
#include "GraphicsThrowMacros.h"
#include "AttackShadeCbuf.h"

#include <cmath>
#include <cstring>
#include <memory>

namespace Bind
{
	// 顶点着色器每帧要的宿主位置、飞行方向和颗数。镜头轴向在变换缓冲里。
	// 时间不在这里，顶点着色器读 Time_VS.hlsli。
	class TrailStateCbuf : public Bindable
	{
	public:
		explicit TrailStateCbuf(Graphics& gfx)
		{
			INFOMAN(gfx);
			D3D11_BUFFER_DESC bd = {};
			bd.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
			bd.Usage = D3D11_USAGE_DYNAMIC;
			bd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
			bd.ByteWidth = sizeof(State);
			GFX_THROW_INFO(GetDevice(gfx)->CreateBuffer(&bd, nullptr, &buffer_));
		}

		// hostPos 是宿主当前位置。direction 是单位飞行方向。count 是这一帧要画的颗数。
		// travel 是这一发已经飞过的距离。着色器用它决定拖尾拉到多长。
		void SetState(DirectX::XMFLOAT3 hostPos, DirectX::XMFLOAT3 direction, float count, float travel) noexcept
		{
			hostPos_ = hostPos;
			direction_ = direction;
			count_ = count;
			travel_ = travel;
		}

		void Bind(Graphics& gfx) noxnd override
		{
			INFOMAN_NOHR(gfx);
			State state{};
			state.count = count_;
			state.travel = travel_;
			state.hostPos = hostPos_;
			state.direction = direction_;

			D3D11_MAPPED_SUBRESOURCE mapped{};
			GFX_THROW_INFO_ONLY(GetContext(gfx)->Map(buffer_.Get(), 0u, D3D11_MAP_WRITE_DISCARD, 0u, &mapped));
			std::memcpy(mapped.pData, &state, sizeof(State));
			GetContext(gfx)->Unmap(buffer_.Get(), 0u);
			GFX_THROW_INFO_ONLY(GetContext(gfx)->VSSetConstantBuffers(kSlot_, 1u, buffer_.GetAddressOf()));
		}

	private:
		// 和着色器的 TrailState 逐项对齐。每个 float3 后面补一个 float。
		struct State
		{
			DirectX::XMFLOAT3 hostPos{};
			float count{ 0.0f };
			DirectX::XMFLOAT3 direction{};
			float travel{ 0.0f };
		};
		static_assert(sizeof(State) == 32u);

		// 顶点着色器的 b11。b0 是变换，b1 是时间。
		static constexpr UINT kSlot_{ 11u };
		DirectX::XMFLOAT3 hostPos_{ 0.0f, 0.0f, 0.0f };
		DirectX::XMFLOAT3 direction_{ 0.0f, 0.0f, 1.0f };
		float count_{ 0.0f };
		// 这一发已经飞过的距离。
		float travel_{ 0.0f };
		Microsoft::WRL::ComPtr<ID3D11Buffer> buffer_;
	};

	// 拖尾提交前，把这一发的颜色编号写进像素着色器 b11。
	class TrailShadeCbuf : public Bindable
	{
	public:
		explicit TrailShadeCbuf(Graphics& gfx)
			:
			empty_(std::make_shared<AttackShadeCbuf>(gfx))
		{}

		// shade 是这一发的编号。空则这一串用灰色。
		void SetShade(std::shared_ptr<AttackShadeCbuf> shade) noexcept
		{
			shade_ = std::move(shade);
		}

		void Bind(Graphics& gfx) noxnd override
		{
			if (shade_ != nullptr)
			{
				shade_->Bind(gfx);
			}
			else if (empty_ != nullptr)
			{
				empty_->Bind(gfx);
			}
		}

	private:
		// 这一发的编号。和球绘制前绑定的是同一个对象。
		std::shared_ptr<AttackShadeCbuf> shade_;
		// 没有交来编号时上传一份空列表，避免用到上一发留在 b11 里的颜色。
		std::shared_ptr<AttackShadeCbuf> empty_;
	};
}

// 拖尾的外形。自己就是一张 Canvas，多边形由基类的表面画出来，当遮罩用。
// 每一颗的位置、边长和透明度在顶点着色器里按编号和年龄计算。颜色从这一发的编号里抽。
class AttackTrailShape : public Canvas3D
{
public:
	explicit AttackTrailShape(Graphics& gfx)
		:
		Canvas3D(gfx, kImageSize_, kImageSize_)
	{
		using namespace Bind;
		// 四边多边形，尖角朝上。贴图只留不透明的菱形，颜色交给着色器。
		SetColor(Colors::White);
		// 丢掉基类刚装上的光照通道，避免和下面这条一起画。
		techniques.clear();

		// 只要位置和纹理坐标。拖尾着色器不读法线。
		auto model = Plane::Make2D(1, 1);
		const std::string geometryTag = "$attack.trail.canvas";
		pVertices = VertexBuffer::Resolve(gfx, geometryTag, model.vertices);
		pIndices = IndexBuffer::Resolve(gfx, geometryTag, model.indices);
		pTopology = Topology::Resolve(gfx, D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

		auto vs = VertexShader::Resolve(gfx, "AttackTrail_VS.cso");
		state_ = std::make_shared<TrailStateCbuf>(gfx);
		shadeSlot_ = std::make_shared<TrailShadeCbuf>(gfx);
		// 颜色和阴影共用菱形遮罩。透明像素两边用同一个阈值丢掉。
		auto canvas = std::make_shared<CanvasTexture>(gfx);
		auto sampler = Sampler::Resolve(gfx, Sampler::Type::Point, Sampler::Address::Clamp);

		Technique shade("Shade", Chan::main);
		{
			Step only("lambertianTrans");
			only.AddBindable(canvas);
			only.AddBindable(sampler);
			only.AddBindable(InputLayout::Resolve(gfx, model.vertices.GetLayout(), *vs));
			only.AddBindable(vs);
			only.AddBindable(PixelShader::Resolve(gfx, "AttackTrail_PS.cso"));
			only.AddBindable(shadeSlot_);
			only.AddBindable(Rasterizer::Resolve(gfx, true));
			only.AddBindable(Blender::Resolve(gfx, true));
			only.AddBindable(std::make_shared<TransformCbuf>(gfx));
			only.AddBindable(std::make_shared<TimeCbuf_VS>(gfx));
			only.AddBindable(state_);
			shade.AddStep(std::move(only));
		}
		AddTechnique(std::move(shade));
		{
			// 写入平行光阴影图。粒子位置由拖尾顶点着色器算，深度和看见的拖尾对齐。不采样阴影。
			Technique map{ "DirShadow", Chan::shadow, true };
			Step draw("dirShadow");
			auto shadowVs = VertexShader::Resolve(gfx, "AttackTrail_VS.cso");
			draw.AddBindable(canvas);
			draw.AddBindable(sampler);
			draw.AddBindable(InputLayout::Resolve(gfx, model.vertices.GetLayout(), *shadowVs));
			draw.AddBindable(std::move(shadowVs));
			// 菱形以外的像素不写深度。
			draw.AddBindable(PixelShader::Resolve(gfx, "ShadowClipTex_PS.cso"));
			draw.AddBindable(std::make_shared<TransformCbuf>(gfx));
			draw.AddBindable(std::make_shared<TimeCbuf_VS>(gfx));
			draw.AddBindable(state_);
			// 这一次绘制双面写入。pass 会在下一个物体前绑回带偏移的光栅。
			draw.AddBindable(Rasterizer::Resolve(gfx, true));
			map.AddStep(std::move(draw));
			AddTechnique(std::move(map));
		}
		{
			// 写入点光源阴影图。粒子位置由拖尾顶点着色器算，深度和看见的拖尾对齐。不采样阴影。
			Technique map{ "PointShadow", Chan::shadow, true };
			Step draw("pointShadow");
			auto shadowVs = VertexShader::Resolve(gfx, "AttackTrail_VS.cso");
			draw.AddBindable(canvas);
			draw.AddBindable(sampler);
			draw.AddBindable(InputLayout::Resolve(gfx, model.vertices.GetLayout(), *shadowVs));
			draw.AddBindable(std::move(shadowVs));
			// 菱形以外的像素不写深度。
			draw.AddBindable(PixelShader::Resolve(gfx, "ShadowClipTex_PS.cso"));
			draw.AddBindable(std::make_shared<TransformCbuf>(gfx));
			draw.AddBindable(std::make_shared<TimeCbuf_VS>(gfx));
			draw.AddBindable(state_);
			// 这一次绘制双面写入。pass 会在下一个物体前绑回带偏移的光栅。
			draw.AddBindable(Rasterizer::Resolve(gfx, true));
			map.AddStep(std::move(draw));
			AddTechnique(std::move(map));
		}
		// 模型保持单位。粒子坐标在着色器里已经是世界坐标。
		SetPosition({ 0.0f, 0.0f, 0.0f });
		SetRotationRad(0.0f, 0.0f, 0.0f);
		SetScale({ 1.0f, 1.0f, 1.0f });
		// 还没写入宿主位置时，先按原点写出能盖住整串的盒子。
		RefreshBounds_({ 0.0f, 0.0f, 0.0f });
	}

	// 按这个颜色重画菱形贴图。粒子的颜色不读贴图，只留不透明的形状。
	void SetColor(Color color)
	{
		color_ = color;
		ApplyForm(Canvas::Polygon, 4.0f);
		PaintColor_();
	}

	// shade 是这一发的颜色编号。空则粒子用灰色。池里取出后要重新交。
	void SetShade(std::shared_ptr<Bind::AttackShadeCbuf> shade) noexcept
	{
		if (shadeSlot_ != nullptr)
		{
			shadeSlot_->SetShade(std::move(shade));
		}
	}

	// hostPos、direction 交给着色器。颗数用 kCount_。travel 是这一发已经飞过的距离。
	void SetState(DirectX::XMFLOAT3 hostPos, DirectX::XMFLOAT3 direction, float travel) noexcept
	{
		if (state_ != nullptr)
		{
			state_->SetState(hostPos, direction, static_cast<float>(kCount_), travel);
		}
		// 宿主移动后，盒子跟着宿主走。travel 只决定拖尾画多长，盒子仍按最长拖尾算。
		RefreshBounds_(hostPos);
	}

	// 这只外形一次画出整串。
	bool IsInstanced() const noexcept override { return true; }

	// 一次画出的颗数，只由 kCount_ 决定。
	UINT GetInstanceCount() const noexcept override { return kCount_; }

private:
	// hostPos 是宿主当前位置。外形变换是单位，本地盒就是世界盒。
	void RefreshBounds_(DirectX::XMFLOAT3 hostPos) noexcept
	{
		// 12 盖住最长拖尾 7.5、侧向散开、上抬和单颗大小。
		constexpr float kBoundRadius_ = 12.0f;
		SetLocalBounds(
			{ hostPos.x - kBoundRadius_, hostPos.y - kBoundRadius_, hostPos.z - kBoundRadius_ },
			{ hostPos.x + kBoundRadius_, hostPos.y + kBoundRadius_, hostPos.z + kBoundRadius_ });
	}

	// 实心像素改成 color_。透明的外面不动，形状仍是多边形。
	void PaintColor_()
	{
		const unsigned width = GetCanvasWidth();
		const unsigned height = GetCanvasHeight();
		for (unsigned y = 0u; y < height; ++y)
		{
			for (unsigned x = 0u; x < width; ++x)
			{
				if (GetPixel(x, y).GetA() != 0u)
				{
					PutPixel(x, y, color_);
				}
			}
		}
	}

	// 贴图上菱形的颜色。粒子上色不读它。
	Color color_{ Colors::White };
	// 贴图边长，单位像素。
	static constexpr unsigned kImageSize_{ 32u };
	// 一次画出的颗数。
	static constexpr UINT kCount_{ 30u };
	// 宿主位置、飞行方向和颗数。
	std::shared_ptr<Bind::TrailStateCbuf> state_;
	// 提交前写入这一发的颜色编号。
	std::shared_ptr<Bind::TrailShadeCbuf> shadeSlot_;
};

// 拖尾特效。只把宿主的位置和飞行方向交给外形，粒子怎么散开由着色器决定。
// 不碰撞，不交给特效管理器。对象池拥有它。宿主关闭时整串跟着关掉，回到池里。
class AttackTrail : public EffectBase
{
public:
	AttackTrail(Graphics& gfx, Rgph::RenderGraph& rg)
		:
		EffectBase(effect_AttackTrail)
	{
		shape_ = std::make_unique<AttackTrailShape>(gfx);
		shape_->LinkTechniques(rg);
	}

	// pos 是没有宿主时的位置。flip 不用。
	void SpawnAt(XMFLOAT3 pos, bool flip) override
	{
		(void)flip;
		origin_ = pos;
	}

	// 取出时卸下父子，并忘掉上一发的飞行方向和颜色编号。
	void OnEnable() override
	{
		ClearParent();
		origin_ = {};
		lastPos_ = {};
		direction_ = { 0.0f, 0.0f, 1.0f };
		travel_ = 0.0f;
		hasLast_ = false;
		hasDirection_ = false;
		if (shape_ != nullptr)
		{
			shape_->SetShade(nullptr);
		}
	}

	// 按宿主这一帧的位移更新飞行方向。
	void Update(float dt) override
	{
		(void)dt;
		Sync_();
		ObjectBase::Update(dt);
	}

	// 提交这一串，再提交还挂着的变换子物体。主通道着色，阴影通道写入平行光阴影图。
	void Submit() override
	{
		Sync_();
		if (shape_ != nullptr)
		{
			shape_->Submit(Chan::main | Chan::shadow);
		}
		ObjectBase::Submit();
	}

	// 拖尾不挡碰撞。
	void OnCollide(CharacterBase* other) override
	{
		(void)other;
	}

	// shade 是这一发的颜色编号。粒子从里面随机取色。取出后必须重新交，这里不保留上一发。
	void SetShade(std::shared_ptr<Bind::AttackShadeCbuf> shade)
	{
		if (shape_ != nullptr)
		{
			shape_->SetShade(std::move(shade));
		}
	}

	// 按这个颜色重画菱形贴图。粒子的颜色不读贴图。
	void SetColor(Color color)
	{
		if (shape_ != nullptr)
		{
			shape_->SetColor(color);
		}
	}

private:
	// 有宿主就用宿主的位置和朝向。位移够长时改用实际飞行方向。
	void Sync_()
	{
		DirectX::XMFLOAT3 pos = origin_;
		DirectX::XMFLOAT3 facing = { 0.0f, 0.0f, 1.0f };
		if (const ObjectBase* host = GetParent())
		{
			pos = host->GetWorldPosition();
			facing = host->GetForward();
		}
		RefreshDirection_(pos, facing);
		if (shape_ != nullptr)
		{
			shape_->SetState(pos, direction_, travel_);
		}
	}

	// facing 是宿主朝向。还没飞起来时用它，飞起来之后改用位移方向。
	void RefreshDirection_(DirectX::XMFLOAT3 pos, DirectX::XMFLOAT3 facing)
	{
		if (hasLast_)
		{
			const float dx = pos.x - lastPos_.x;
			const float dy = pos.y - lastPos_.y;
			const float dz = pos.z - lastPos_.z;
			const float dist = std::sqrt(dx * dx + dy * dy + dz * dz);
			if (dist > 1e-4f)
			{
				const float inv = 1.0f / dist;
				direction_ = { dx * inv, dy * inv, dz * inv };
				hasDirection_ = true;
				travel_ += dist;
			}
		}
		if (!hasDirection_)
		{
			const float len = std::sqrt(facing.x * facing.x + facing.y * facing.y + facing.z * facing.z);
			if (len > 1e-4f)
			{
				const float inv = 1.0f / len;
				direction_ = { facing.x * inv, facing.y * inv, facing.z * inv };
			}
			hasDirection_ = true;
		}
		lastPos_ = pos;
		hasLast_ = true;
	}

	// 没有宿主时的位置。
	XMFLOAT3 origin_{ 0.0f, 0.0f, 0.0f };
	// 上一帧用来算位移的位置。
	XMFLOAT3 lastPos_{ 0.0f, 0.0f, 0.0f };
	// 单位飞行方向。着色器沿它的反方向把粒子铺开，并把菱形尖角转到这个方向。
	XMFLOAT3 direction_{ 0.0f, 0.0f, 1.0f };
	// 这一发已经飞过的距离。拖尾只拉到这里，不会一生出来就铺满。
	float travel_{ 0.0f };
	// 还没有上一帧位置时为假。
	bool hasLast_{ false };
	// 还没有算出飞行方向时为假。
	bool hasDirection_{ false };
	// 朝向镜头的那张多边形 Canvas。整串共用它。贴图是白色遮罩。
	std::unique_ptr<AttackTrailShape> shape_;
};
