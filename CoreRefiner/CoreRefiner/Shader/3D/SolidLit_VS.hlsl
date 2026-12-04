#include "../Common/Transform.hlsli"

struct VSOut
{
    // 世界坐标。像素着色器用相邻像素的差求这一面的法线。
    float3 worldPos : WorldPos;
    // 裁剪坐标。交给光栅器。
    float4 clipPos : SV_Position;
};

// pos 是模型空间的顶点。clipPos 交给光栅器，worldPos 交给像素着色器。
VSOut main(float3 pos : Position)
{
    VSOut o;
    o.clipPos = mul(float4(pos, 1.0f), modelViewProj);
    o.worldPos = mul(float4(pos, 1.0f), model).xyz;
    return o;
}