#include "../Common/Light.hlsli"
#include "../Common/LightShadow.hlsli"

Texture2D tex : register(t0);
SamplerState splr : register(s0);

// 点光漫反射。衰减和 TitleShell_PS 一样，半径处收到 0。没有高光。
float3 PointDiffuse(float3 worldPos, float3 worldNormal, float3 viewNormal, float3 viewPos)
{
    float3 sum = 0.0f;
    [loop]
    for (uint i = 0; i < lightCount; ++i)
    {
        float3 toLight = lights[i].viewLightPos - viewPos;
        float dist2 = dot(toLight, toLight);
        float radius = lights[i].radius;
        if (dist2 > radius * radius || dist2 < 1e-8f)
        {
            continue;
        }
        float invDist = rsqrt(dist2);
        float dist = dist2 * invDist;
        float denom = lights[i].attConst + lights[i].attLin * dist + lights[i].attQuad * dist2;
        if (denom <= 1e-8f)
        {
            continue;
        }
        float atten = 1.0f / denom;
        const float edge = saturate(1.0f - dist / radius);
        atten *= edge * edge;
        float3 pointRay = -toLight * invDist;
        // 平面只有一面法线。越过灯之后点乘变负，abs 让背面同样亮。
        float pointNd = dot(viewNormal, pointRay);
        float3 pointLight = lights[i].diffuseColor * lights[i].diffuseIntensity * atten;
        const float3 lightWorld = PointLightWorldPos(lights[i].viewLightPos);
        // 点乘大于 0 时几何法线背对灯。阴影往灯的方向偏，避免这面自己挡住自己。
        float3 shadowNormal = pointNd > 0.0f ? -worldNormal : worldNormal;
        pointNd = abs(pointNd);
        const float visibility = PointShadow(worldPos, shadowNormal, lightWorld, lights[i].shadowSlot);
        sum += pointLight * pointNd * visibility;
    }
    return sum;
}

// 四个输入的顺序和 TitleIcon_VS 一致。图标色乘环境光和点光。透明像素丢掉。
float4 main(
    float3 worldPos : WorldPos,
    float3 viewPos : ViewPos,
    float3 worldNormal : WorldNormal,
    float3 viewNormal : ViewNormal,
    float2 tc : Texcoord
) : SV_Target
{
    const float4 color = tex.Sample(splr, tc);
    clip(color.a - 0.5f);
    
    float nLen2 = dot(viewNormal, viewNormal);
    float3 n = nLen2 > 1e-8f ? viewNormal * rsqrt(nLen2) : float3(0.0f, 0.0f, 1.0f);
    
    float wLen2 = dot(worldNormal, worldNormal);
    float3 wn = wLen2 > 1e-8f ? worldNormal * rsqrt(wLen2) : float3(0.0f, 1.0f, 0.0f);
    
    // 环境光没有方向。点光两面都算，按每盏灯翻到朝向灯的一面。
    const float3 lit = ambient * ambientIntensity + PointDiffuse(worldPos, wn, n, viewPos);
    return float4(color.rgb * lit, 1.0f);
}
