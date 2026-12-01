#include "../Common/AttackShade.hlsli"

Texture2D tex : register(t0);
SamplerState splr : register(s0);

// n 是这颗的编号。同一编号每帧得到同一个 0 到 1 的数。
float Hash(float n)
{
    return frac(sin(n) * 43758.5453);
}

// shadeId 是这颗的编号。从这一发的 ids 里抽一条，没有编号时用灰色。
float3 ShadeOf(uint shadeId)
{
    float3 color = kShadeColors[0];
    if (count > 0u)
    {
        uint index = (uint)(Hash((float)shadeId + 53.0) * (float)count);
        if (index >= count)
        {
            index = count - 1u;
        }
        color = ColorOf(IdAt(index));
    }
    return color;
}

// 贴图只留菱形遮罩。颜色来自这一发的编号。
float4 main(float2 tc : Texcoord, float fade : Fade, nointerpolation uint shadeId : ShadeId) : SV_Target
{
    const float4 mask = tex.Sample(splr, tc);
    clip(mask.a - 0.1f);
    return float4(ShadeOf(shadeId), mask.a * fade);
}
