#include "../Common/Light.hlsli"
#include "../Common/LightShadow.hlsli"

// 这一瓣的内外半径。只给侧面黑边用。寄存器 b6。
cbuffer ShellRadiusCBuf : register(b11)
{
    float shellInner;
    float shellOuter;
    float2 shellPad;
};

// 合模线间隔，弧度。经度和纬度都用它。一圈正好排满。
static const float kPanel = 3.14159265f / 12.0f;
// 线宽的一半，弧度。线内是线色，线外直接是白。
static const float kLine = 0.02f;
// 线的颜色。面板是白的。
static const float3 kSeamColor = float3(0.0f, 0.0f, 0.0f);
// 高光。球壳没有材质常量，数值写在这里。
static const float specularGloss = 32.0f;
static const float specularWeight = 0.2f;
static const float3 specularColor = float3(1.0f, 1.0f, 1.0f);

// 高光强度。normal 是导数法线，背离镜头。ray 是光线前进方向，toEye 指向相机。背光面 ndotl 为 0，高光也是 0。
float SpecularNd(float3 normal, float3 ray, float3 toEye, float ndotl)
{
    // 受光的那一面。内壁上导数朝外，取反后朝向球心，半角在这一侧。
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

// 点光源的漫反射和高光。viewNormal 背离镜头，和 viewPos、viewLightPos 都在观察空间。
// 和光线同向的一面才有点光。内壁同向，外壁反向。outwardNormal 是世界空间的同一条法线，只把阴影采样点往外挪。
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
        // pointRay 是光线前进方向。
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

// 到最近一条合模线的角距离。0 是线上。
float SeamDistance(float angle)
{
    const float cell = angle / kPanel;
    return abs(frac(cell + 0.5f) - 0.5f) * kPanel;
}

// 白底，经线和纬线是深色合模线。localPos 是模型空间位置。经度 0 在模型 +Z，增大转向 +X。纬度 0 在北极。
// radial 是法线和半径的对齐程度。侧面接近 0，内壁和外壁接近 1。
float3 ShellColor(float3 localPos, float radial)
{
    const float len2 = dot(localPos, localPos);
    const float invLen = len2 > 1e-8f ? rsqrt(len2) : 0.0f;
    const float lon = atan2(localPos.x, localPos.z);
    const float lat = acos(clamp(localPos.y * invLen, -1.0f, 1.0f));
    const float latDist = SeamDistance(lat);
    const float radius = invLen > 0.0f ? 1.0f / invLen : 0.0f;
    // 内圈和外圈各收进 kLine。按半径折成弧长，和纬线一样宽。
    const float rim = min(radius - shellInner, shellOuter - radius);
    const float rimAngle = radius > 1e-3f ? rim / radius : 0.0f;
    // 切口经度正好踩在合模线上。侧面只用纬线和这一圈黑边，格子内部是白的。
    const float dist = radial < 0.5f ? min(latDist, rimAngle) : min(SeamDistance(lon), latDist);
    const float panel = step(kLine, dist);
    return lerp(kSeamColor, float3(1.0f, 1.0f, 1.0f), panel);
}

// worldPos 是世界坐标，光照和法线用它。localPos 是模型空间位置，只给合模线。toEye 指向相机，顶点里还没归一化。
float4 main(float3 worldPos : WorldPos, float3 viewPos : ViewPos, float3 toEye : ToEye, float3 localPos : LocalPos) : SV_Target
{
    // 同一面上相邻像素的差。屏幕 Y 朝下，先取 ddy 再叉 ddx。这条法线背离镜头。
    // 内壁上它和半径同向，外壁上它朝向球心。不要取反，取反后内壁就只剩环境光。
    float3 face = cross(ddy(worldPos), ddx(worldPos));
    float faceLen2 = dot(face, face);
    float3 normal = faceLen2 > 1e-8 ? face * rsqrt(faceLen2) : float3(0.0f, 1.0f, 0.0f);

    // 观察空间用同一套叉乘。相机朝 +Z 看，朝向镜头的一面这条法线接近 +Z。
    float3 viewFace = cross(ddy(viewPos), ddx(viewPos));
    float viewLen2 = dot(viewFace, viewFace);
    float3 viewNormal = viewLen2 > 1e-8f ? viewFace * rsqrt(viewLen2) : float3(0.0f, 0.0f, 1.0f);

    // 侧面法线横着，和半径几乎垂直。
    const float posLen2 = dot(worldPos, worldPos);
    const float3 radialDir = posLen2 > 1e-8f ? worldPos * rsqrt(posLen2) : float3(0.0f, 1.0f, 0.0f);
    const float radial = abs(dot(normal, radialDir));
    const float3 shell = ShellColor(localPos, radial);
    // 灯在球心，光线向外。法线已经和光线同向的一面才受光，所以这里不取反。
    // 阴影采样沿世界法线向外偏 0.04，仍落在内壁上。不读平行光。
    float3 pointDiffuse = 0.0f;
    float3 pointSpecular = 0.0f;
    AccumulatePoints(worldPos, normal, viewNormal, viewPos, pointDiffuse, pointSpecular);
    // 外壁法线朝向球心，facing 为 0，环境光也没有。侧面接近 0。
    const float facing = saturate(dot(normal, radialDir));
    const float3 lit = ambient * ambientIntensity * facing;
    // pointDiffuse 再乘球壳颜色，pointSpecular 不再乘。
    return float4(shell * (lit + pointDiffuse) + pointSpecular, 1.0f);
}
