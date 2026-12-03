#include "../Common/Time_PS.hlsli"
#include "../Common/AttackShade.hlsli"

// opacity 是这一颗外形的透明度。像素 b12。1 不透明。只给球用。
// opacityPad 补齐到 16 字节，不参与着色。
cbuffer AttackOpacity : register(b12)
{
    float opacity;
    float3 opacityPadding;
};

// 沿模型 +Z 弯出波纹的圈数。
static const float kWaveFrequency = 6.0f;
// 波纹把条纹边界推开的幅度，单位弧度。
static const float kWaveAmplitude = 0.2f;
// 波纹沿模型 +Z 流动的速度，单位弧度每秒。
static const float kTwistSpeed = 30.0f;
// 条纹绕模型 +Z 转的速度，单位圈每秒。
static const float kTurnsPerSecond = 1.0f;
// 外层变淡时，和黑球相同。越大中间越透，实色越贴着轮廓。
static const float kEdgePower = 0.5f;

// modelPos 是模型空间位置。没有条纹时保持灰色。
// 绕模型 +Z 等分并随时间转动，边界再沿 +Z 起波。
float3 ShadeColor(float3 modelPos)
{
    float3 color;
    
    if (count == 0u)
    {
        color = kShadeColors[0];
    }
    else if (count == 1)
    {
        color = ColorOf(IdAt(0u));
    }
    else
    {
        // angle 是绕 +Z 的角度。波浪沿 +Z 把边界推开，并随时间流动。
        float angle = atan2(modelPos.y, modelPos.x);
        angle += sin(modelPos.z * kWaveFrequency + totalTime * kTwistSpeed) * kWaveAmplitude;
        // turns 是落在哪一条上的圈数小数。
        float turns = frac(angle / 6.2831853f + totalTime * kTurnsPerSecond);
        uint slice = (uint)(turns * (float)count);
        if (slice >= count)
        {
            slice = count - 1u;
        }
        color = ColorOf(IdAt(slice));
    }
    
    return color;
}

float Transparency(float3 viewPos, float3 viewNormal)
{
    float alpha = 1.0f;
    if (opacity < 1.0f)
    {
        // facing 越接近 1 越正对镜头。正对处透，轮廓处实。
        float3 normal = normalize(viewNormal);
        float3 toCamera = normalize(-viewPos);
        float facing = saturate(dot(normal, toCamera));
        alpha = pow(1.0f - facing, kEdgePower);
    }
    return alpha;
}

// viewPos、viewNormal 在视线空间。opacity 小于 1 时按视线变淡，等于 1 时整颗不透明。
float4 main(float3 modelPos : TEXCOORD0, float3 viewPos : TEXCOORD1, float3 viewNormal : TEXCOORD2) : SV_Target
{
    return float4(ShadeColor(modelPos), Transparency(viewPos, viewNormal));
}