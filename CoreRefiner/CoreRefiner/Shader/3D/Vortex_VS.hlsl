#include "../Common/Transform.hlsli"

// center 是漩涡中心。progress 是 0 到 1 的蓄力进度。count 是这一帧的颗数。
// 顶点 b11。b0 是变换。
cbuffer VortexState : register(b11)
{
    float3 center;
    float progress;
    float count;
    float3 pad;
};

// 旋臂尖端离中心的距离。
static const float kOuter = 4.0;
// 收到火旁边时还留的距离。再近就交给中心的火焰。
static const float kInner = 0.0;
// 一条臂从根转到尖绕过的圈数。
static const float kTurns = 0.85;
// 整团在这一次蓄力里多转的圈数。
static const float kSpin = -0.5;
// 旋臂之间最大的上下倾角，单位弧度。
static const float kPitch = 0.05;
// 同一条臂里，粒子偏离臂心的比例。用来拉开高低。
static const float kScatter = 0.2;
// 外侧和靠近火焰时的半边长。
static const float kSize0 = 0.25;
static const float kSize1 = 0.01;
// 旋臂条数。
static const uint kArmCount = 4u;

struct VSOut
{
    float2 tc : Texcoord;
    float fade : Fade;
    float4 pos : SV_Position;
};

// n 是这颗的编号。同一编号每帧得到同一个 0 到 1 的数。
float Hash(float n)
{
    return frac(sin(n) * 43758.5453);
}

// corner 是共用四边形的角。id 是这一颗的编号。
VSOut main(float3 corner : Position, float2 tc : Texcoord, uint id : SV_InstanceID)
{
    // along 是这颗在旋臂上的位置。0 靠近根，1 在尖端。
    const float along = Hash((float)id + 1.0);
    // 尖端的粒子随着进度滑向根部。
    const float alongNow = along * lerp(1.0, 0.0, progress);
    const float radius = lerp(kInner, kOuter, alongNow);

    const uint armId = id % kArmCount;
    // 这一条臂自己的朝向。yaw 把臂分开，pitch 让它们有的朝上、有的朝下。
    const float armYaw = (float)armId * (6.2831853 / (float)kArmCount);
    const float armPitch = (((float)armId + 0.5) / (float)kArmCount - 0.5) * 2.0 * kPitch;
    const float pitch = armPitch + (Hash((float)id + 13.0) - 0.5) * 0.7;
    const float yawJitter = (Hash((float)id + 17.0) - 0.5) * 0.4;
    const float angle = armYaw + yawJitter + alongNow * kTurns * 6.2831853 + progress * kSpin * 6.2831853;

    // 旋臂的尖端在世界空间的位置。
    const float cp = cos(pitch);
    const float sp = sin(pitch);
    float3 local = float3(cp * cos(angle) * radius, sp * radius, cp * sin(angle) * radius);

    // side 是偏离这条臂的方向。外侧散得开，靠近中心就并拢。
    const float3 radial = local / max(radius, 0.001);
    float3 side = cross(radial, float3(0.0, 1.0, 0.0));
    if (dot(side, side) < 1e-4)
    {
        side = float3(1.0, 0.0, 0.0);
    }
    else
    {
        side = normalize(side);
    }
    local += side * ((Hash((float)id + 23.0) - 0.5) * radius * kScatter);

    //
    const float3 at = center + local;
    const float size = lerp(kSize1, kSize0, alongNow);
    const float3 world = at + camRight * (corner.x * size) + camUp * (corner.y * size);

    VSOut output;
    output.pos = mul(float4(world, 1.0), modelViewProj);
    output.tc = float2(tc.x, 1.0 - tc.y);
    output.fade = saturate(0.2 + alongNow);
    return output;
}
