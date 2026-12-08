#include "../Common/Time_PS.hlsli"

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

// 格子比原来的 128 密。半径按比例放大，星星的角大小不变。
static const float kGrid = 128.0f;
static const float kRadius = 0.16f;
// 四档角速度。慢的在后，快的在前。
static const float kSpeed[5] = { 0.01f, 0.05f, 0.25f, 1.25f, 6.25f };

// want 是 0 到 3。只有落在这一档的格子才画。
float StarLayer(float3 sampleDir, int want)
{
    const float3 cell = floor(sampleDir * kGrid);
    const float3 local = frac(sampleDir * kGrid);
    
    // 0.0 到 1.0。每档的格子数不一样，密度也不一样。   
    const float band = Hash(cell + float3(5.2f, 1.3f, 8.7f));
    int layer = 4;
    if (band < 0.9f)
        layer = 0;
    else if (band < 0.99f)
        layer = 1;
    else if (band < 0.999f)
        layer = 2;
    else if (band < 0.9999f)
        layer = 3;
   
    if (layer != want)
    {
        return 0.0f;
    }
    const float pick = Hash(cell);
    return (pick > 0.01f && length(local - Hash3(cell)) < kRadius) ? 1.0f : 0.0f;
}

// worldPos 是世界坐标。totalTime 是累计秒数，来自 b1。
float4 main(float3 worldPos : WorldPos) : SV_Target
{
    const float len2 = dot(worldPos, worldPos);
    const float3 dir = len2 > 1e-8f ? worldPos * rsqrt(len2) : float3(0.0f, 1.0f, 0.0f);

    // 北极稍亮，南极更暗。都是深蓝。渐层不随时间转。
    const float up = saturate(dir.y * 0.5f + 0.5f);
    const float3 sky = lerp(float3(0.004f, 0.012f, 0.04f), float3(0.02f, 0.06f, 0.36f), up);

    // 四档一起取。渐层不跟着转。
    float star = 0.0f;
    [unroll]
    for (int i = 0; i < 5; ++i)
    {
        star = max(star, StarLayer(Drift(dir, totalTime * kSpeed[i]), i));
    }
    return float4(sky + star.xxx, 1.0f);
}
