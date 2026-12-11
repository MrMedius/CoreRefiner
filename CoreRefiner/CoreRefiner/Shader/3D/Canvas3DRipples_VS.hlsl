#include "../Common/Transform.hlsli"

struct VSOut
{
    float2 tc : Texcoord;
    float2 tc_Org : OriginalTexcoord;
    float4 pos : SV_Position;
};

// n 来自 Plane::Make。波纹像素着色器不用法线，输入布局却必须带上它。
VSOut main(float3 pos : Position, float3 n : Normal, float2 tc : Texcoord)
{
    VSOut o;
    o.pos = mul(float4(pos, 1.0f), modelViewProj);
    // 和 Canvas2DRipples_VS 一样：tc 以中心为 0，tc_Org 留给贴图采样。
    o.tc = tc - 0.5f;
    o.tc_Org = tc;
    return o;
}
