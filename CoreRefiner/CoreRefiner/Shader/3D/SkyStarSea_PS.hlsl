#include "../Common/Time_PS.hlsli"

// 方向是世界空间里从原点指向这一点。星星钉在这个方向上，不跟瓣片转。

// 把格子坐标收成 0 到 1。
float Hash(float3 p)
{
    return frac(sin(dot(p, float3(127.1, 311.7, 74.7))) * 43758.5453);
}

float3 Hash3(float3 p)
{
    return float3(
        Hash(p),
        Hash(p + float3(19.1, 7.3, 3.1)),
        Hash(p + float3(2.3, 11.7, 17.9)));
}

// 绕世界 Y 转一个小角。只用于取星，渐层仍用原来的方向。
float3 Drift(float3 dir, float angle)
{
    const float s = sin(angle);
    const float c = cos(angle);
    return float3(c * dir.x + s * dir.z, dir.y, -s * dir.x + c * dir.z);
}

// worldPos 是世界坐标。totalTime 是累计秒数，来自 b1。
float4 main(float3 worldPos : WorldPos) : SV_Target
{
    const float len2 = dot(worldPos, worldPos);
    const float3 dir = len2 > 1e-8f ? worldPos * rsqrt(len2) : float3(0.0f, 1.0f, 0.0f);

    // 北极稍亮，南极更暗。都是深蓝。渐层不随时间转。
    const float up = saturate(dir.y * 0.5f + 0.5f);
    const float3 sky = lerp(float3(0.004f, 0.012f, 0.04f), float3(0.02f, 0.06f, 0.36f), up);

    // 大约每秒 1 度。星星慢慢挪，整片星海不跟着瓣片转。
    const float3 starDir = Drift(dir, totalTime * 0.0174533f);
    const float3 cell = floor(starDir * 48.0f);
    const float3 local = frac(starDir * 48.0f);
    const float pick = Hash(cell);
    const float star = (pick > 0.96f && length(local - Hash3(cell)) < 0.12f) ? 1.0f : 0.0f;
    return float4(sky + star.xxx, 1.0f);
}
