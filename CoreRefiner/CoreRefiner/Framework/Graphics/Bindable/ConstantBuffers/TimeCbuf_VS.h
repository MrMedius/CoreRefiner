#pragma once
#include "ConstantBuffers.h"
#include "Bindable.h"
#include "TimeCodex.h"

namespace Bind
{
    class TimeCbuf_VS : public Bindable
    {
    public:
        // slot 是顶点寄存器。默认 b1，和 Time_VS.hlsli 一致。
        // b0 是变换，b2 是精灵 UV。
        explicit TimeCbuf_VS(Graphics& gfx, UINT slot = 1u);

        void Bind(Graphics& gfx) noxnd override;

    private:
        static std::unique_ptr<VertexConstantBuffer<TimeData>> pVcbuf;
        UINT slot_;
    };
}
