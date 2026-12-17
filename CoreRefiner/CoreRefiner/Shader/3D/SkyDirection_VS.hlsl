// 顶点 b0。只交出方向，不走物体的位移。像素着色器要的语义是 WorldPos。
cbuffer TransformCBuf : register(b0)
{
    matrix viewProj;
};

struct VSOut
{
    float3 worldPos : WorldPos;
    float4 pos : SV_Position;
};

VSOut main(float3 pos : Position)
{
    VSOut o;
    // 模型空间位置就是方向。平移会让星星从世界原点算起。
    o.worldPos = pos;
    o.pos = mul(float4(pos, 0.0f), viewProj);
    // 深度推到最远，只补还没画过的地方。
    o.pos.z = o.pos.w;
    return o;
}
