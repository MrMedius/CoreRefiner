// 四边形被拉长后，这里仍按纹理坐标裁成一头尖的火舌。
// color 已经是这一颗在整团里的颜色。内侧和外侧的差别不在这一张面片上再做一次。
// fade 是这一颗自己的亮度。

float4 main(float2 tc : Texcoord, float fade : Fade, float4 color : Color0) : SV_Target
{
    const float2 centered = tc * 2.0 - 1.0;
    // 横向收一点，竖直方向留下尖头。
    const float radius = length(float2(centered.x * 1.35, centered.y));
    clip(1.0 - radius);

    const float alpha = saturate(1.0 - radius) * color.a * fade;
    return float4(color.rgb, alpha * alpha);
}
