// 像素 b2 是平行光。像素 b4 是多盏点光源。两份可以同时定义、同时绑定。
// 旧的单盏 LIGHT_POINT 仍占 b2，不能和 LIGHT_DIRECTIONAL 一起定义。
#if defined(LIGHT_DIRECTIONAL) && defined(LIGHT_POINT)
#error LIGHT_DIRECTIONAL 和 LIGHT_POINT 都使用像素 b2
#endif
#if !defined(LIGHT_DIRECTIONAL) && !defined(LIGHT_POINT) && !defined(LIGHT_POINTS)
#error 定义 LIGHT_DIRECTIONAL、LIGHT_POINT、LIGHT_POINTS 里的至少一个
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

// 多盏点光源的缓冲。像素 b4。开头 16 字节，64 盏共 3088 字节。
cbuffer PointLightsCBuf : register(b4)
{
    // lightCount 是这一帧还在用的盏数。后面的数组只读到这里。
    uint lightCount;
    // ambientAll 是平行光环境光的备份。和 b2 一起算时不要再加一次，环境光只从 b2 读。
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