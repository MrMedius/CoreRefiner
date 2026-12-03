// 材质色，含透明度。像素 b0。
cbuffer CBuf : register(b0)
{
    float4 materialColor;
};

float4 main() : SV_Target
{
    return materialColor;
}
