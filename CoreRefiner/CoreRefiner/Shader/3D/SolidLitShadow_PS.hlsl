#define LIGHT_DIRECTIONAL
#include "../Common/Light.hlsli"
#include "../Common/LightShadow.hlsli"

// 像素 b0。32 字节。和玩家、敌人、硬币上传的布局相同。
cbuffer CBuf : register(b0)
{
    // materialColor 是材质色。
    float3 materialColor;
    // specularGloss 是光泽。越大亮斑越窄。
    float specularGloss;
    // specularColor 是高光颜色。
    float3 specularColor;
    // specularWeight 是高光权重。
    float specularWeight;
};

// 高光强度。normal 朝内，ray 是光线前进方向，toEye 指向相机。背光面 ndotl 为 0，高光也是 0。
float SpecularNd(float3 normal, float3 ray, float3 toEye, float ndotl)
{
    // 朝外的法线，以及从表面指向光源的方向。半角要在这一侧算。
    float3 outward = -normal;
    float3 toLight = -ray;
    float eyeLen2 = dot(toEye, toEye);
    float3 eye = eyeLen2 > 1e-8 ? toEye * rsqrt(eyeLen2) : float3(0.0f, 0.0f, 1.0f);
    // eye - ray 就是 toLight + eye。
    float3 halfVec = eye - ray;
    float halfLen2 = dot(halfVec, halfVec);
    halfVec = halfLen2 > 1e-8 ? halfVec * rsqrt(halfLen2) : toLight;
    return pow(saturate(dot(outward, halfVec)), specularGloss) * ndotl;
}

// worldPos 是世界坐标。toEye 是指向相机的向量，顶点里还没归一化。
float4 main(float3 worldPos : WorldPos, float3 viewPos : ViewPos, float3 toEye : ToEye) : SV_Target
{
    // 同一面上相邻像素的差。屏幕 Y 朝下、正面是顺时针，所以先取 ddy 再叉 ddx，法线朝内。整面一个颜色。
    float3 face = cross(ddy(worldPos), ddx(worldPos));
    float faceLen2 = dot(face, face);
    float3 normal = faceLen2 > 1e-8 ? face * rsqrt(faceLen2) : float3(0.0f, 1.0f, 0.0f);

    // direction 是光线前进方向。法线朝内，和前进方向点积，等于朝外法线和指向光源的方向点积。
    float dirLen2 = dot(direction, direction);
    float3 ray = dirLen2 > 1e-8 ? direction * rsqrt(dirLen2) : float3(0.0f, -1.0f, 0.0f);
    float ndotl = saturate(dot(normal, ray));

    // shadow 是受光比例。采样点沿朝外法线挪开，避免头这样的曲面把自己判进阴影。影子里只剩环境光。
    float shadow = DirShadow(worldPos, -normal);
    float3 light = diffuseColor * diffuseIntensity;
    float3 specular = specularColor * specularWeight * light * SpecularNd(normal, ray, toEye, ndotl) * shadow;
    float3 lit = ambient + light * ndotl * shadow;
    return float4(materialColor * lit + specular, 1.0f);
}
