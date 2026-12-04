#define LIGHT_DIRECTIONAL
#include "../Common/Light.hlsli"
#include "../Common/DirShadow.hlsli"

// 材质色，含透明度。像素 b0。布局和 SolidTrans_PS 相同。
cbuffer CBuf : register(b0)
{
    float4 materialColor;
};

// worldPos 是顶点着色器传来的世界坐标。
float4 main(float3 worldPos : WorldPos) : SV_Target
{
    // 同一面上相邻像素的差。屏幕 Y 朝下、正面是顺时针，所以先取 ddy 再叉 ddx，法线才朝外。整面一个颜色。
    float3 face = cross(ddy(worldPos), ddx(worldPos));
    float faceLen2 = dot(face, face);
    float3 normal = faceLen2 > 1e-8 ? face * rsqrt(faceLen2) : float3(0.0f, 1.0f, 0.0f);

    // direction 是光线前进方向。照到面上的方向是它的反方向。
    float dirLen2 = dot(direction, direction);
    float3 ray = dirLen2 > 1e-8 ? direction * rsqrt(dirLen2) : float3(0.0f, -1.0f, 0.0f);
    float ndotl = saturate(dot(normal, ray));

    // shadow 是受光比例。阴影里漫反射为 0，只剩环境光。透明度不跟着变。
    float shadow = DirShadow(worldPos);
    float3 lit = ambient + diffuseColor * diffuseIntensity * ndotl * shadow;
    return float4(materialColor.rgb * lit, materialColor.a);
}
