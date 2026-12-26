#pragma once
#include "Pass.h"
#include "DepthStencil.h"
#include "Camera.h"
#include "GraphicsResource.h"

#include <DirectXMath.h>
#include <memory>
#include <string>
#include <vector>

class Graphics;

namespace Bind
{
	class VertexShader;
	class PixelShader;
	class Sampler;
	class Stencil;
	class Blender;
	class Rasterizer;
	class Topology;
	template<typename C>
	class PixelConstantBuffer;
}

namespace Rgph
{
	// 把预通道原深度收成逐级变粗的最远深度。自己持有层级图，不改 t6 上的原图。
	class DepthHiPass : public Pass, private GraphicsResource
	{
	public:
		// 原深度继续用 t6。层级图生成时，上一层临时绑到 t7。
		static constexpr unsigned int kDepthSlot_ = 6u;
		static constexpr unsigned int kHiSlot_ = 7u;
		// 从第几级开始生成层级图。0 与原深度同尺寸，每加 1 宽高减半。1280×720 时 4 是 80×45。
		static constexpr unsigned int kFirstMip_ = 5u;
		DepthHiPass(Graphics& gfx, std::string name);
		// 丢掉上一份层级结果。切场景、尺寸变化后调用。下一帧查询视为不剔除。
		void Invalidate() const noexcept;
		// 上一帧层级结果已经读回时为真。第一帧、读回未完成、尺寸变化或切场景后为假。
		[[nodiscard]] bool CanOcclude() const noexcept;
		// 颜色通道查询前调用。上一帧读回完成就收进 CPU。还没完成时继续用上一份结果。
		void PrepareQuery(Graphics& gfx) const;
		// worldMin、worldMax 是世界轴对齐盒。层级结果不可用、盒子在镜头后、或没有完全被挡住时返回 false。
		[[nodiscard]] bool IsOccluded(
			DirectX::XMFLOAT3 worldMin,
			DirectX::XMFLOAT3 worldMax,
			const Camera& cam) const noexcept;
		// prefix 是路径前缀。Pass 自己补上真实级数和 .png。从第 4 级开始时，第一张是 depth_hi_4.png。
		void DumpHiMap(Graphics& gfx, const std::string& prefix) const;
		void Execute(Graphics& gfx) const noxnd override;
	private:
		// 像素常数。srcSize 是来源宽高，dstSize 是目标宽高。mode 0 从原深度收出第一张，1 收成更粗一级。
		struct DepthHiCBuf
		{
			float srcWidth{ 0.0f };
			float srcHeight{ 0.0f };
			float dstWidth{ 0.0f };
			float dstHeight{ 0.0f };
			unsigned int mode{ 0u };
			unsigned int pad0{ 0u };
			unsigned int pad1{ 0u };
			unsigned int pad2{ 0u };
		};
		// 一级 CPU 层级深度。width、height 是这一级的尺寸。farthest 按行存放最远深度。
		struct HiMip
		{
			unsigned int width{ 0u };
			unsigned int height{ 0u };
			std::vector<float> farthest;
		};
		// 按当前原深度尺寸重建层级图、各级视图和读回贴图。
		void CreateResources_(Graphics& gfx, unsigned int width, unsigned int height) const;
		// 若上一帧读回已经完成，收进 CPU 层级图，并允许后续查询。
		void HarvestReadback_(Graphics& gfx) const;
		// 从 t6 收出第一张层级图，再逐级写下更粗的最远深度。
		void BuildPyramid_(Graphics& gfx) const;
		// 把刚生成的层级图拷到读回贴图。本帧不 Map，避免等待 GPU。
		void BeginReadback_(Graphics& gfx) const;
		// 解开颜色目标和深度目标。原深度才能绑到 t6，上一层才能绑到 t7。
		void UnbindTargets_(Graphics& gfx) const;
		// 视口改成当前这一级的尺寸。
		void SetMipViewport_(Graphics& gfx, unsigned int width, unsigned int height) const;
		// 画一个盖住当前视口的三角形。
		void DrawFullscreen_(Graphics& gfx) const;
		// 生成结束后清掉 t6、t7，并把画面目标绑回后备缓冲。
		void RestoreMainTarget_(Graphics& gfx) const;

		// 预通道交来的原深度。Execute 时绑到 t6。
		std::shared_ptr<Bind::ShaderInputDepthStencil> pDepthMap_;
		// 全屏三角形的顶点着色器。
		std::shared_ptr<Bind::VertexShader> pVertexShader_;
		// 抄深度或收最远深度的像素着色器。
		std::shared_ptr<Bind::PixelShader> pPixelShader_;
		// 点采样。Load 不用它，绑定是为了盖掉上一个通道留下的采样器。
		std::shared_ptr<Bind::Sampler> pSampler_;
		// 关闭深度比较和写入。层级图自己不当深度缓冲。
		std::shared_ptr<Bind::Stencil> pStencil_;
		// 关闭混合。
		std::shared_ptr<Bind::Blender> pBlender_;
		// 双面绘制。全屏三角形不剔除。
		std::shared_ptr<Bind::Rasterizer> pRasterizer_;
		// 三角形列表。
		std::shared_ptr<Bind::Topology> pTopology_;
		// 每一级的来源尺寸、目标尺寸和模式。
		std::unique_ptr<Bind::PixelConstantBuffer<DepthHiCBuf>> pCbuf_;
		// 从 kFirstMip_ 起，每一级一张层级图。后面逐级减半。各级分开，收粗一级时才能一边读上一层一边写当前层。
		mutable std::vector<Microsoft::WRL::ComPtr<ID3D11Texture2D>> hiTexs_;
		// 每一级的渲染目标。生成时只绑当前这一级。
		mutable std::vector<Microsoft::WRL::ComPtr<ID3D11RenderTargetView>> hiRtvs_;
		// 每一级单独的采样视图。收下一层时只读上一层那张贴图。
		mutable std::vector<Microsoft::WRL::ComPtr<ID3D11ShaderResourceView>> hiSrvs_;
		// 每一级 CPU 可读的副本。生成后先拷到这里，下一帧再读。
		mutable std::vector<Microsoft::WRL::ComPtr<ID3D11Texture2D>> hiStagings_;
		// 已经读回、可供查询的层级深度。第 0 项是 kFirstMip_ 那一级。
		mutable std::vector<HiMip> cpuMips_;
		// 原深度宽度。尺寸变化时用来决定要不要重建。
		mutable unsigned int width_{ 0u };
		// 原深度高度。尺寸变化时用来决定要不要重建。
		mutable unsigned int height_{ 0u };
		// 实际开始生成的级数。原图减半次数不够 kFirstMip_ 时，停在最后一级。
		mutable unsigned int firstMip_{ 0u };
		// 第一张层级图的宽度。
		mutable unsigned int firstWidth_{ 0u };
		// 第一张层级图的高度。
		mutable unsigned int firstHeight_{ 0u };
		// 已经发出读回、还没 Map 成功。
		mutable bool readbackPending_{ false };
		// CPU 层级图可以拿来做遮挡判断。
		mutable bool queryReady_{ false };
	};
}
