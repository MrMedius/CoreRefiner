Texture2D maskTex : register(t0);
SamplerState maskSampler : register(s0);

// tc 是面片上的纹理坐标。透明度低于这条的像素丢掉，不写深度。
static const float kAlphaCut = 0.1;

void main(float2 tc : Texcoord)
{
    clip(maskTex.Sample(maskSampler, tc).a - kAlphaCut);
}
