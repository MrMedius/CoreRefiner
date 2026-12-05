// 像素 b2。平行光、单盏点光源、多盏点光源、以后的聚光灯都写在这里。
// 一个着色器只选一份，不会同时绑定。include 前定义 LIGHT_DIRECTIONAL、LIGHT_POINT、LIGHT_POINTS 里的一个。
#if defined(LIGHT_DIRECTIONAL) + defined(LIGHT_POINT) + defined(LIGHT_POINTS) != 1
#error Light.hlsli 一次只能定义 LIGHT_DIRECTIONAL、LIGHT_POINT、LIGHT_POINTS 里的一个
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

#ifdef LIGHT_POINTS
// 一盏点光源。48 字节，没有空位。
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

// 多盏点光源的缓冲。开头 16 字节，64 盏共 3088 字节。
cbuffer PointLightsCBuf : register(b2)
{
    // lightCount 是这一帧还在用的盏数。后面的数组只读到这里。
    uint lightCount;
    // ambientAll 是平行光环境光的备份，给单独绑着这份缓冲的着色器读。和平行光一起算时不要再加一次。
    float3 ambientAll;
    PointLightItem lights[64];
};
#endif

#ifdef LIGHT_POINT
// 旧的单盏点光源缓冲。Phong 等还在读，先留着。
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