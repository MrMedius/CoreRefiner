#include "../Common/Transform.hlsli"

struct VSOut
{
    // 世界坐标。像素着色器用相邻像素的差求这一面的法线。
    float3 worldPos : WorldPos;
    // 观察空间位置。点光源的视线在这里算。
    float3 viewPos : ViewPos;
    // 世界空间里从顶点指向相机的向量。还没归一化，插值后仍指向相机。
    float3 toEye : ToEye;
    // 模型空间位置。合模线用它，瓣片旋转时线跟着走。
    float3 localPos : LocalPos;
    // 裁剪坐标。交给光栅器。
    float4 clipPos : SV_Position;
};

// pos 是模型空间的顶点。clipPos 交给光栅器，其余交给像素着色器。
VSOut main(float3 pos : Position)
{
    VSOut o;
    o.clipPos = mul(float4(pos, 1.0f), modelViewProj);
    o.worldPos = mul(float4(pos, 1.0f), model).xyz;
    o.viewPos = mul(float4(pos, 1.0f), modelView).xyz;
    // look 是镜头前方。右、上、前构成观察空间的三轴，把 -viewPos 转回世界空间。
    const float3 look = cross(camRight, camUp);
    o.toEye = -o.viewPos.x * camRight - o.viewPos.y * camUp - o.viewPos.z * look;
    o.localPos = pos;
    return o;
}
