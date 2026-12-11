// viewPos、viewNormal 在视线空间，和 ExecuteSphere_VS 的输出一致。
// 正对镜头是中心，用主体色。轮廓用素材色。加法混合把颜色加到画面上。
// 轮廓不收到 0，否则外圈的素材色看不见。不写深度，也没有阴影入口。

// 大于 1 时主体色更收在中心。
static const float kFalloff = 1.5;
// 轮廓至少留这么多亮度，素材色才看得见。
static const float kRim = 0.45;

cbuffer RefineGlow : register(b11)
{
	// rgb 是主体色。w 是强度。
	float4 innerColor;
	// rgb 是素材色。w 不用。一共 32 字节。
	float4 outerColor;
};

float4 main(float3 viewPos : TEXCOORD0, float3 viewNormal : TEXCOORD1) : SV_Target
{
	float3 normal = normalize(viewNormal);
	float3 toCamera = normalize(-viewPos);
	float facing = saturate(dot(normal, toCamera));
	float band = pow(facing, kFalloff);
	float3 color = lerp(outerColor.rgb, innerColor.rgb, band);
	float cover = lerp(kRim, 1.0, band) * innerColor.a;
	return float4(color * cover, cover);
}
