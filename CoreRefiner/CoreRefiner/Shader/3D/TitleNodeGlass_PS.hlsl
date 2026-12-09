// viewPos、viewNormal 在视线空间。localNormal 在模型空间，和 TitleNodeGlass_VS 的输出一致。
// 不受光，不读阴影。轮廓透明度和 ExecuteSphere 一样，用 pow。
// 左右颜色沿模型空间 x 用 smoothstep 混开。x 小于 0 偏左色，和图标贴图的左半是同一条轴。

// kEdgePower 越大，中间越透，深色越贴着轮廓。
static const float kEdgePower = 0.5;
// 中缝半宽。模型空间 x 从 -kSeam 到 kSeam，左色混到右色。
static const float kSeam = 0.15;

cbuffer GlassColor : register(b11)
{
	// 左色。xyz 是颜色，w 不用。
	float4 leftColor;
	// 右色。
	float4 rightColor;
};

float4 main(float3 viewPos : TEXCOORD0, float3 viewNormal : TEXCOORD1, float3 localNormal : TEXCOORD2) : SV_Target
{
	float3 normal = normalize(viewNormal);
	float3 toCamera = normalize(-viewPos);

	float facing = saturate(dot(normal, toCamera));
	float alpha = pow(1.0 - facing, kEdgePower);

	float3 localN = normalize(localNormal);
	// 0 是左色，1 是右色。中缝落在 x = 0。
	float side = smoothstep(-kSeam, kSeam, localN.x);
	float3 color = lerp(leftColor.rgb, rightColor.rgb, side);
	return float4(color, alpha);
}
