// 旧的阴影矩阵。顶点 b5。新的受光着色器不读这份。
// 步骤 23 起主绘制不再绑定。步骤 26 连同 ShadowCameraCbuf 删除。
cbuffer ShadowTransformCBuf : register(b5)
{
    matrix shadowPos;
};

float4 ToShadowHomoSpace(const in float3 pos, uniform matrix modelTransform)
{
    const float4 world = mul(float4(pos, 1.0f), modelTransform);
    return mul(world, shadowPos);
}