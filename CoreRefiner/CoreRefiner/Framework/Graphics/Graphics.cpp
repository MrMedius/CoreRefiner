#include "Graphics.h"
#include <sstream>
#include <d3dcompiler.h>
#include <dxgi1_6.h>
#include <cmath>
#include <DirectXMath.h>
#include <array>
#include "GraphicsThrowMacros.h"
#include "imgui/imgui_impl_dx11.h"
#include "imgui/imgui_impl_win32.h"
#include "DepthStencil.h"
#include "RenderTarget.h"
#include "HrUtils.h"
#include <algorithm>

namespace wrl = Microsoft::WRL;
namespace dx = DirectX;

#pragma comment(lib,"d3d11.lib")
#pragma comment(lib,"dxgi.lib")
#pragma comment(lib,"D3DCompiler.lib")

// 笔记本混合显卡：驱动看到这两个导出符号，就把本进程分到独显。必须从 exe 导出。
extern "C"
{
	__declspec(dllexport) unsigned long NvOptimusEnablement = 1;
	__declspec(dllexport) int AmdPowerXpressRequestHighPerformance = 1;
}

namespace
{
	// 系统排在最前的高性能硬件适配器。没有工厂或全是软件适配器时返回空，调用方再走默认显卡。
	wrl::ComPtr<IDXGIAdapter1> HighPerformanceAdapter_()
	{
		wrl::ComPtr<IDXGIFactory6> factory;
		if (FAILED(CreateDXGIFactory2(0, IID_PPV_ARGS(&factory))))
		{
			return {};
		}
		for (UINT index = 0; index < 8; ++index)
		{
			wrl::ComPtr<IDXGIAdapter1> adapter;
			if (FAILED(factory->EnumAdapterByGpuPreference(
				index,
				DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE,
				IID_PPV_ARGS(&adapter))))
			{
				break;
			}
			DXGI_ADAPTER_DESC1 desc{};
			if (FAILED(adapter->GetDesc1(&desc)))
			{
				continue;
			}
			if (desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE)
			{
				continue;
			}
			return adapter;
		}
		return {};
	}
}


Graphics::Graphics( HWND hWnd,int width,int height )
	:
	hWnd(hWnd),
	width(width),
	height(height),
	windowWidth(width),
	windowHeight(height)
{
	DXGI_SWAP_CHAIN_DESC sd = {};
	sd.BufferDesc.Width = width;
	sd.BufferDesc.Height = height;
	sd.BufferDesc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
	sd.BufferDesc.RefreshRate.Numerator = 0;
	sd.BufferDesc.RefreshRate.Denominator = 0;
	sd.BufferDesc.Scaling = DXGI_MODE_SCALING_UNSPECIFIED;
	sd.BufferDesc.ScanlineOrdering = DXGI_MODE_SCANLINE_ORDER_UNSPECIFIED;
	sd.SampleDesc.Count = 1;
	sd.SampleDesc.Quality = 0;
	sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
	sd.BufferCount = 1;
	sd.OutputWindow = hWnd;
	sd.Windowed = TRUE;
	sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;
	sd.Flags = 0;

	UINT swapCreateFlags = 0u;
#ifndef NDEBUG
	swapCreateFlags |= D3D11_CREATE_DEVICE_DEBUG;
#endif

	// for checking results of d3d functions
	HRESULT hr = E_FAIL;

	// 指定了适配器时驱动类型必须是 UNKNOWN。这张卡建不成设备和交换链时，再退回默认显卡。
	wrl::ComPtr<IDXGIAdapter1> adapter = HighPerformanceAdapter_();
	if (adapter)
	{
		hr = D3D11CreateDeviceAndSwapChain(
			adapter.Get(),
			D3D_DRIVER_TYPE_UNKNOWN,
			nullptr,
			swapCreateFlags,
			nullptr,
			0,
			D3D11_SDK_VERSION,
			&sd,
			&pSwap,
			&pDevice,
			nullptr,
			&pContext
		);
	}
	if (FAILED(hr))
	{
		GFX_THROW_INFO( D3D11CreateDeviceAndSwapChain(
			nullptr,
			D3D_DRIVER_TYPE_HARDWARE,
			nullptr,
			swapCreateFlags,
			nullptr,
			0,
			D3D11_SDK_VERSION,
			&sd,
			&pSwap,
			&pDevice,
			nullptr,
			&pContext
		) );
	}

	// gain access to texture subresource in swap chain (back buffer)
	wrl::ComPtr<ID3D11Texture2D> pBackBuffer;
	GFX_THROW_INFO(pSwap->GetBuffer(0, __uuidof(ID3D11Texture2D), &pBackBuffer));
	pTarget = std::shared_ptr<Bind::RenderTarget>{ new Bind::OutputOnlyRenderTarget(*this,pBackBuffer.Get()) };

	pMasterDepth = std::make_shared<Bind::OutputOnlyDepthStencil>(*this, width, height);

	// viewport always fullscreen (for now)
	D3D11_VIEWPORT vp;
	vp.Width = (float)width;
	vp.Height = (float)height;
	vp.MinDepth = 0.0f;
	vp.MaxDepth = 1.0f;
	vp.TopLeftX = 0.0f;
	vp.TopLeftY = 0.0f;
	pContext->RSSetViewports(1u, &vp);
	
	// init imgui d3d impl
	ImGui_ImplDX11_Init( pDevice.Get(),pContext.Get() );
}

Graphics::~Graphics()
{
	ImGui_ImplDX11_Shutdown();
}

void Graphics::EndFrame()
{
	// imgui frame end
	if( imguiEnabled )
	{
		ImGui::Render();
		ImGui_ImplDX11_RenderDrawData( ImGui::GetDrawData() );
	}

	HRESULT hr;
#ifndef NDEBUG
	infoManager.Set();
#endif
	if( FAILED( hr = pSwap->Present( 1u,0u ) ) )
	{
		if( hr == DXGI_ERROR_DEVICE_REMOVED )
		{
			throw GFX_DEVICE_REMOVED_EXCEPT( pDevice->GetDeviceRemovedReason() );
		}
		else
		{
			throw GFX_EXCEPT( hr );
		}
	}
}

void Graphics::BeginFrame() noexcept
{
	// imgui begin frame
	if( imguiEnabled )
	{
		ImGui_ImplDX11_NewFrame();
		ImGui_ImplWin32_NewFrame();
		ImGui::NewFrame();
	}

	// pNullTex 是空的着色器资源。上一帧还绑在像素着色器上的贴图，这一帧不能再拿去当深度目标。
	ID3D11ShaderResourceView* const pNullTex = nullptr;
	pContext->PSSetShaderResources(0, 1, &pNullTex); // 全屏输入
	pContext->PSSetShaderResources(3, 1, &pNullTex); // 旧的单张立方体阴影
	pContext->PSSetShaderResources(4, 1, &pNullTex); // 平行光深度图
	pContext->PSSetShaderResources(5, 1, &pNullTex); // 点光源立方体深度数组
}

void Graphics::DrawIndexed( UINT count ) noxnd
{
	GFX_THROW_INFO_ONLY( pContext->DrawIndexed( count,0u,0u ) );
}

void Graphics::DrawIndexed( UINT count,UINT startIndex,INT baseVertex ) noxnd
{
	GFX_THROW_INFO_ONLY( pContext->DrawIndexed( count,startIndex,baseVertex ) );
}

void Graphics::DrawIndexedInstanced( UINT count,UINT instanceCount ) noxnd
{
	GFX_THROW_INFO_ONLY( pContext->DrawIndexedInstanced( count,instanceCount,0u,0,0u ) );
}

void Graphics::SetProjection( DirectX::FXMMATRIX proj ) noexcept
{
	projection = proj;
}

DirectX::XMMATRIX Graphics::GetProjection() const noexcept
{
	return projection;
}

void Graphics::SetCamera( DirectX::FXMMATRIX cam ) noexcept
{
	camera = cam;
}

DirectX::XMMATRIX Graphics::GetCamera() const noexcept
{
	return camera;
}

void Graphics::EnableImgui() noexcept
{
	imguiEnabled = true;
}

void Graphics::DisableImgui() noexcept
{
	imguiEnabled = false;
}

bool Graphics::IsImguiEnabled() const noexcept
{
	return imguiEnabled;
}

UINT Graphics::GetWidth() const noexcept
{
	return width;
}

UINT Graphics::GetHeight() const noexcept
{
	return height;
}

std::shared_ptr<Bind::RenderTarget> Graphics::GetTarget() const noexcept
{
	return pTarget;
}

std::shared_ptr<Bind::DepthStencil> Graphics::GetMasterDepth() const noexcept
{ 
	return pMasterDepth; 
}

void Graphics::UpdateViewport() noexcept
{
	// Calculate the scaling (preserving the original aspect ratio)
	float aspectRatio = (float)width / (float)height;
	float windowAspectRatio = (float)windowWidth / (float)windowHeight;

	float viewportWidth, viewportHeight;
	float viewportX, viewportY;

	if( windowAspectRatio > aspectRatio )
	{
		// if wider, black borders at the top and bottom
		viewportHeight = (float)windowHeight;
		viewportWidth = viewportHeight * aspectRatio;
		viewportX = (windowWidth - viewportWidth) * 0.5f;
		viewportY = 0.0f;
	}
	else
	{
		// if higher, black borders on the left and right
		viewportWidth = (float)windowWidth;
		viewportHeight = viewportWidth / aspectRatio;
		viewportX = 0.0f;
		viewportY = (windowHeight - viewportHeight) * 0.5f;
	}

	// update the viewport to enable letterboxing
	D3D11_VIEWPORT vp{};
	vp.Width = viewportWidth;
	vp.Height = viewportHeight;
	vp.TopLeftX = viewportX;
	vp.TopLeftY = viewportY;
	vp.MinDepth = 0.0f;
	vp.MaxDepth = 1.0f;

	mainViewport = vp;
	pContext->RSSetViewports( 1u, &vp );
}

void Graphics::OnWindowResize(UINT newClientW, UINT newClientH) noexcept
{
	windowWidth = newClientW;
	windowHeight = newClientH;
	ResizeBackbuffer(newClientW, newClientH);

	UpdateViewport();
}

void Graphics::ResizeBackbuffer(UINT newW, UINT newH) noxnd
{
	if (newW == 0 || newH == 0) return;

	// 1) Clears all bindings
	pContext->OMSetRenderTargets(0, nullptr, nullptr);
	// Unbind shaders
	ID3D11ShaderResourceView* nullSRV[16] = {};
	pContext->VSSetShaderResources(0, 16, nullSRV);
	pContext->PSSetShaderResources(0, 16, nullSRV);
	pContext->GSSetShaderResources(0, 16, nullSRV);
	pContext->CSSetShaderResources(0, 16, nullSRV);
	pContext->Flush();

	// 2) Release old backbuffer RTV
	if (auto* pOut = dynamic_cast<Bind::OutputOnlyRenderTarget*>(pTarget.get()))
	{
		pOut->ReleaseView();
	}

	// 3) ResizeBuffers
	GFX_THROW_INFO_ONLY(pSwap->ResizeBuffers(0, newW, newH, DXGI_FORMAT_UNKNOWN, 0));

	// 4) Get new backbuffer
	Microsoft::WRL::ComPtr<ID3D11Texture2D> pBackBuffer;
	GFX_THROW_INFO_ONLY(pSwap->GetBuffer(0, __uuidof(ID3D11Texture2D), (void**)&pBackBuffer));

	// 5) Rebuild RTV
	if (auto* pOut = dynamic_cast<Bind::OutputOnlyRenderTarget*>(pTarget.get()))
	{
		pOut->Reset(*this, pBackBuffer.Get());
	}

	// 6) Rebuilde the DepthStencil
	if (auto pDS = std::dynamic_pointer_cast<Bind::OutputOnlyDepthStencil>(pMasterDepth))
	{
		pDS->Reset(*this, newW, newH);
	}
}

void Graphics::SetViewportFull(UINT w, UINT h) noexcept
{
	D3D11_VIEWPORT vp{};
	vp.Width = (float)w;
	vp.Height = (float)h;
	vp.MinDepth = 0.0f;
	vp.MaxDepth = 1.0f;
	vp.TopLeftX = 0.0f;
	vp.TopLeftY = 0.0f;
	pContext->RSSetViewports(1u, &vp);
}

void Graphics::ClearPixelShaderResourceRange( UINT startSlot,UINT count ) noexcept
{
	if (count == 0u)
	{
		return;
	}
	ID3D11ShaderResourceView* nullSrv[16]{};
	const UINT n = std::min( count,16u );
	pContext->PSSetShaderResources( startSlot,n,nullSrv );
}

void Graphics::SetViewportForRenderTarget(const Bind::RenderTarget& rt) noexcept
{
	// backbuffer: letterbox, offscreen: full RT
	if (&rt == GetTarget().get())
	{
		UpdateViewport();
	}
	else
	{
		SetViewportFull(rt.GetWidth(), rt.GetHeight());
	}
}

// Graphics exception stuff
Graphics::HrException::HrException( int line,const char* file,HRESULT hr,std::vector<std::string> infoMsgs ) noexcept
	:
	Exception( line,file ),
	hr( hr )
{
	// join all info messages with newlines into single string
	for( const auto& m : infoMsgs )
	{
		info += m;
		info.push_back( '\n' );
	}
	// remove final newline if exists
	if( !info.empty() )
	{
		info.pop_back();
	}
}

const char* Graphics::HrException::what() const noexcept
{
	std::ostringstream oss;
	oss << GetType() << std::endl
		<< "[Error Code] 0x" << std::hex << std::uppercase << GetErrorCode()
		<< std::dec << " (" << (unsigned long)GetErrorCode() << ")" << std::endl
		<< "[Error String] " << GetErrorString() << std::endl
		<< "[Description] " << GetErrorDescription() << std::endl;
	if( !info.empty() )
	{
		oss << "\n[Error Info]\n" << GetErrorInfo() << std::endl << std::endl;
	}
	oss << GetOriginString();
	whatBuffer = oss.str();
	return whatBuffer.c_str();
}

const char* Graphics::HrException::GetType() const noexcept
{
	return "Graphics Exception";
}

HRESULT Graphics::HrException::GetErrorCode() const noexcept
{
	return hr;
}

std::string Graphics::HrException::GetErrorString() const noexcept
{
	return HrToName(hr);
}

std::string Graphics::HrException::GetErrorDescription() const noexcept
{
	return HrToDescription(hr);
}

std::string Graphics::HrException::GetErrorInfo() const noexcept
{
	return info;
}


const char* Graphics::DeviceRemovedException::GetType() const noexcept
{
	return "Graphics Exception [Device Removed] (DXGI_ERROR_DEVICE_REMOVED)";
}
Graphics::InfoException::InfoException( int line,const char * file,std::vector<std::string> infoMsgs ) noexcept
	:
	Exception( line,file )
{
	// join all info messages with newlines into single string
	for( const auto& m : infoMsgs )
	{
		info += m;
		info.push_back( '\n' );
	}
	// remove final newline if exists
	if( !info.empty() )
	{
		info.pop_back();
	}
}


const char* Graphics::InfoException::what() const noexcept
{
	std::ostringstream oss;
	oss << GetType() << std::endl
		<< "\n[Error Info]\n" << GetErrorInfo() << std::endl << std::endl;
	oss << GetOriginString();
	whatBuffer = oss.str();
	return whatBuffer.c_str();
}

const char* Graphics::InfoException::GetType() const noexcept
{
	return "Graphics Info Exception";
}

std::string Graphics::InfoException::GetErrorInfo() const noexcept
{
	return info;
}