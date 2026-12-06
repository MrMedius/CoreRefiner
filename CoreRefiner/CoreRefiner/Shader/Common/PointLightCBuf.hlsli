// 旧的单盏点光源。像素 b2。画布、精灵和 Phong 还在读。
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
