#include "../Common/Time_PS.hlsli"

Texture2D tex : register(t0);
SamplerState splr : register(s0);

// 和 Canvas2DRipples_PS 同一份参数。像素 b11。时间在 b1。
cbuffer UiBackgroundParamsCBuf : register(b11)
{
    float4 bgColor;
    float4 ringColor;
    float period;
    float thickness;
    float ringCount;
    float aspect;
};

float RingWeight(float dist, float radius, float thick)
{
    float d = abs(dist - radius);
    return saturate(1.0 - d / max(thick, 1e-5));
}

// 点阴影只有深度。丢掉的规则和颜色那张波纹着色器一样，不写出颜色。
// 贴图透明、跑出矩形、没被圈扫到，都不写深度。
void main(float2 tc : Texcoord, float2 tc_Org : OriginalTexcoord)
{
    float4 col = tex.Sample(splr, tc_Org);
    if (col.a < 0.1)
        discard;

    float2 p = tc * float2(aspect, 1.0);
    float dist = length(p);
    if (abs(tc.x) > 0.5 || abs(tc.y) > 0.5)
        discard;

    const float maxRadius = 0.5 * sqrt(aspect * aspect + 1.0);

    float ringSum = 0.0;
    [loop]
    for (int i = 0; i < (int)ringCount; ++i)
    {
        float phase = (float)i / max(ringCount, 1.0);
        float t = frac(totalTime / max(period, 1e-3) + phase);
        float radius = t * maxRadius;
        ringSum = max(ringSum, RingWeight(dist, radius, thickness));
    }

    col = ringSum > 0.0 ? ringColor : bgColor;
    if (col.a < 0.1)
        discard;
}
