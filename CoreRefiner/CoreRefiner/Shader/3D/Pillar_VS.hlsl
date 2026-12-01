#include "../Common/Transform.hlsli"

struct VSOut
{
    float3 viewPos : TEXCOORD0;
    float3 viewNormal : TEXCOORD1;
    float4 pos : SV_Position;
};

// pos 是单位圆柱上的模型位置。侧面法线取水平径向，盖子圆心取上下。
// viewPos、viewNormal 在视线空间。摄像机在这个空间的原点。
VSOut main(float3 pos : Position)
{
    VSOut output;
    
    float3 radial = float3(pos.x, 0.0f, pos.z);
    float len2 = dot(radial, radial);
    
    float3 normal = len2 > 1e-6 ? radial * rsqrt(len2) : float3(0.0f, sign(pos.y), 0.0f);
    
    output.viewPos = mul(float4(pos, 1.0f), modelView).xyz;
    output.viewNormal = mul(float4(normal, 0.0f), modelView).xyz;
    output.pos = mul(float4(pos, 1.0f), modelViewProj);
    return output;
}
