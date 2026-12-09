#include "../Common/Transform.hlsli"

struct VSOut
{
    // 世界坐标。点阴影用它查立方体深度。
    float3 worldPos : WorldPos;
    // 观察空间位置。点光源的距离在这里算。
    float3 viewPos : ViewPos;
    // 世界空间法线。阴影采样沿它往外偏。
    float3 worldNormal : WorldNormal;
    // 观察空间法线。和点光的前进方向点乘。
    float3 viewNormal : ViewNormal;
    float2 tc : Texcoord;
    float4 pos : SV_Position;
};

// pos 是模型空间顶点。n 是平面法线，朝模型 -Z。tc 是画布坐标。
VSOut main(float3 pos : Position, float3 n : Normal, float2 tc : Texcoord)
{
    VSOut o;
    float3 normal = normalize(n);
    o.pos = mul(float4(pos, 1.0f), modelViewProj);
    o.worldPos = mul(float4(pos, 1.0f), model).xyz;
    o.viewPos = mul(float4(pos, 1.0f), modelView).xyz;
    
    o.worldNormal = mul(normal, (float3x3)model);
    o.viewNormal = mul(normal, (float3x3)modelView);
    
    o.tc = tc;
    return o;
}
