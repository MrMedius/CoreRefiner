// 这一发的颜色编号。像素 b11。球和拖尾共用。ids 在前，count 在后。
// 末尾的 padding 补齐到 16 字节，不参与着色。放在 count 前面也省不掉这 12 字节。
cbuffer AttackShade : register(b11)
{
    uint4 ids[64];
    uint count;
    uint3 padding;
};

// 颜色表。下标 0 是灰，1 是白，2 是黑。
static const float3 kShadeColors[3] =
{
    float3(0.5f, 0.5f, 0.5f),
    float3(1.0f, 1.0f, 1.0f),
    float3(0.0f, 0.0f, 0.0f),
};

// colorId 是颜色编号。1 取白，2 取黑，其余取灰。
float3 ColorOf(uint colorId)
{
    float3 color = kShadeColors[0];
    if (colorId == 1u)
    {
        color = kShadeColors[1];
    }
    else if (colorId == 2u)
    {
        color = kShadeColors[2];
    }
    return color;
}

// index 是条纹序号。从 ids 里取出这一条的颜色编号。
uint IdAt(uint index)
{
    uint4 pack = ids[index >> 2];
    uint lane = index & 3u;
    uint colorId = pack.x;
    if (lane == 1u)
    {
        colorId = pack.y;
    }
    else if (lane == 2u)
    {
        colorId = pack.z;
    }
    else if (lane == 3u)
    {
        colorId = pack.w;
    }
    return colorId;
}
