#include "AttackShadeCbuf.h"
#include <cassert>

static_assert(sizeof(Bind::AttackShadeCbuf::ShadeData) == 1040);
static_assert(sizeof(Bind::AttackOpacityCbuf::OpacityData) == 16);

namespace Bind
{
    AttackShadeCbuf::AttackShadeCbuf(Graphics& gfx, UINT slot)
    {
        // 缓冲只建一次。slot 是像素着色器寄存器号，编号在 b11。
        if (!pPcbuf)
        {
            pPcbuf = std::make_unique<PixelConstantBuffer<ShadeData>>(gfx, ShadeData{}, slot);
        }
    }

    void AttackShadeCbuf::Bind(Graphics& gfx) noxnd
    {
        // uploadCount 是这次实际上传的条数，最多 256。
        constexpr std::size_t kUploadMax = 256u;
        const std::size_t uploadCount = (ids_.size() < kUploadMax) ? ids_.size() : kUploadMax;

        ShadeData data{};
        data.count = static_cast<std::uint32_t>(uploadCount);
        for (std::size_t i = 0; i < uploadCount; ++i)
        {
            data.ids[i] = ids_[i];
        }

        UpdateBindImpl(gfx, data);
    }

    std::unique_ptr<CloningBindable> AttackShadeCbuf::Clone() const noexcept
    {
        return std::make_unique<AttackShadeCbuf>(*this);
    }

    void AttackShadeCbuf::UpdateBindImpl(Graphics& gfx, const ShadeData& data) noxnd
    {
        assert(pPcbuf != nullptr);
        pPcbuf->Update(gfx, data);
        pPcbuf->Bind(gfx);
    }

    std::unique_ptr<PixelConstantBuffer<AttackShadeCbuf::ShadeData>> AttackShadeCbuf::pPcbuf;

    AttackOpacityCbuf::AttackOpacityCbuf(Graphics& gfx, UINT slot)
    {
        // 缓冲只建一次。slot 是像素着色器寄存器号，透明度在 b12。
        if (!pPcbuf)
        {
            pPcbuf = std::make_unique<PixelConstantBuffer<OpacityData>>(gfx, OpacityData{}, slot);
        }
    }

    void AttackOpacityCbuf::Bind(Graphics& gfx) noxnd
    {
        OpacityData data{};
        data.opacity = opacity_;
        UpdateBindImpl(gfx, data);
    }

    std::unique_ptr<CloningBindable> AttackOpacityCbuf::Clone() const noexcept
    {
        return std::make_unique<AttackOpacityCbuf>(*this);
    }

    void AttackOpacityCbuf::UpdateBindImpl(Graphics& gfx, const OpacityData& data) noxnd
    {
        assert(pPcbuf != nullptr);
        pPcbuf->Update(gfx, data);
        pPcbuf->Bind(gfx);
    }

    std::unique_ptr<PixelConstantBuffer<AttackOpacityCbuf::OpacityData>> AttackOpacityCbuf::pPcbuf;
}
