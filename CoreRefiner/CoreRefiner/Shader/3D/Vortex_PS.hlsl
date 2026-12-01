// 贴图坐标裁成圆点。fade 是这颗自己的亮度。颜色是白的。

float4 main(float2 tc : Texcoord, float fade : Fade) : SV_Target
{
    const float2 centered = tc * 2.0 - 1.0;
    const float radius = length(centered);
    clip(1.0 - radius);
    const float alpha = saturate(1.0 - radius) * fade;
    return float4(1.0, 1.0, 1.0, alpha);
}
