// 预通道全分辨率深度。DepthHiPass 生成时从 t6 读取。
Texture2D depthMap : register(t6);
// 上一层层级深度。收粗一级时从 t7 读取，不占用 t6。
Texture2D hiMap : register(t7);

// srcSize 是来源宽高。dstSize 是这一级目标宽高。mode 0 从原深度收出第一张层级图，1 把上一层收成更粗的最远深度。
cbuffer DepthHiCBuf : register(b0)
{
	float2 srcSize;
	float2 dstSize;
	uint mode;
	uint pad0;
	uint pad1;
	uint pad2;
};

float main(float4 pos : SV_Position) : SV_Target
{
	const uint2 dst = uint2(pos.xy);
	// 这一格盖住来源上对应的矩形。宽高是奇数时，最后一格会多收一列或一行。
	const uint x0 = dst.x * (uint)srcSize.x / (uint)dstSize.x;
	const uint y0 = dst.y * (uint)srcSize.y / (uint)dstSize.y;
	uint x1 = (dst.x + 1u) * (uint)srcSize.x / (uint)dstSize.x;
	uint y1 = (dst.y + 1u) * (uint)srcSize.y / (uint)dstSize.y;
	x1 = max(x1, x0 + 1u);
	y1 = max(y1, y0 + 1u);

	float farthest = 0.0f;
	for (uint y = y0; y < y1; ++y)
	{
		for (uint x = x0; x < x1; ++x)
		{
			// 深度越大越远。这一格记下盖住范围内最远的值。
			// mode 0 读原深度。后面各级读上一张层级图。
			const float depth = mode == 0u
				? depthMap.Load(int3(x, y, 0)).r
				: hiMap.Load(int3(x, y, 0)).r;
			farthest = max(farthest, depth);
		}
	}
	return farthest;
}
