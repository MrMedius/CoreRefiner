#include "../Common/Time_PS.hlsli"

// 方向是世界空间里从原点指向这一点。星星钉在这个方向上，不跟瓣片转。

static const float kPi = 3.14159265f;
// 角速度。最慢 0.05f, 最快 0.25f。越近转得越快，远处几乎不动。
static const float kSlow = 0.05f;
static const float kFast = 0.15f;
// 格子 128。远处大约一半格子有星，数量接近星海的一半。半径仍是 0.12，点比星海略小。
static const float kScale = 128.0f;
static const float kRadius = 0.16f;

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

// 绕单位轴转一个角。长度不变，所以缝两侧是连续的。
float3 Spin(float3 v, float3 axis, float angle)
{
    const float s = sin(angle);
    const float c = cos(angle);
    return v * c + cross(axis, v) * s + axis * dot(axis, v) * (1.0f - c);
}

// 三线性噪点。
float Noise(float3 p)
{
    const float3 cell = floor(p);
    const float3 f = frac(p);
    const float3 u = f * f * (3.0f - 2.0f * f);
    const float n000 = Hash(cell);
    const float n100 = Hash(cell + float3(1.0f, 0.0f, 0.0f));
    const float n010 = Hash(cell + float3(0.0f, 1.0f, 0.0f));
    const float n110 = Hash(cell + float3(1.0f, 1.0f, 0.0f));
    const float n001 = Hash(cell + float3(0.0f, 0.0f, 1.0f));
    const float n101 = Hash(cell + float3(1.0f, 0.0f, 1.0f));
    const float n011 = Hash(cell + float3(0.0f, 1.0f, 1.0f));
    const float n111 = Hash(cell + float3(1.0f, 1.0f, 1.0f));
    const float x00 = lerp(n000, n100, u.x);
    const float x10 = lerp(n010, n110, u.x);
    const float x01 = lerp(n001, n101, u.x);
    const float x11 = lerp(n011, n111, u.x);
    return lerp(lerp(x00, x10, u.y), lerp(x01, x11, u.y), u.z);
}

// 星团中心。经纬度都是连续的正弦，半径是 1，不会跳。
float3 Center(float time)
{
    // 经度一直往前，再晃一下。0 在 +Z，增大转向 +X。
    const float lon = time * 0.12f + 0.7f * sin(time * 0.31f);
    // 两项正弦，幅度加起来是 1。纬度因此落在正负 90 度里。
    const float lat = asin(0.75f * sin(time * 0.19f) + 0.25f * sin(time * 0.47f));
    const float cl = cos(lat);
    return float3(cl * sin(lon), sin(lat), cl * cos(lon));
}

// 有星就返回闪烁亮度。半径是格子里的大小。
float StarAt(float3 sampleDir, float threshold, float salt)
{
    const float3 cell = floor(sampleDir * kScale);
    const float3 local = frac(sampleDir * kScale);
    const float pick = Hash(cell + salt);
    const float3 at = Hash3(cell + salt * 2.0f);
    if (pick <= threshold || length(local - at) >= kRadius)
    {
        return 0.0f;
    }
    // 每颗星自己的相位。哈希高的闪得快一些。
    const float phase = Hash(cell + salt + 4.0f) * (2.0f * kPi);
    const float rate = lerp(2.5f, 8.0f, Hash(cell + salt + 5.0f));
    return 0.25f + 0.75f * (0.5f + 0.5f * sin(totalTime * rate + phase));
}

// worldPos 是世界坐标。totalTime 是累计秒数，来自 b1。
float4 main(float3 worldPos : WorldPos) : SV_Target
{
    const float len2 = dot(worldPos, worldPos);
    const float3 dir = len2 > 1e-8f ? worldPos * rsqrt(len2) : float3(0.0f, 1.0f, 0.0f);
    const float3 center = Center(totalTime);

    // 噪点把南北扭成色斑。北是亮红，南是暗红。色斑不跟着星星转。
    const float up = saturate(dir.y * 0.5f + 0.5f);
    const float grade = saturate(up + (Noise(dir * 3.5f) - 0.5f) * 0.85f);
    const float3 bright = float3(0.36f, 0.02f, 0.06f);
    const float3 dark = float3(0.04f, 0.004f, 0.012f);
    const float3 sky = lerp(dark, bright, grade);
    
    // 夹角 0 在中心。越近转得越快，对面几乎不动。
    const float near = saturate(1.0f - acos(clamp(dot(dir, center), -1.0f, 1.0f)) / kPi);
    const float omega = lerp(kSlow, kFast, near * near * near);
    const float3 home = Spin(dir, center, -totalTime * omega);
    // 中心更密。远处阈值 0.5，大约一半格子有星。
    const float threshold = lerp(0.15f, 0.5f, saturate(1.0f - near));
    const float star = StarAt(home, threshold, 3.0f);
    return float4(sky + star.xxx, 1.0f);
}
