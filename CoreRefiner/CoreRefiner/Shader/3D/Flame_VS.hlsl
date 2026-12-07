#include "../Common/Transform.hlsli"
#include "../Common/Time_VS.hlsli"

// head 是火头。velocity 是火头这一帧的速度，单位是世界距离/秒。速度接近 0 时尾迹朝正上。
// size 是整团尺度。count 是这一帧的颗数。layerCount 是从里到外的层数。
// 顶点 b11。镜头轴向在 Transform.hlsli。时间在 b1。
cbuffer FlameState : register(b11)
{
    float3 head;
    float count;
    float3 velocity;
    float size;
    float4 bodyColor;
    float4 coreColor;
    float layerCount;
    float emissive;
    float2 padLayer;
};

// 一颗从火头烧到尽头的秒数。到点后从火头重新开始。
static const float kLife = 0.55;
// 尽头离火头的距离，再乘 size。
static const float kRise = 2.8;
// 中段最外层离中心的距离，再乘 size。根和顶比这窄。
static const float kSpread = 0.85;
// 中段最宽的位置。0 是根，1 是顶。
static const float kBelly = 0.35;
// 根部宽度相对最宽处的比例。
static const float kRoot = 0.3;
// 顶端收束后相对最宽处的比例。
static const float kTip = 0.2;
// 中段火舌的粗细，以及根和顶的粗细，再乘 size。
static const float kSize0 = 0.42;
static const float kSize1 = 0.01;
// 刚出现时的透明度。
static const float kAlpha0 = 0.9;
// 速度低于这个值就当成停着，火舌朝上。
static const float kMoveEpsilon = 0.05;

struct VSOut
{
    float2 tc : Texcoord;
    float fade : Fade;
    float4 color : Color0;
    float glow : Glow;
    float4 pos : SV_Position;
};

// n 是这颗的编号。同一编号每帧得到同一个 0 到 1 的数。
float Hash(float n)
{
    return frac(sin(n) * 43758.5453);
}

// 尾迹方向。停着朝上。移动时就是速度的反方向，粒子沿这条轴散开。
float3 FlowDir(float3 velocity)
{
    const float3 up = float3(0.0, 1.0, 0.0);
    const float speed = length(velocity);
    if (speed < kMoveEpsilon)
    {
        return up;
    }
    return -velocity / speed;
}

// age 是 0 到 1，根在 0，顶在 1。根窄，中段最宽，顶再收成一缕。
float FlameProfile(float age)
{
    float profile = kTip;
    if (age < kBelly)
    {
        profile = lerp(kRoot, 1.0, age / kBelly);
    }
    else
    {
        const float t = saturate((age - kBelly) / (1.0 - kBelly));
        profile = lerp(1.0, kTip, t);
    }
    return profile;
}

// corner 是共用四边形的角。id 是这一颗的编号。
VSOut main(float3 corner : Position, float2 tc : Texcoord, uint id : SV_InstanceID)
{
    const float safeCount = max(count, 1.0);
    // 0 是刚离开火头，1 是这颗寿命的尽头。颗数把它们错开。
    const float age = frac(totalTime / kLife - (float)id / safeCount);
    const float ang = Hash((float)id + 1.0) * 6.2831853;
    const float reach = sqrt(Hash((float)id + 11.0));
    const float sizeScale = lerp(0.65, 1.35, Hash((float)id + 31.0));
    // 每颗用自己的相位轻轻胀缩，整缕一起跳，而不是整团同时放大。
    const float flick = 1.0 + 0.07 * sin(totalTime * 8.0 + (float)id);
    const float profile = FlameProfile(age) * flick;

    const float3 flow = FlowDir(velocity);
    float3 side = cross(flow, float3(0.0, 1.0, 0.0));
    if (dot(side, side) < 1e-4)
    {
        side = cross(flow, float3(1.0, 0.0, 0.0));
    }
    side = normalize(side);
    const float3 lift = normalize(cross(side, flow));

    // 高度仍从根走到顶。横向铺满这一高度的轮廓，不按层把粒子隔开。
    const float along = age * kRise * size + sin(totalTime * 5.0 + ang) * age * 0.05 * size;
    const float spread = reach * kSpread * size * profile;
    const float fade = kAlpha0 * saturate(1.15 - age);
    const float body = lerp(kSize1, kSize0, profile) * size * sizeScale;
    const float3 radial = side * cos(ang) + lift * sin(ang);
    const float3 center = head + flow * along + radial * spread;

    // 球心是最宽横截面的中心。离它越近越用内侧颜色，越远越用外侧颜色。
    const float3 sphereCenter = head + flow * (kBelly * kRise * size);
    const float dist = length(center - sphereCenter);
    const float toTip = (1.0 - kBelly) * kRise * size;
    const float toEdge = kSpread * size;
    const float maxRadius = max(min(toTip, toEdge), 1e-4);
    const float layers = max(floor(layerCount), 1.0);
    float layer = floor(saturate(dist / maxRadius) * layers);
    layer = min(layer, layers - 1.0);
    const float layerT = (layers <= 1.0) ? 0.0 : (layer / (layers - 1.0));
    const float4 color = lerp(coreColor, bodyColor, layerT);

    // 两边同一个尺度，画布上的圆贴上去还是圆。朝向仍顺着尾迹。
    const float3 width = BillboardWidth(flow);
    const float3 world = center + flow * (corner.y * body) + width * (corner.x * body);

    VSOut output;
    output.pos = mul(float4(world, 1.0f), modelViewProj);
    output.tc = float2(tc.x, 1.0f - tc.y);
    output.fade = fade;
    output.color = color;
    output.glow = emissive;
    return output;
}
