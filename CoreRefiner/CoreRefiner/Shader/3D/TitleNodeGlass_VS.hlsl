#include "../Common/Transform.hlsli"

struct VSOut
{
    // 视线空间的表面点。轮廓透明度用它。
    float3 viewPos : TEXCOORD0;
    // 视线空间的朝外法线。正对镜头的程度用它。
    float3 viewNormal : TEXCOORD1;
    // 模型空间法线。单位球的位置就是这条法线。左右分色用它的 x。
    float3 localNormal : TEXCOORD2;
    float4 pos : SV_Position;
};

// pos 是单位球上的模型位置，方向就是朝外的法线。
VSOut main(float3 pos : Position)
{
    VSOut o;
    float3 normal = normalize(pos);
    o.viewPos = mul(float4(pos, 1.0f), modelView).xyz;
    o.viewNormal = mul(float4(normal, 0.0f), modelView).xyz;
    o.localNormal = normal;
    o.pos = mul(float4(pos, 1.0f), modelViewProj);
    return o;
}
