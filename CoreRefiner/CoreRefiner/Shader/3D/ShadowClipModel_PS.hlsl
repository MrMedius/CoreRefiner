// 和 ModelClip_PS 的像素 b11 对齐。color 不参与裁切，留着是为了布局一致。
cbuffer ModelClip : register(b11)
{
    float3 centerWorld;
    float radius;
    float4 color;
};

// worldPos 是这一像素的世界位置。球外丢掉，不写深度。
void main(float3 worldPos : TEXCOORD0)
{
    if (distance(worldPos, centerWorld) > radius)
    {
        clip(-1.0);
    }
    // 读一次，避免颜色被当成没用的缓冲项。
    clip(color.a + 1.0);
}
