#pragma once
#include "Canvas3D.h"
#include "CanvasTexture.h"
#include "Plane.h"
#include "BindableCommon.h"
#include "Channels.h"
#include "GraphicsThrowMacros.h"

#include <cmath>
#include <cstring>

// 火头位置、速度、外壳颜色、焰心颜色、大小和颗数都由调用方写入。
// 每颗怎么升腾、收窄，以及火舌朝哪边，由着色器按时间和速度计算。
class Flame_Shape : public Canvas3D
{
public:
	// castShadow 为假时不写入两张深度图。emissive 为真时颜色通道用加法混合，粒子自己发亮。
	explicit Flame_Shape(Graphics& gfx, bool castShadow = true, bool emissive = false)
		:
		Canvas3D(gfx, kMaskSize_, kMaskSize_),
		emissive_(emissive)
	{
		using namespace Bind;

		// 丢掉基类的默认通道。形状用这张共用的圆，透明度从圆心淡到边上。
		techniques.clear();
		ApplyForm(Canvas::Ellipse);
		PaintFalloff_(true);

		auto model = Plane::Make2D(1, 1);
		const std::string geometryTag = "$flame";
		pVertices = VertexBuffer::Resolve(gfx, geometryTag, model.vertices);
		pIndices = IndexBuffer::Resolve(gfx, geometryTag, model.indices);
		pTopology = Topology::Resolve(gfx, D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

		auto vs = VertexShader::Resolve(gfx, "Flame_VS.cso");
		state_ = std::make_shared<FlameStateCbuf>(gfx);
		count_ = kCount_;
		// 颜色和阴影共用这张圆。透明度低于 0.1 的像素两边都丢掉。
		auto canvas = std::make_shared<CanvasTexture>(gfx);
		auto sampler = Sampler::Resolve(gfx, Sampler::Type::Point, Sampler::Address::Clamp);

		Technique shade("Shade", Chan::main);
		{
			Step only("lambertianTrans");
			only.AddBindable(canvas);
			only.AddBindable(sampler);
			only.AddBindable(InputLayout::Resolve(gfx, model.vertices.GetLayout(), *vs));
			only.AddBindable(vs);
			only.AddBindable(PixelShader::Resolve(gfx, "Flame_PS.cso"));
			only.AddBindable(Rasterizer::Resolve(gfx, true));
			only.AddBindable(emissive_
				? Blender::Resolve(gfx, Blender::Mode::Additive)
				: Blender::Resolve(gfx, true));
			only.AddBindable(std::make_shared<TransformCbuf>(gfx));
			only.AddBindable(std::make_shared<TimeCbuf_VS>(gfx));
			only.AddBindable(state_);
			shade.AddStep(std::move(only));
		}
		AddTechnique(std::move(shade));
		if (castShadow)
		{
			// 写入平行光阴影图。粒子位置由火焰顶点着色器算，深度和看见的火对齐。不采样阴影。
			Technique map{ "DirShadow", Chan::shadow, true };
			Step draw("dirShadow");
			auto shadowVs = VertexShader::Resolve(gfx, "Flame_VS.cso");
			draw.AddBindable(canvas);
			draw.AddBindable(sampler);
			draw.AddBindable(InputLayout::Resolve(gfx, model.vertices.GetLayout(), *shadowVs));
			draw.AddBindable(std::move(shadowVs));
			draw.AddBindable(std::make_shared<TransformCbuf>(gfx));
			draw.AddBindable(std::make_shared<TimeCbuf_VS>(gfx));
			draw.AddBindable(state_);
			// 圆外和淡到几乎没有的像素不写深度。和颜色通道用同一张遮罩。
			draw.AddBindable(PixelShader::Resolve(gfx, "ShadowClipTex_PS.cso"));
			// 这一次绘制双面写入。pass 会在下一个物体前绑回带偏移的光栅。
			draw.AddBindable(Rasterizer::Resolve(gfx, true));
			map.AddStep(std::move(draw));
			AddTechnique(std::move(map));
		{
			// 写入点光源阴影图。粒子位置由火焰顶点着色器算，深度和看见的火对齐。不采样阴影。
			Technique map{ "PointShadow", Chan::shadow, true };
			Step draw("pointShadow");
			auto shadowVs = VertexShader::Resolve(gfx, "Flame_VS.cso");
			draw.AddBindable(canvas);
			draw.AddBindable(sampler);
			draw.AddBindable(InputLayout::Resolve(gfx, model.vertices.GetLayout(), *shadowVs));
			draw.AddBindable(std::move(shadowVs));
			draw.AddBindable(std::make_shared<TransformCbuf>(gfx));
			draw.AddBindable(std::make_shared<TimeCbuf_VS>(gfx));
			draw.AddBindable(state_);
			// 圆外和淡到几乎没有的像素不写深度。和颜色通道用同一张遮罩。
			draw.AddBindable(PixelShader::Resolve(gfx, "ShadowClipTex_PS.cso"));
			// 这一次绘制双面写入。pass 会在下一个物体前绑回带偏移的光栅。
			draw.AddBindable(Rasterizer::Resolve(gfx, true));
			map.AddStep(std::move(draw));
			AddTechnique(std::move(map));
		}
		}
		// 粒子坐标在着色器里已经是世界坐标。模型保持单位。
		SetPosition({ 0.0f, 0.0f, 0.0f });
		SetRotationRad(0.0f, 0.0f, 0.0f);
		SetScale({ 1.0f, 1.0f, 1.0f });
		// 粒子坐标在着色器里算，外形变换保持单位。先按默认火头和尺度写出能盖住整团的盒子。
		RefreshBounds_();
	}

	DirectX::XMMATRIX GetTransformXM() const noexcept override
	{
		return trans.GetTransformXM();
	}

	// 一次画出整团。
	bool IsInstanced() const noexcept override { return true; }

	// 一次画出的颗数。调用方改过就用那个数，否则用 kCount_。
	UINT GetInstanceCount() const noexcept override { return count_; }

	// rgba 是外侧颜色。a 是整团火舌的透明度。
	void SetBodyColor(DirectX::XMFLOAT4 rgba) noexcept
	{
		bodyColor_ = rgba;
		PushState_();
	}

	// rgba 是内侧颜色。分层只看 rgb，不靠透明度把内侧关掉。
	void SetCoreColor(DirectX::XMFLOAT4 rgba) noexcept
	{
		coreColor_ = rgba;
		PushState_();
	}

	// radius 是整团尺度。火舌高度和粗细都乘它。
	void SetSize(float radius) noexcept
	{
		size_ = radius;
		PushState_();
	}

	// count 是这一帧要画的颗数。0 会改成 1，避免什么都不画。
	void SetCount(UINT count) noexcept
	{
		count_ = count == 0u ? 1u : count;
		PushState_();
	}

	// head 是火头的世界坐标。velocity 是火头速度，单位是世界距离/秒。
	// 速度接近 0 时火舌朝上烧。有速度时尾部倒向速度的反方向。
	void SetMotion(DirectX::XMFLOAT3 head, DirectX::XMFLOAT3 velocity) noexcept
	{
		head_ = head;
		velocity_ = velocity;
		PushState_();
	}

	// layers 是按离中轴的距离分成的层数。0 会改成 1。
	// 最里层用内侧颜色，最外层用外侧颜色。粒子位置仍铺满火苗，不按层隔开。
	void SetLayerCount(UINT layers) noexcept
	{
		layerCount_ = layers == 0u ? 1.0f : static_cast<float>(layers);
		PushState_();
	}

private:
	// 顶点着色器每帧要的火头、速度、颜色、大小、颗数和层数。镜头轴向在变换缓冲里。
	// 时间不在这里，顶点着色器读 Time_VS.hlsli。
	class FlameStateCbuf : public Bind::Bindable
	{
	public:
		explicit FlameStateCbuf(Graphics& gfx)
		{
			INFOMAN(gfx);
			D3D11_BUFFER_DESC bd = {};
			bd.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
			bd.Usage = D3D11_USAGE_DYNAMIC;
			bd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
			bd.ByteWidth = sizeof(State);
			GFX_THROW_INFO(GetDevice(gfx)->CreateBuffer(&bd, nullptr, &buffer_));
		}

		// 把当前这团的参数留到下一次 Bind。
		void SetState(
			DirectX::XMFLOAT3 head,
			DirectX::XMFLOAT3 velocity,
			float size,
			float count,
			float layerCount,
			DirectX::XMFLOAT4 bodyColor,
			DirectX::XMFLOAT4 coreColor,
			float emissive) noexcept
		{
			head_ = head;
			velocity_ = velocity;
			size_ = size;
			count_ = count;
			layerCount_ = layerCount;
			bodyColor_ = bodyColor;
			coreColor_ = coreColor;
			emissive_ = emissive;
		}

		void Bind(Graphics& gfx) noxnd override
		{
			INFOMAN_NOHR(gfx);
			State state{};
			state.count = count_;
			state.size = size_;
			state.head = head_;
			state.velocity = velocity_;
			state.layerCount = layerCount_;
			state.bodyColor = bodyColor_;
			state.coreColor = coreColor_;
			state.emissive = emissive_;

			D3D11_MAPPED_SUBRESOURCE mapped{};
			GFX_THROW_INFO_ONLY(GetContext(gfx)->Map(buffer_.Get(), 0u, D3D11_MAP_WRITE_DISCARD, 0u, &mapped));
			std::memcpy(mapped.pData, &state, sizeof(State));
			GetContext(gfx)->Unmap(buffer_.Get(), 0u);
			GFX_THROW_INFO_ONLY(GetContext(gfx)->VSSetConstantBuffers(kSlot_, 1u, buffer_.GetAddressOf()));
		}

	private:
		// 和着色器的 FlameState 逐项对齐。每个 float3 后面补一个 float。
		struct State
		{
			DirectX::XMFLOAT3 head{};
			float count{ 0.0f };
			DirectX::XMFLOAT3 velocity{};
			float size{ 1.0f };
			DirectX::XMFLOAT4 bodyColor{ 0.0f, 0.0f, 0.0f, 1.0f };
			DirectX::XMFLOAT4 coreColor{ 1.0f, 1.0f, 1.0f, 0.0f };
			// 从里到外的层数。emissive 为 1 时这团自发光。后面两个浮点把这一行补满。
			float layerCount{ 4.0f };
			float emissive{ 0.0f };
			float padLayer1{ 0.0f };
			float padLayer2{ 0.0f };
		};

		static_assert(sizeof(State) == 80u);

		// 顶点着色器的 b11。b0 是变换，b1 是时间。
		static constexpr UINT kSlot_{ 11u };
		DirectX::XMFLOAT3 head_{ 0.0f, 0.0f, 0.0f };
		DirectX::XMFLOAT3 velocity_{ 0.0f, 0.0f, 0.0f };
		float size_{ 1.0f };
		float count_{ 1.0f };
		// 从里到外的层数。真正的值由外形在 PushState_ 里写进来。
		float layerCount_{ 4.0f };
		// 1 是自发光。顶点把它交给像素着色器。
		float emissive_{ 0.0f };
		DirectX::XMFLOAT4 bodyColor_{ 0.0f, 0.0f, 0.0f, 1.0f };
		DirectX::XMFLOAT4 coreColor_{ 1.0f, 1.0f, 1.0f, 0.0f };
		Microsoft::WRL::ComPtr<ID3D11Buffer> buffer_;
	};

	// 把当前参数抄进常量缓冲。Bind 时才上传。火头或尺度变了，盒子也一起重写。
	void PushState_() noexcept
	{
		if (state_ != nullptr)
		{
			state_->SetState(head_, velocity_, size_, static_cast<float>(count_), layerCount_, bodyColor_, coreColor_, emissive_ ? 1.0f : 0.0f);
		}
		RefreshBounds_();
	}

	// 用火头做中心，半径盖住火舌长度、横向铺开和单颗大小。外形变换是单位，本地盒就是世界盒。
	void RefreshBounds_() noexcept
	{
		// 4.5 大于着色器里 2.85 的升高、约 0.91 的铺开和约 0.30 的单颗半边，再留一点余量。
		const float radius = 4.5f * size_;
		SetLocalBounds(
			{ head_.x - radius, head_.y - radius, head_.z - radius },
			{ head_.x + radius, head_.y + radius, head_.z + radius });
	}

	// 这一帧要画的颗数。
	UINT count_{ kCount_ };
	// 整团尺度。火舌的高度和粗细都乘它。
	float size_{ 1.0f };
	// 火头的世界坐标。
	DirectX::XMFLOAT3 head_{ 0.0f, 0.0f, 0.0f };
	// 火头速度。接近 0 时火舌朝上。
	DirectX::XMFLOAT3 velocity_{ 0.0f, 0.0f, 0.0f };
	// 从里到外的层数。着色器用 floor 分到当前高度的这些层上。
	float layerCount_{ static_cast<float>(kLayerCount_) };
	// 外壳颜色。默认黑。
	DirectX::XMFLOAT4 bodyColor_{ 0.0f, 0.0f, 0.0f, 1.0f };
	// 焰心颜色。默认白色但透明度为 0，所以先不显示焰心。
	DirectX::XMFLOAT4 coreColor_{ 1.0f, 1.0f, 1.0f, 0.0f };
	// 为真时不写深度图，颜色加到画面上。
	bool emissive_{ false };
	// 上传给顶点着色器的那块缓冲。
	std::shared_ptr<FlameStateCbuf> state_;

	// 没人改颗数时一次画这么多。位置和朝向都在着色器里算。
	static constexpr UINT kCount_{ 1024u };
	// 整团共用的圆遮罩边长。
	static constexpr unsigned kMaskSize_{ 32u };

	// squared 为真时边上收得更快，和原来的火舌曲线一样。圆外的像素保持全透。
	void PaintFalloff_(bool squared) noexcept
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
				if (squared)
				{
					falloff *= falloff;
				}
				const auto alpha = static_cast<unsigned char>(falloff * 255.0f);
				PutPixel(x, y, Color(255u, 255u, 255u, alpha));
			}
		}
	}
	// 没人改层数时从里到外分这么多层。
	static constexpr UINT kLayerCount_{ 10u };
};
