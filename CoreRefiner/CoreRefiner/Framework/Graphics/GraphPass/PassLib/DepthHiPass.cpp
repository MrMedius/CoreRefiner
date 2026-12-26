#include "DepthHiPass.h"

#include "BindableCommon.h"
#include "ConstantBuffers.h"
#include "Graphics.h"
#include "GraphicsThrowMacros.h"
#include "RenderTarget.h"
#include "Sink.h"
#include "Source.h"
#include "Surface.h"

#include <algorithm>
#include <cassert>
#include <cmath>

namespace Rgph
{
	DepthHiPass::DepthHiPass(Graphics& gfx, std::string name)
		:
		Pass(std::move(name))
	{
		RegisterSink(DirectBindableSink<Bind::ShaderInputDepthStencil>::Make("depthMap", pDepthMap_));

		pVertexShader_ = Bind::VertexShader::Resolve(gfx, "DepthHi_VS.cso");
		pPixelShader_ = Bind::PixelShader::Resolve(gfx, "DepthHi_PS.cso");
		pSampler_ = Bind::Sampler::Resolve(gfx, Bind::Sampler::Type::Point, Bind::Sampler::Address::Clamp, 0u);
		pStencil_ = Bind::Stencil::Resolve(gfx, Bind::Stencil::Mode::DepthOff);
		pBlender_ = Bind::Blender::Resolve(gfx, false);
		pRasterizer_ = Bind::Rasterizer::Resolve(gfx, true);
		pTopology_ = Bind::Topology::Resolve(gfx, D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
		pCbuf_ = std::make_unique<Bind::PixelConstantBuffer<DepthHiCBuf>>(gfx, DepthHiCBuf{}, 0u);
	}

	void DepthHiPass::Invalidate() const noexcept
	{
		queryReady_ = false;
		readbackPending_ = false;
		cpuMips_.clear();
	}

	bool DepthHiPass::CanOcclude() const noexcept
	{
		return queryReady_;
	}

	void DepthHiPass::PrepareQuery(Graphics& gfx) const
	{
		// 颜色通道在本帧生成之前查询。这里先收上一帧读回，判断用的才是上一帧层级图。
		HarvestReadback_(gfx);
	}

	bool DepthHiPass::IsOccluded(
		DirectX::XMFLOAT3 worldMin,
		DirectX::XMFLOAT3 worldMax,
		const Camera& cam) const noexcept
	{
		if (!queryReady_ || cpuMips_.empty())
		{
			return false;
		}

		const DirectX::XMMATRIX viewProj = DirectX::XMMatrixMultiply(cam.GetMatrix(), cam.GetProjection());
		const DirectX::XMFLOAT3 corners[8] = {
			{ worldMin.x, worldMin.y, worldMin.z },
			{ worldMax.x, worldMin.y, worldMin.z },
			{ worldMin.x, worldMax.y, worldMin.z },
			{ worldMax.x, worldMax.y, worldMin.z },
			{ worldMin.x, worldMin.y, worldMax.z },
			{ worldMax.x, worldMin.y, worldMax.z },
			{ worldMin.x, worldMax.y, worldMax.z },
			{ worldMax.x, worldMax.y, worldMax.z },
		};

		float minX = 1.0f;
		float minY = 1.0f;
		float maxX = -1.0f;
		float maxY = -1.0f;
		float nearest = 1.0f;
		for (const DirectX::XMFLOAT3& corner : corners)
		{
			DirectX::XMFLOAT4 clip{};
			DirectX::XMStoreFloat4(&clip, DirectX::XMVector4Transform(DirectX::XMVectorSet(corner.x, corner.y, corner.z, 1.0f), viewProj));
			// 有角落在镜头后面时，屏幕范围不可靠，当作没挡住。
			if (clip.w <= 1e-5f)
			{
				return false;
			}
			const float invW = 1.0f / clip.w;
			const float ndcX = clip.x * invW;
			const float ndcY = clip.y * invW;
			const float ndcZ = clip.z * invW;
			minX = std::min(minX, ndcX);
			minY = std::min(minY, ndcY);
			maxX = std::max(maxX, ndcX);
			maxY = std::max(maxY, ndcY);
			nearest = std::min(nearest, ndcZ);
		}

		// 完全在屏幕外的盒子交给视锥判断。这里不当成被挡住。
		if (maxX < -1.0f || minX > 1.0f || maxY < -1.0f || minY > 1.0f)
		{
			return false;
		}

		minX = std::clamp(minX, -1.0f, 1.0f);
		maxX = std::clamp(maxX, -1.0f, 1.0f);
		minY = std::clamp(minY, -1.0f, 1.0f);
		maxY = std::clamp(maxY, -1.0f, 1.0f);

		// 第一张层级图已经比原深度粗。屏幕坐标按这一级的尺寸换算。
		const float screenW = static_cast<float>(cpuMips_.front().width);
		const float screenH = static_cast<float>(cpuMips_.front().height);
		float x0 = (minX * 0.5f + 0.5f) * screenW;
		float x1 = (maxX * 0.5f + 0.5f) * screenW;
		// 纹理 v 朝下，裁剪空间 y 朝上。
		float y0 = (-maxY * 0.5f + 0.5f) * screenH;
		float y1 = (-minY * 0.5f + 0.5f) * screenH;
		if (x1 < x0)
		{
			std::swap(x0, x1);
		}
		if (y1 < y0)
		{
			std::swap(y0, y1);
		}

		unsigned int mip = 0u;
		float rectW = std::max(1.0f, x1 - x0);
		float rectH = std::max(1.0f, y1 - y0);
		while (mip + 1u < cpuMips_.size() && (rectW > 2.0f || rectH > 2.0f))
		{
			++mip;
			rectW *= 0.5f;
			rectH *= 0.5f;
			x0 *= 0.5f;
			x1 *= 0.5f;
			y0 *= 0.5f;
			y1 *= 0.5f;
		}

		const HiMip& level = cpuMips_[mip];
		const int ix0 = std::clamp(static_cast<int>(std::floor(x0)), 0, static_cast<int>(level.width) - 1);
		const int iy0 = std::clamp(static_cast<int>(std::floor(y0)), 0, static_cast<int>(level.height) - 1);
		const int ix1 = std::clamp(static_cast<int>(std::ceil(x1)) - 1, 0, static_cast<int>(level.width) - 1);
		const int iy1 = std::clamp(static_cast<int>(std::ceil(y1)) - 1, 0, static_cast<int>(level.height) - 1);

		float regionFarthest = 0.0f;
		for (int y = iy0; y <= iy1; ++y)
		{
			for (int x = ix0; x <= ix1; ++x)
			{
				regionFarthest = std::max(regionFarthest, level.farthest[static_cast<size_t>(y) * level.width + static_cast<size_t>(x)]);
			}
		}

		// 盒子最近点比这一块里最远的深度还远，才算完全被挡住。
		return nearest > regionFarthest;
	}

	void DepthHiPass::DumpHiMap(Graphics& gfx, const std::string& prefix) const
	{
		if (hiTexs_.empty() || hiSrvs_.empty())
		{
			return;
		}

		INFOMAN(gfx);
		unsigned int mipW = firstWidth_;
		unsigned int mipH = firstHeight_;
		for (unsigned int mip = 0u; mip < hiTexs_.size(); ++mip)
		{
			D3D11_TEXTURE2D_DESC desc{};
			hiTexs_[mip]->GetDesc(&desc);
			// 另做一张只读副本。导出时等待 GPU，不占用下一帧查询用的读回贴图。
			desc.Usage = D3D11_USAGE_STAGING;
			desc.BindFlags = 0u;
			desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
			desc.MiscFlags = 0u;
			Microsoft::WRL::ComPtr<ID3D11Texture2D> dumpTex;
			GFX_THROW_INFO(GetDevice(gfx)->CreateTexture2D(&desc, nullptr, &dumpTex));
			GFX_THROW_INFO_ONLY(GetContext(gfx)->CopyResource(dumpTex.Get(), hiTexs_[mip].Get()));

			D3D11_MAPPED_SUBRESOURCE mapped{};
			GFX_THROW_INFO(GetContext(gfx)->Map(dumpTex.Get(), 0u, D3D11_MAP_READ, 0u, &mapped));

			Surface surface{ mipW, mipH };
			const auto* bytes = static_cast<const unsigned char*>(mapped.pData);
			for (unsigned int y = 0u; y < mipH; ++y)
			{
				const auto* row = reinterpret_cast<const float*>(bytes + mapped.RowPitch * y);
				for (unsigned int x = 0u; x < mipW; ++x)
				{
					// 和预通道深度导出同一套线性化。全分辨率深度仍看 depth.png。
					const float raw = row[x];
					const float linearized = 0.01f / (1.01f - raw);
					const unsigned char channel = static_cast<unsigned char>(linearized * 255.0f);
					surface.PutPixel(x, y, { channel, channel, channel });
				}
			}
			GetContext(gfx)->Unmap(dumpTex.Get(), 0u);
			// 文件名用真实级数。从第 4 级开始时，第一张是 depth_hi_4.png。
			surface.Save(prefix + std::to_string(firstMip_ + mip) + ".png");

			mipW = std::max(1u, mipW / 2u);
			mipH = std::max(1u, mipH / 2u);
		}
	}

	void DepthHiPass::Execute(Graphics& gfx) const noxnd
	{
		assert(pDepthMap_);
		const unsigned int depthWidth = pDepthMap_->GetWidth();
		const unsigned int depthHeight = pDepthMap_->GetHeight();

		// 原深度尺寸为 0 时，说明没有不透明任务写入深度。清掉上一份层级结果，下一帧查询视为不剔除。
		if (depthWidth == 0u || depthHeight == 0u)
		{
			Invalidate();
			return;
		}

		// 原深度尺寸变了，重建层级图和读回贴图。Invalidate() 让下一帧查询视为不剔除。
		if (depthWidth != width_ || depthHeight != height_)
		{
			CreateResources_(gfx, depthWidth, depthHeight);
			Invalidate();
		}

		// 上一帧读回还没完成时，继续用上一份已经就绪的结果；若还没有，查询保持不剔除。
		HarvestReadback_(gfx);
		// 从 t6 收出第一张层级图，再逐级写下更粗的最远深度。下一帧查询时用这一份结果。
		BuildPyramid_(gfx);
		// 把刚生成的层级图拷到读回贴图。本帧不 Map，避免等待 GPU。
		BeginReadback_(gfx);
		// 生成结束后清掉 t6、t7，并把画面目标绑回后备缓冲。
		RestoreMainTarget_(gfx);
	}

	void DepthHiPass::CreateResources_(Graphics& gfx, unsigned int width, unsigned int height) const
	{
		INFOMAN(gfx);

		width_ = width;
		height_ = height;
		hiTexs_.clear();
		hiStagings_.clear();
		hiRtvs_.clear();
		hiSrvs_.clear();

		// 从原深度连减 kFirstMip_ 次，得到第一张层级图的尺寸。减到 1 就停。
		firstMip_ = 0u;
		firstWidth_ = width;
		firstHeight_ = height;
		while (firstMip_ < kFirstMip_ && (firstWidth_ > 1u || firstHeight_ > 1u))
		{
			firstWidth_ = std::max(1u, firstWidth_ / 2u);
			firstHeight_ = std::max(1u, firstHeight_ / 2u);
			++firstMip_;
		}

		unsigned int mipCount = 1u;
		unsigned int mipW = firstWidth_;
		unsigned int mipH = firstHeight_;
		while (mipW > 1u || mipH > 1u)
		{
			mipW = std::max(1u, mipW / 2u);
			mipH = std::max(1u, mipH / 2u);
			++mipCount;
		}

		hiTexs_.resize(mipCount);
		hiStagings_.resize(mipCount);
		hiRtvs_.resize(mipCount);
		hiSrvs_.resize(mipCount);

		mipW = firstWidth_;
		mipH = firstHeight_;
		// 从第一张层级图开始，逐级生成贴图、渲染目标、采样视图和读回贴图。后面逐级减半。
		for (unsigned int mip = 0u; mip < mipCount; ++mip)
		{
			D3D11_TEXTURE2D_DESC desc{};
			desc.Width = mipW;
			desc.Height = mipH;
			desc.MipLevels = 1u;
			desc.ArraySize = 1u;
			desc.Format = DXGI_FORMAT_R32_FLOAT;
			desc.SampleDesc.Count = 1u;
			desc.Usage = D3D11_USAGE_DEFAULT;
			desc.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
			GFX_THROW_INFO(GetDevice(gfx)->CreateTexture2D(&desc, nullptr, &hiTexs_[mip]));

			D3D11_RENDER_TARGET_VIEW_DESC rtvDesc{};
			rtvDesc.Format = DXGI_FORMAT_R32_FLOAT;
			rtvDesc.ViewDimension = D3D11_RTV_DIMENSION_TEXTURE2D;
			rtvDesc.Texture2D.MipSlice = 0u;
			GFX_THROW_INFO(GetDevice(gfx)->CreateRenderTargetView(hiTexs_[mip].Get(), &rtvDesc, &hiRtvs_[mip]));

			D3D11_SHADER_RESOURCE_VIEW_DESC srvDesc{};
			srvDesc.Format = DXGI_FORMAT_R32_FLOAT;
			srvDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
			srvDesc.Texture2D.MostDetailedMip = 0u;
			srvDesc.Texture2D.MipLevels = 1u;
			GFX_THROW_INFO(GetDevice(gfx)->CreateShaderResourceView(hiTexs_[mip].Get(), &srvDesc, &hiSrvs_[mip]));

			D3D11_TEXTURE2D_DESC stagingDesc = desc;
			stagingDesc.Usage = D3D11_USAGE_STAGING;
			stagingDesc.BindFlags = 0u;
			stagingDesc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
			GFX_THROW_INFO(GetDevice(gfx)->CreateTexture2D(&stagingDesc, nullptr, &hiStagings_[mip]));

			mipW = std::max(1u, mipW / 2u);
			mipH = std::max(1u, mipH / 2u);
		}
	}

	void DepthHiPass::HarvestReadback_(Graphics& gfx) const
	{
		if (!readbackPending_ || hiStagings_.empty())
		{
			return;
		}

		INFOMAN(gfx);
		D3D11_MAPPED_SUBRESOURCE mapped{};
		// 先看第一张层级图。它已经是查询用的最细一级。
		const HRESULT mapHr = GetContext(gfx)->Map(hiStagings_.front().Get(), 0u, D3D11_MAP_READ, D3D11_MAP_FLAG_DO_NOT_WAIT, &mapped);
		if (mapHr == DXGI_ERROR_WAS_STILL_DRAWING)
		{
			// 读回还没完成。这一帧继续用上一份已经就绪的结果；若还没有，查询保持不剔除。
			return;
		}
		GFX_THROW_INFO(mapHr);
		GetContext(gfx)->Unmap(hiStagings_.front().Get(), 0u);

		std::vector<HiMip> nextMips;
		nextMips.resize(hiSrvs_.size());
		unsigned int mipW = firstWidth_;
		unsigned int mipH = firstHeight_;
		for (unsigned int mip = 0u; mip < hiSrvs_.size(); ++mip)
		{
			// 第一张已经确认可读，后面各级也已经拷完。这里等待读完，避免半份结果。
			GFX_THROW_INFO(GetContext(gfx)->Map(hiStagings_[mip].Get(), 0u, D3D11_MAP_READ, 0u, &mapped));

			HiMip& level = nextMips[mip];
			level.width = mipW;
			level.height = mipH;
			level.farthest.resize(static_cast<size_t>(mipW) * mipH);
			const auto* bytes = static_cast<const unsigned char*>(mapped.pData);
			for (unsigned int y = 0u; y < mipH; ++y)
			{
				const auto* row = reinterpret_cast<const float*>(bytes + mapped.RowPitch * y);
				for (unsigned int x = 0u; x < mipW; ++x)
				{
					level.farthest[static_cast<size_t>(y) * mipW + x] = row[x];
				}
			}
			GetContext(gfx)->Unmap(hiStagings_[mip].Get(), 0u);

			mipW = std::max(1u, mipW / 2u);
			mipH = std::max(1u, mipH / 2u);
		}

		cpuMips_ = std::move(nextMips);
		queryReady_ = true;
		readbackPending_ = false;
	}

	void DepthHiPass::BuildPyramid_(Graphics& gfx) const
	{
		UnbindTargets_(gfx);
		pVertexShader_->Bind(gfx);
		pPixelShader_->Bind(gfx);
		pSampler_->Bind(gfx);
		pStencil_->Bind(gfx);
		pBlender_->Bind(gfx);
		pRasterizer_->Bind(gfx);
		pTopology_->Bind(gfx);
		GetContext(gfx)->IASetInputLayout(nullptr);

		// 第一张直接从原深度收。来源是全分辨率，目标是 firstWidth_ × firstHeight_。
		unsigned int srcW = width_;
		unsigned int srcH = height_;
		unsigned int dstW = firstWidth_;
		unsigned int dstH = firstHeight_;
		for (unsigned int mip = 0u; mip < hiRtvs_.size(); ++mip)
		{
			DepthHiCBuf cbuf{};
			cbuf.srcWidth = static_cast<float>(srcW);
			cbuf.srcHeight = static_cast<float>(srcH);
			cbuf.dstWidth = static_cast<float>(dstW);
			cbuf.dstHeight = static_cast<float>(dstH);
			cbuf.mode = mip == 0u ? 0u : 1u;
			pCbuf_->Update(gfx, cbuf);
			pCbuf_->Bind(gfx);

			// 上一层画完后还挂在渲染目标上。先解开，才能把它绑到 t7 采样。
			UnbindTargets_(gfx);
			gfx.ClearPixelShaderResourceRange(kDepthSlot_, 2u);
			if (mip == 0u)
			{
				pDepthMap_->Bind(gfx);
			}
			else
			{
				// 上一层是另一张贴图。同一张贴图不能一边采样一边当渲染目标。
				ID3D11ShaderResourceView* prev = hiSrvs_[mip - 1u].Get();
				GetContext(gfx)->PSSetShaderResources(kHiSlot_, 1u, &prev);
			}

			ID3D11RenderTargetView* rtv = hiRtvs_[mip].Get();
			GetContext(gfx)->OMSetRenderTargets(1u, &rtv, nullptr);
			SetMipViewport_(gfx, dstW, dstH);
			DrawFullscreen_(gfx);

			srcW = dstW;
			srcH = dstH;
			dstW = std::max(1u, dstW / 2u);
			dstH = std::max(1u, dstH / 2u);
		}

		gfx.ClearPixelShaderResourceRange(kDepthSlot_, 2u);
		UnbindTargets_(gfx);
	}

	void DepthHiPass::BeginReadback_(Graphics& gfx) const
	{
		if (hiTexs_.empty() || hiStagings_.size() != hiTexs_.size())
		{
			return;
		}
		// 每一级单独拷到自己的读回贴图。本帧不 Map，避免等待 GPU。
		for (unsigned int mip = 0u; mip < hiTexs_.size(); ++mip)
		{
			GetContext(gfx)->CopyResource(hiStagings_[mip].Get(), hiTexs_[mip].Get());
		}
		readbackPending_ = true;
	}

	void DepthHiPass::UnbindTargets_(Graphics& gfx) const
	{
		GetContext(gfx)->OMSetRenderTargets(0u, nullptr, nullptr);
	}

	void DepthHiPass::SetMipViewport_(Graphics& gfx, unsigned int width, unsigned int height) const
	{
		D3D11_VIEWPORT vp{};
		vp.Width = static_cast<float>(width);
		vp.Height = static_cast<float>(height);
		vp.MinDepth = 0.0f;
		vp.MaxDepth = 1.0f;
		GetContext(gfx)->RSSetViewports(1u, &vp);
	}

	void DepthHiPass::DrawFullscreen_(Graphics& gfx) const
	{
		ID3D11Buffer* nullVb = nullptr;
		UINT stride = 0u;
		UINT offset = 0u;
		GetContext(gfx)->IASetVertexBuffers(0u, 1u, &nullVb, &stride, &offset);
		GetContext(gfx)->IASetIndexBuffer(nullptr, DXGI_FORMAT_R16_UINT, 0u);
		GetContext(gfx)->Draw(3u, 0u);
	}

	void DepthHiPass::RestoreMainTarget_(Graphics& gfx) const
	{
		const auto backBuffer = gfx.GetTarget();
		backBuffer->BindAsBuffer(gfx);
		gfx.SetViewportForRenderTarget(*backBuffer);
	}
}
