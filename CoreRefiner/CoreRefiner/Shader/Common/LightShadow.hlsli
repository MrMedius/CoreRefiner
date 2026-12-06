// 平行光阴影。深度图在像素 t4，比较采样器在 s1，矩阵在像素 b3。
// 点光源阴影常数在像素 b5。采样函数还没写，现在没有着色器读它。
Texture2D dirShadowMap : register(t4);
SamplerComparisonState dirShadowSampler : register(s1);
cbuffer DirShadowCBuf : register(b3)
{
    // 正交视图投影。由阴影 pass 转置后上传。
    matrix lightViewProj;
};
// outwardNormal 是朝外的法线。返回受光比例。1 是完全照到，0 是完全在阴影里。贴图外视为照到。
float DirShadow(float3 worldPos, float3 outwardNormal)
{
    // 深度偏差。避免面片采样到自己的深度。
    const float kDepthBias = 0.001f;
    // 沿朝外法线挪开的世界距离。曲面分面多时，单靠深度偏差仍会把自己判进阴影。
    const float kNormalBias = 0.04f;
    worldPos += outwardNormal * kNormalBias;
    float4 clip = mul(float4(worldPos, 1.0f), lightViewProj);
    float3 ndc = clip.xyz / clip.w;
    // 纹理 v 朝下，裁剪空间 y 朝上，所以 v 要反过来。
    float2 uv = float2(ndc.x * 0.5f + 0.5f, -ndc.y * 0.5f + 0.5f);
    if (uv.x < 0.0f || uv.x > 1.0f || uv.y < 0.0f || uv.y > 1.0f || ndc.z < 0.0f || ndc.z > 1.0f)
    {
        return 1.0f;
    }
    //// 采样深度图。比较采样器会返回 1 或 0，3×3 采样平均。
    //uint width, height;
    //dirShadowMap.GetDimensions(width, height);
    //// 一个纹素在 uv 里的宽高。3×3 采样用它错开。
    //float2 texel = float2(1.0f / max(width, 1u), 1.0f / max(height, 1u));
    //float refDepth = ndc.z - kDepthBias;
    //float sum = 0.0f;
    //int tapCount = 1;
    //[unroll]
    //for (int y = -tapCount; y <= tapCount; ++y)
    //{
    //    [unroll]
    //    for (int x = -1; x <= 1; ++x)
    //    {
    //        float2 tap = uv + float2(x, y) * texel;
    //        sum += dirShadowMap.SampleCmpLevelZero(dirShadowSampler, tap, refDepth);
    //    }
    //}
    //return sum / 9.0f;
    
    // 一次比较。边缘停在一个纹素上。
    return dirShadowMap.SampleCmpLevelZero(dirShadowSampler, uv, ndc.z - kDepthBias);
}

// 点光源阴影的近远平面和偏差。和 C++ 的 PointShadowCBuf 逐项对齐，共 16 字节。
cbuffer PointShadowCBuf : register(b5)
{
    float pointNear;
    float pointFar;
    float pointDepthBias;
    float pointNormalBias;
};