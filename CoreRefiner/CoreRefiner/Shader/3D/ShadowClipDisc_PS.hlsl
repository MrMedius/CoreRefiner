// tc 是粒子面片上的纹理坐标。圆点以外丢掉，和 Vortex_PS 同一条半径。
void main(float2 tc : Texcoord)
{
    const float2 centered = tc * 2.0 - 1.0;
    clip(1.0 - length(centered));
}
