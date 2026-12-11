Texture2D tex : register(t0);
SamplerState splr : register(s0);

// 实心标题字。四个输入的顺序和 Canvas3D_VS 一致。
// 只声明 Texcoord 的话，它会落到 0 号寄存器，和顶点阶段的 2 号对不上。
// 只用 tc。不受光，也不读阴影贴图。透明度太低就丢掉，字外不写场景深度。
float4 main(
    float3 viewPos : Position,
    float3 viewNormal : Normal,
    float2 tc : Texcoord,
    float4 shadowHomoPos : ShadowPosition
) : SV_Target
{
    const float4 color = tex.Sample(splr, tc);
    clip(color.a - 0.1f);
    return color;
}
