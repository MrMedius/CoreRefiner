Texture2D maskTex : register(t0);
SamplerState maskSampler : register(s0);

// mask 是整团共用的圆。圆外是 0，圆心是 1，边上接近 0。
// fade 是这颗自己的亮度。颜色是白的。
float4 main(float2 tc : Texcoord, float fade : Fade) : SV_Target
{
    const float mask = maskTex.Sample(maskSampler, tc).a;
    // 先丢掉圆外和已经淡到几乎没有的像素。
    clip(mask - 0.1);
    return float4(1.0, 1.0, 1.0, fade * mask);
}
