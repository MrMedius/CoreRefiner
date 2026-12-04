// 像素 b2。点光源自己的缓冲。平行光、聚光灯也用 b2，但不会同时绑定。
cbuffer PointLightCBuf : register(b2)
{
    float3 viewLightPos;
    float3 ambient;
    float3 diffuseColor;
    float diffuseIntensity;
    float attConst;
    float attLin;
    float attQuad;
};