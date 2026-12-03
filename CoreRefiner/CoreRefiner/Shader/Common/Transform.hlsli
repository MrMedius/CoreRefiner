// 顶点 b0。每个物体的变换。二维变换用同一号。
cbuffer TransformCBuf : register(b0)
{
    // 变换矩阵。模型空间 -> 视图空间 -> 裁剪空间。
    matrix model;
    // 视图矩阵。视图空间 -> 裁剪空间。
    matrix modelView;
    // 投影矩阵。裁剪空间 -> 裁剪空间。
    matrix modelViewProj;
    // 镜头右轴。和上轴一起把面片转向镜头。
    float3 camRight;
    float pad0;
    // 镜头上轴。
    float3 camUp;
    float pad1;
};

// axis 是面片的长轴。返回垂直于长轴、并且朝向镜头的宽度方向。
float3 BillboardWidth(float3 axis)
{
    const float3 look = cross(camRight, camUp);
    float3 width = cross(look, axis);
    if (dot(width, width) < 1e-4)
    {
        width = cross(camUp, axis);
    }
    return normalize(width);
}