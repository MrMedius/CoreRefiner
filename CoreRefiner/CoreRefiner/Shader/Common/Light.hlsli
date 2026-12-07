// 平行光
cbuffer DirectionalLightCBuf : register(b2)
{
    // direction 是光线前进方向，世界空间。俯仰和偏航都是 0 时为 (0,-1,0)，光源在正上方。
    float3 direction;
    // ambient 是环境光的颜色。
    float3 ambient;
    // ambientIntensity 是环境光的强度。
    float ambientIntensity;
    // diffuseColor 是漫反射光的颜色。
    float3 diffuseColor;
    // diffuseIntensity 是漫反射光的强度。
    float diffuseIntensity;
};


// 点光
struct PointLightItem
{
    // viewLightPos 是观察空间位置。radius 是最远距离，超出的像素这盏灯不算。
    float3 viewLightPos;
    float radius;
    // diffuseColor 是光的颜色。diffuseIntensity 是强度。高光也用这两个数。
    float3 diffuseColor;
    float diffuseIntensity;
    // attConst、attLin、attQuad 是 radius 以内的衰减曲线：常数项、一次项、二次项。
    float attConst;
    float attLin;
    float attQuad;
    // shadowSlot 为 0 到 3 表示投影，0xFFFFFFFF 表示只照亮。
    uint shadowSlot;
};

cbuffer PointLightsCBuf : register(b4)
{
    // lightCount 是这一帧还在用的盏数。后面的数组只读到这里。
    uint lightCount;
    // ambientAll 是平行光环境光的备份。和 b2 一起算时不要再加一次，环境光只从 b2 读。
    float3 ambientAll;
    PointLightItem lights[64];
};