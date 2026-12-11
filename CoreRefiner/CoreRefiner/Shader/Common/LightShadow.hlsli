// 平行光阴影。深度图在像素 t4，比较采样器在 s1，矩阵在像素 b3。
// 点光源阴影。立方体数组在像素 t5，常数在像素 b5。比较采样器和平行光共用 s1。
Texture2D dirShadowMap : register(t4);
TextureCubeArray pointShadowMap : register(t5);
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

// 点光源阴影的近远平面、偏差和镜头轴向。和 C++ 的 PointShadowCBuf 逐项对齐，共 64 字节。
cbuffer PointShadowCBuf : register(b5)
{
    float pointNear;
    float pointFar;
    // 沿光线让出的世界距离，单位米。不是直接减掉的深度。
    float pointDepthBias;
    float pointNormalBias;
    // cameraPos 是镜头世界位置。右轴、上轴和顶点着色器同一套，用来把观察空间的灯变回世界坐标。
    float3 cameraPos;
    float cameraPosPad;
    float3 cameraRight;
    float cameraRightPad;
    float3 cameraUp;
    float cameraUpPad;
};

// 观察空间的灯位置变回世界坐标。look 是镜头前方。
float3 PointLightWorldPos(float3 viewLightPos)
{
    const float3 look = cross(cameraRight, cameraUp);
    return cameraPos + viewLightPos.x * cameraRight + viewLightPos.y * cameraUp + viewLightPos.z * look;
}

// outwardNormal 是朝外的法线。lightWorldPos 是这盏灯的世界位置。
// shadowSlot 大于 3（含 0xFFFFFFFF）不查，返回 1。1 是完全照到，0 是完全在阴影里。
float PointShadow(float3 worldPos, float3 outwardNormal, float3 lightWorldPos, uint shadowSlot)
{
    if (shadowSlot > 3u)
    {
        return 1.0f;
    }
    worldPos += outwardNormal * pointNormalBias;
    // 从灯指向采样点。主轴长度就是这一面透视里的观察空间 z。
    const float3 fromLight = worldPos - lightWorldPos;
    const float3 axis = abs(fromLight);
    const float major = max(axis.x, max(axis.y, axis.z));
    if (major < 1e-4f)
    {
        return 1.0f;
    }
    // 和 XMMatrixPerspectiveFovLH 写入深度图的值一致。
    // 深度对距离的导数是 abs(c0) / major^2。离灯越远，同样一米占的深度越小。
    // 按这个导数把世界距离换成深度，靠近壳时偏差会自己变小，不会把球和壳之间的空隙吃掉。
    const float c1 = pointFar / (pointFar - pointNear);
    const float c0 = -pointNear * pointFar / (pointFar - pointNear);
    float refDepth = c1 + c0 / major;
    if (refDepth <= 0.0f || refDepth >= 1.0f)
    {
        return 1.0f;
    }
    const float depthPerMeter = abs(c0) / (major * major);
    refDepth = saturate(refDepth - pointDepthBias * depthPerMeter);
    return pointShadowMap.SampleCmpLevelZero(dirShadowSampler, float4(fromLight, (float)shadowSlot), refDepth);
}