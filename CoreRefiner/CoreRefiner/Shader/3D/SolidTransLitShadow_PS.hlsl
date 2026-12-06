#include "../Common/Light.hlsli"
#include "../Common/LightShadow.hlsli"

// 像素 b0。48 字节。和场地上传的布局相同。
cbuffer CBuf : register(b0)
{
    // materialColor 是材质色。a 是透明度。
    float4 materialColor;
    // specularColor 是高光颜色。
    float3 specularColor;
    // specularWeight 是高光权重。
    float specularWeight;
    // specularGloss 是光泽。越大亮斑越窄。
    float specularGloss;
    // 和 C++ 里的 padGloss 对齐，凑满 16 字节。
    float padGloss[3];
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

// 点光源的漫反射和高光。viewNormal 朝内，和 viewPos、viewLightPos 都在观察空间。
// outwardNormal 是世界空间朝外的法线，只用于这盏灯自己的影子。不读 ambientAll，也不乘平行光阴影。
void AccumulatePoints(float3 worldPos, float3 outwardNormal, float3 viewNormal, float3 viewPos, inout float3 diffuseSum, inout float3 specularSum)
{
    [loop]
    for (uint i = 0; i < lightCount; ++i)
    {
        // toLight 从表面指向这盏灯。
        float3 toLight = lights[i].viewLightPos - viewPos;
        float dist2 = dot(toLight, toLight);
        float radius = lights[i].radius;
        if (dist2 > radius * radius || dist2 < 1e-8f)
        {
            continue;
        }
        float invDist = rsqrt(dist2);
        float dist = dist2 * invDist;
        // denom 是常数、一次、二次衰减的分母。太小就当成这盏灯没有贡献。
        float denom = lights[i].attConst + lights[i].attLin * dist + lights[i].attQuad * dist2;
        if (denom <= 1e-8f)
        {
            continue;
        }
        float atten = 1.0f / denom;
        // 半径处收到 0。半径外已经丢掉，边上不再是一刀切。
        const float edge = saturate(1.0f - dist / radius);
        atten *= edge * edge;
        // pointRay 是光线前进方向，和平行光的 ray 同一套约定。
        float3 pointRay = -toLight * invDist;
        float pointNd = saturate(dot(viewNormal, pointRay));
        float3 pointLight = lights[i].diffuseColor * lights[i].diffuseIntensity * atten;
        // 先把灯变回世界坐标，再查它自己那一层立方体深度。不投影的灯这里得到 1。
        const float3 lightWorld = PointLightWorldPos(lights[i].viewLightPos);
        const float visibility = PointShadow(worldPos, outwardNormal, lightWorld, lights[i].shadowSlot);
        diffuseSum += pointLight * pointNd * visibility;
        // 视线用 -viewPos。相机在观察空间原点，这个向量指向相机。
        specularSum += specularColor * specularWeight * pointLight * SpecularNd(viewNormal, pointRay, -viewPos, pointNd) * visibility;
    }
}

// worldPos 是世界坐标。toEye 是指向相机的向量，顶点里还没归一化。
float4 main(float3 worldPos : WorldPos, float3 viewPos : ViewPos, float3 toEye : ToEye) : SV_Target
{
    // 同一面上相邻像素的差。屏幕 Y 朝下、正面是顺时针，所以先取 ddy 再叉 ddx，法线朝内。整面一个颜色。
    float3 face = cross(ddy(worldPos), ddx(worldPos));
    float faceLen2 = dot(face, face);
    float3 normal = faceLen2 > 1e-8 ? face * rsqrt(faceLen2) : float3(0.0f, 1.0f, 0.0f);

    // 点光源在观察空间。同一套叉乘得到朝内法线，才能和 viewLightPos - viewPos 点乘。
    float3 viewFace = cross(ddy(viewPos), ddx(viewPos));
    float viewLen2 = dot(viewFace, viewFace);
    // 相机朝 +Z 看。朝向镜头的面，朝内法线接近 +Z。
    float3 viewNormal = viewLen2 > 1e-8f ? viewFace * rsqrt(viewLen2) : float3(0.0f, 0.0f, 1.0f);

    // direction 是光线前进方向。法线朝内，和前进方向点积，等于朝外法线和指向光源的方向点积。
    float dirLen2 = dot(direction, direction);
    float3 ray = dirLen2 > 1e-8 ? direction * rsqrt(dirLen2) : float3(0.0f, -1.0f, 0.0f);
    float ndotl = saturate(dot(normal, ray));

    // shadow 是受光比例。采样点沿朝外法线挪开。影子里漫反射和高光都是 0，只剩环境光。
    float shadow = DirShadow(worldPos, -normal);
    float3 light = diffuseColor * diffuseIntensity;
    float3 specular = specularColor * specularWeight * light * SpecularNd(normal, ray, toEye, ndotl) * shadow;
    float3 lit = ambient * ambientIntensity + light * ndotl * shadow;
    // 平行光的影子不乘到点光源上。pointDiffuse 还要再乘材质色，pointSpecular 不再乘。
    float3 pointDiffuse = 0.0f;
    float3 pointSpecular = 0.0f;
    AccumulatePoints(worldPos, -normal, viewNormal, viewPos, pointDiffuse, pointSpecular);
    // 透明度只取材质的 a，不随明暗、高光和点光源改变。
    return float4(materialColor.rgb * (lit + pointDiffuse) + specular + pointSpecular, materialColor.a);
}
