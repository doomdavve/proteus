// Textured colored 2D UI / quad / fixture vertex shader (SDL_GPU, ready for RE3.4).

cbuffer FixtureVsUniforms : register(b0, space1)
{
    float4x4 mvp;
};

struct VsIn
{
    float2 position : TEXCOORD0;
    float2 texcoord : TEXCOORD1;
    float4 color : TEXCOORD2;
};

struct VsOut
{
    float4 position : SV_Position;
    float2 uv : TEXCOORD0;
    float4 color : TEXCOORD1;
};

VsOut main(VsIn input)
{
    VsOut output;
    output.position = mul(mvp, float4(input.position, 0.0, 1.0));
    output.uv = input.texcoord;
    output.color = input.color;
    return output;
}
