// 像素 b2。平行光自己的缓冲。点光源、聚光灯也用 b2，但不会同时绑定。
cbuffer DirectionalLightCBuf : register(b2)
{
    // direction 是光线前进方向，世界空间。俯仰和偏航都是 0 时为 (0,-1,0)，光源在正上方。diffuseIntensity 是强度。
    float3 direction;
    // ambient 是环境光。
    float3 ambient;
    // diffuseColor 是光的颜色。
    float3 diffuseColor;
    // diffuseIntensity 是光的强度。
    float diffuseIntensity;
    // 正交的视图投影。由焦点和覆盖半径算出，留给阴影采样。
    matrix lightViewProj;
};
