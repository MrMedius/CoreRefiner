// 材质色。像素 b0。
cbuffer CBuf : register(b0)
{
    float3 materialColor;
};

float4 main() : SV_Target
{
    return float4(materialColor, 1.0f);
}