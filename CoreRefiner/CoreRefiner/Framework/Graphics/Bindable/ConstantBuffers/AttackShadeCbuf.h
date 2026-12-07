#pragma once
#include "ConstantBuffers.h"
#include <cstdint>
#include <vector>

namespace Bind
{
    class AttackShadeCbuf : public CloningBindable
    {
    public:
        // 上传给像素着色器的颜色编号。ids 在前，count 在后。
        // 末尾 3 个 uint 把缓冲补到 16 字节的倍数，不参与着色。共 1040 字节。
        struct ShadeData
        {
            // 按写入顺序排列的颜色编号。超出 256 的部分不上传。
            std::uint32_t ids[256]{};
            // 这次上传的条数。0 表示没有条纹。
            std::uint32_t count{ 0 };
            // 补齐到 16 字节。放在编号前面也要补同样的 12 字节，总大小不变。
            std::uint32_t padding[3]{};
        };

        // slot 是像素寄存器。默认 b11，和 AttackShade.hlsli 一致。
        AttackShadeCbuf(Graphics& gfx, UINT slot = 11u);
        // 清掉这一发已经记下的全部颜色编号。
        void ClearColorIds() noexcept { ids_.clear(); }
        // 按写入顺序再追加一个颜色编号。colorId 为 0 是灰，1 是白，2 是黑。
        void AppendColorId(std::uint32_t colorId) { ids_.push_back(colorId); }
        void Bind(Graphics& gfx) noxnd override;
        std::unique_ptr<CloningBindable> Clone() const noexcept override;
    protected:
        void UpdateBindImpl(Graphics& gfx, const ShadeData& data) noxnd;
    private:
        // 所有攻击共用的像素常量缓冲。每发 Bind 前把自己的编号写进去。寄存器 b11。
        static std::unique_ptr<PixelConstantBuffer<ShadeData>> pPcbuf;
        // 这一发按写入顺序记下的全部颜色编号。着色器只取前 256 个。
        std::vector<std::uint32_t> ids_;
    };

    // 一颗外形自己的透明度。编号在 AttackShadeCbuf 里，不放这里。
    class AttackOpacityCbuf : public CloningBindable
    {
    public:
        // 和攻击像素着色器的 AttackOpacity 对齐。共 16 字节。
        struct OpacityData
        {
            // 这一颗外形的透明度。1 不透明。
            float opacity{ 1.0f };
            // 补齐到 16 字节，不参与着色。
            float padding[3]{};
        };

        // slot 是像素寄存器。默认 b12，和 Attack_PS 的透明度一致。
        AttackOpacityCbuf(Graphics& gfx, UINT slot = 12u);
        // opacity 是这一颗外形的透明度。1 不透明。
        void SetOpacity(float opacity) noexcept { opacity_ = opacity; }
        void Bind(Graphics& gfx) noxnd override;
        std::unique_ptr<CloningBindable> Clone() const noexcept override;
    private:
        void UpdateBindImpl(Graphics& gfx, const OpacityData& data) noxnd;
        // 所有外形共用的像素常量缓冲。每颗 Bind 前把自己的透明度写进去。寄存器 b12。
        static std::unique_ptr<PixelConstantBuffer<OpacityData>> pPcbuf;
        // 这一颗外形的透明度。默认不透明。
        float opacity_{ 1.0f };
    };
}