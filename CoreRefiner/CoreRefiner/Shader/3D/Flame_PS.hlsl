Texture2D maskTex : register(t0);
SamplerState maskSampler : register(s0);

// mask 是整团共用的圆。圆外是 0，圆心是 1，边上接近 0。
// color 是这一颗的颜色。fade 是这一颗自己的亮度。
float4 main(float2 tc : Texcoord, float fade : Fade, float4 color : Color0) : SV_Target
{
    const float mask = maskTex.Sample(maskSampler, tc).a;
    // 先丢掉圆外和已经淡到几乎没有的像素。
    clip(mask - 0.1);
    return float4(color.rgb, color.a * fade * mask);
}
