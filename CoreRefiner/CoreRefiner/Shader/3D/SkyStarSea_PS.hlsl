// 方向是世界空间里从原点指向这一点。星星钉在这个方向上，不跟窗转。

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

// worldPos 是世界坐标。
float4 main(float3 worldPos : WorldPos) : SV_Target
{
    const float len2 = dot(worldPos, worldPos);
    const float3 dir = len2 > 1e-8f ? worldPos * rsqrt(len2) : float3(0.0f, 1.0f, 0.0f);

    // 北极稍亮，南极更暗。都是深蓝。
    const float up = saturate(dir.y * 0.5f + 0.5f);
    const float3 sky = lerp(float3(0.004f, 0.012f, 0.04f), float3(0.02f, 0.06f, 0.36f), up);

    // 方向格子。同一格里最多一颗星，位置固定。
    const float3 cell = floor(dir * 48.0f);
    const float3 local = frac(dir * 48.0f);
    const float pick = Hash(cell);
    const float star = (pick > 0.96f && length(local - Hash3(cell)) < 0.12f) ? 1.0f : 0.0f;
    return float4(sky + star.xxx, 1.0f);
}
