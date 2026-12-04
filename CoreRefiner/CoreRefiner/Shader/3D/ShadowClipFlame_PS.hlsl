// tc 是拉长后面片上的纹理坐标。火舌以外丢掉，和 Flame_PS 同一条半径。
void main(float2 tc : Texcoord)
{
    const float2 centered = tc * 2.0 - 1.0;
    const float radius = length(float2(centered.x * 1.35, centered.y));
    clip(1.0 - radius);
}
