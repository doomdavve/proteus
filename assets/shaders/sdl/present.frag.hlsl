// Nearest-neighbour presentation / tinted fullscreen quad fragment shader (SDL_GPU).

Texture2D<float4> sceneTex : register(t0, space2);
SamplerState sceneSmp : register(s0, space2);

cbuffer PresentFsUniforms : register(b0, space3)
{
    float4 tint; // (1, 1, 1, 1) for presentation; storm color + alpha for overcast overlay.
};

struct FsIn
{
    float4 position : SV_Position;
    float2 uv : TEXCOORD0;
};

float4 main(FsIn input) : SV_Target0
{
    return sceneTex.Sample(sceneSmp, input.uv) * tint;
}
