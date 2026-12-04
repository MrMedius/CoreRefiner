// 像素 b2。平行光、点光源、以后的聚光灯都写在这里。一个着色器只选一份，不会同时绑定。
// include 前定义 LIGHT_DIRECTIONAL 或 LIGHT_POINT。两份都定义会在 b2 上重叠。
#ifndef LIGHT_DIRECTIONAL
#ifndef LIGHT_POINT
#error Light.hlsli 需要在 include 前定义 LIGHT_DIRECTIONAL 或 LIGHT_POINT
#endif
#endif
#ifdef LIGHT_DIRECTIONAL
#ifdef LIGHT_POINT
#error Light.hlsli 一次只能定义 LIGHT_DIRECTIONAL 或 LIGHT_POINT 里的一个
#endif
#endif

#ifdef LIGHT_DIRECTIONAL
// 平行光自己的缓冲。
cbuffer DirectionalLightCBuf : register(b2)
{
    // direction 是光线前进方向，世界空间。俯仰和偏航都是 0 时为 (0,-1,0)，光源在正上方。
    float3 direction;
    // ambient 是环境光。
    float3 ambient;
    // diffuseColor 是光的颜色。
    float3 diffuseColor;
    // diffuseIntensity 是光的强度。
    float diffuseIntensity;
};
#endif

#ifdef LIGHT_POINT
// 点光源自己的缓冲。
cbuffer PointLightCBuf : register(b2)
{
    // viewLightPos 是光源在观察空间的位置。
    float3 viewLightPos;
    // ambient 是环境光。
    float3 ambient;
    // diffuseColor 是光的颜色。
    float3 diffuseColor;
    // diffuseIntensity 是光的强度。
    float diffuseIntensity;
    // attConst、attLin、attQuad 是距离衰减的常数项、一次项、二次项。
    float attConst;
    float attLin;
    float attQuad;
};
#endif
