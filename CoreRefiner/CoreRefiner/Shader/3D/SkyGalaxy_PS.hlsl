#include "../Common/Time_PS.hlsli"

static const float kPi = 3.14159265f;
// 星海的点是格子 48、半径 0.12。角半径按这个来，点才一样小。
static const float kStarAngle = 0.12f / 48.0f;
// 一圈正好三道弯。整数圈，子午线两侧才能接上。
static const float kCycles = 3.0f;

// 把格子坐标收成 0 到 1。
float Hash(float3 p)
{
    return frac(sin(dot(p, float3(127.1, 311.7, 74.7))) * 43758.5453);
}

// 经度格子收进一整圈，缝的两边是同一颗星。
float WrapCell(float x, float count)
{
    float w = fmod(floor(x), count);
    return w < 0.0f ? w + count : w;
}

// 有星就返回闪烁亮度，没有就是 0。半径随格子变密而缩小。
float Star(float alongRad, float offRad, float threshold, float cellsAround, float salt)
{
    const float scale = cellsAround / (2.0f * kPi);
    const float2 uv = float2(alongRad, offRad) * scale;
    const float cellX = WrapCell(uv.x, cellsAround);
    const float cellY = floor(uv.y);
    const float2 local = frac(uv);
    const float3 cell = float3(cellX, cellY, salt);
    const float pick = Hash(cell);
    const float2 at = float2(Hash(cell + float3(0.0f, 0.0f, 1.0f)), Hash(cell + float3(0.0f, 0.0f, 2.0f)));
    if (pick <= threshold || length(local - at) >= kStarAngle * scale)
    {
        return 0.0f;
    }
    // 每颗星自己的相位。哈希高的闪得快一些。
    const float phase = Hash(cell + float3(0.0f, 0.0f, 4.0f)) * (2.0f * kPi);
    const float rate = lerp(2.5f, 8.0f, Hash(cell + float3(0.0f, 0.0f, 5.0f)));
    return 0.25f + 0.75f * (0.5f + 0.5f * sin(totalTime * rate + phase));
}

// worldPos 是世界坐标。totalTime 是累计秒数，来自 b1。
float4 main(float3 worldPos : WorldPos) : SV_Target
{
    const float len2 = dot(worldPos, worldPos);
    const float3 dir = len2 > 1e-8f ? worldPos * rsqrt(len2) : float3(0.0f, 1.0f, 0.0f);
    const float lon = atan2(dir.x, dir.z);
    const float lat = asin(clamp(dir.y, -1.0f, 1.0f));

    // 分层界线不滚动。两道正弦把天空分成三层，缝两侧是同一条线。
    const float edge = 0.03f;
    const float split0 = -0.5f + 0.28f * sin(lon * kCycles);
    const float split1 = 0.45f + 0.28f * sin(lon * kCycles + 2.1f);
    const float layer0 = smoothstep(split0 - edge, split0 + edge, lat);
    const float layer1 = smoothstep(split1 - edge, split1 + edge, lat);
    const float3 dark = float3(0.012f, 0.04f, 0.004f);
    const float3 mid = float3(0.03f, 0.16f, 0.012f);
    const float3 bright = float3(0.06f, 0.36f, 0.02f);
    float3 sky = lerp(dark, mid, layer0);
    sky = lerp(sky, bright, layer1);

    // 经度减小是朝屏幕左侧。时间加在经度上，曲线慢慢向左滚。
    const float along = lon + totalTime * 0.06f;
    const float curve = sin(along * kCycles) * 0.38f;
    const float off = lat - curve;

    // 银河。880 格正好绕一圈，缝上的星星接得上。
    const float river = abs(off) < 0.3f ? Star(along, off, 0.2f, 880.0f, 3.0f) : 0.0f;
    // 周围的游离星。同一角半径，不跟着曲线滚，也会闪。
    const float stray = Star(lon, lat, 0.97f, 300.0f, 9.0f);
    return float4(sky + max(river, stray).xxx, 1.0f);
}
