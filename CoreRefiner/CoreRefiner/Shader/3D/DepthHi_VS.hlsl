// 用顶点编号画出盖住整张目标的三角形。不读顶点缓冲。
struct VSOut
{
	float4 pos : SV_Position;
};

VSOut main(uint id : SV_VertexID)
{
	VSOut o;
	// 三个顶点分别落在 (-1,-1)、( -1, 3)、(3,-1)，裁剪后盖住屏幕。
	const float2 uv = float2((id << 1) & 2, id & 2);
	o.pos = float4(uv * float2(2.0f, -2.0f) + float2(-1.0f, 1.0f), 0.0f, 1.0f);
	return o;
}
