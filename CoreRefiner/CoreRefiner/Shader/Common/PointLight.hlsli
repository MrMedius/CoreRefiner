// 像素 b2。点光源。平行光和聚光灯以后接在同一份末尾。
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