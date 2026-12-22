// ScanWaveFieldShop PS — shop preview disk over the Field canvas.
//
// tc in [-0.5, 0.5], same as ScanWaveField_VS.
// previewCircle.xy = center (UV), z = max radius (UV), w = current ring radius (UV).
// z <= 0 means the preview is off, and the shader returns the Field background only.

Texture2D tex : register(t0);
SamplerState splr : register(s0);

// 商店预览自己的参数。像素 b11。不使用战斗扫描圈的 rings、ringColor。
cbuffer ScanWaveFieldShopParamsCBuf : register(b11)
{
	// 圆盘内部颜色。
	float4 previewFill;
	// 圆盘边缘和扩散环的颜色。
	float4 previewEdge;
	// xy 圆心（UV），z 最大半径（UV），w 当前环半径（UV）。z <= 0 表示关闭。
	float4 previewCircle;
	// 画布宽高比。算法和战斗着色器相同。
	float aspect;
	// 预览线宽，UV 半宽。场地边长 300 时约 1 像素。
	float thickness;
	float2 _pad;
};

// 到环带中心的距离越近，权重越大。thick 是半宽。
float RingWeight(float dist, float radius, float thick)
{
	float d = abs(dist - radius);
	return saturate(1.0 - d / max(thick, 1e-5));
}

// 把上层颜色按自身透明度盖到下层上。
float4 Over(float4 under, float4 over)
{
	float a = saturate(over.a);
	float outA = a + under.a * (1.0 - a);
	float3 outRgb = over.rgb * a + under.rgb * under.a * (1.0 - a);
	if (outA > 1e-5)
		outRgb /= outA;
	return float4(outRgb, outA);
}

float4 main(float2 tc : Texcoord, float2 tc_Org : OriginalTexcoord) : SV_Target
{
	float4 bg = tex.Sample(splr, tc_Org);

	// 关闭预览时只画 Field 底板。
	if (previewCircle.z <= 0.0)
	{
		if (bg.a < 0.1)
			discard;
		return bg;
	}

	float2 p = tc * float2(aspect, 1.0);
	float2 center = previewCircle.xy * float2(aspect, 1.0);
	float maxRadius = previewCircle.z;
	float dist = length(p - center);

	float4 color = bg;
	// 最大半径以内盖上圆盘颜色。超出 Field 的部分由画布边缘裁掉。
	if (dist <= maxRadius)
		color = Over(color, previewFill);

	// 边缘始终画在最大半径上。
	float stroke = RingWeight(dist, maxRadius, thickness);
	// w <= 0 时不画扩散环。
	if (previewCircle.w > 0.0)
		stroke = max(stroke, RingWeight(dist, previewCircle.w, thickness));
	if (stroke > 0.0)
	{
		float4 edge = previewEdge;
		edge.a *= stroke;
		color = Over(color, edge);
	}

	if (color.a < 0.1)
		discard;
	return color;
}
