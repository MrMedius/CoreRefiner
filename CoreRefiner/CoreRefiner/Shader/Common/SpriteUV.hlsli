// 顶点 b2。精灵裁切用的 UV。
cbuffer SpriteUVCBuf : register(b2)
{
    float2 uvOffset;
    float2 uvScale;
    float2 uvSampleScale;
    float2 uvPadding;
};