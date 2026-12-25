#pragma once
#include "Bindable.h"
#include "BindableCodex.h"
#include "GraphicsThrowMacros.h"

namespace Bind
{
	class Stencil : public Bindable
	{
	public:
		enum class Mode
		{
			Off,
			Write,
			Mask,
			DepthOff,
			DepthOnly,
			DepthReversed,
			DepthFirst, // for skybox render
			DepthEqual,
		};
		Stencil( Graphics& gfx,Mode mode )
			:
			mode( mode )
		{
			D3D11_DEPTH_STENCIL_DESC dsDesc = CD3D11_DEPTH_STENCIL_DESC{ CD3D11_DEFAULT{} };

			if( mode == Mode::Write )
			{
				dsDesc.DepthEnable = FALSE;
				dsDesc.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
				dsDesc.StencilEnable = TRUE;
				dsDesc.StencilWriteMask = 0xFF;
				dsDesc.FrontFace.StencilFunc = D3D11_COMPARISON_ALWAYS;
				dsDesc.FrontFace.StencilPassOp = D3D11_STENCIL_OP_REPLACE;
			}
			else if( mode == Mode::Mask )
			{
				dsDesc.DepthEnable = FALSE;
				dsDesc.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
				dsDesc.StencilEnable = TRUE;
				dsDesc.StencilReadMask = 0xFF;
				dsDesc.FrontFace.StencilFunc = D3D11_COMPARISON_NOT_EQUAL;
				dsDesc.FrontFace.StencilPassOp = D3D11_STENCIL_OP_KEEP;
			}
			else if( mode == Mode::DepthOff )
			{
				dsDesc.DepthEnable = FALSE;
				dsDesc.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
			}
			else if (mode == Mode::DepthOnly)
			{
				dsDesc.DepthEnable = TRUE;
				dsDesc.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
				dsDesc.DepthFunc = D3D11_COMPARISON_LESS_EQUAL;
				dsDesc.StencilEnable = FALSE;
			}
			else if( mode == Mode::DepthReversed )
			{
				dsDesc.DepthFunc = D3D11_COMPARISON_GREATER;
			}
			else if (mode == Mode::DepthFirst)
			{
				dsDesc.DepthFunc = D3D11_COMPARISON_LESS_EQUAL;
				dsDesc.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
			}
			else if (mode == Mode::DepthEqual)
			{
				// 小于等于。预通道写下的深度和这一次相同，上色不能被 LESS 挡掉。
				dsDesc.DepthFunc = D3D11_COMPARISON_LESS_EQUAL;
				dsDesc.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ALL;
			}

			GetDevice( gfx )->CreateDepthStencilState( &dsDesc,&pStencil );
		}
		void Bind( Graphics& gfx ) noxnd override
		{
			INFOMAN_NOHR( gfx );
			GFX_THROW_INFO_ONLY( GetContext( gfx )->OMSetDepthStencilState( pStencil.Get(),0xFF ) );
		}
		static std::shared_ptr<Stencil> Resolve( Graphics& gfx,Mode mode )
		{
			return Codex::Resolve<Stencil>( gfx,mode );
		}
		static std::string GenerateUID( Mode mode )
		{
			using namespace std::string_literals;
			const auto modeName = [mode]() {
				switch( mode ) {
				case Mode::Off:
					return "off"s;
				case Mode::Write:
					return "write"s;
				case Mode::Mask:
					return "mask"s;
				case Mode::DepthOff:
					return "depth-off"s;
				case Mode::DepthReversed:
					return "depth-reversed"s;
				case Mode::DepthOnly:
					return "depth-only"s;
				case Mode::DepthFirst:
					return "depth-first"s;
				case Mode::DepthEqual:
					return "depth-equal"s;
				}
				return "ERROR"s;
			};
			return typeid(Stencil).name() + "#"s + modeName();
		}
		std::string GetUID() const noexcept override
		{
			return GenerateUID( mode );
		}
	private:
		Mode mode;
		Microsoft::WRL::ComPtr<ID3D11DepthStencilState> pStencil;
	};
}