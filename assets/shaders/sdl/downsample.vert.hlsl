// Fullscreen 4x4 AA box-average downsample vertex shader (SDL_GPU).

struct VsIn
{
    float2 position : TEXCOORD0;
    float2 texcoord : TEXCOORD1;
};

struct VsOut
{
    float4 position : SV_Position;
    float2 uv : TEXCOORD0;
};

VsOut main(VsIn input)
{
    VsOut output;
    output.position = float4(input.position, 0.0, 1.0);
    output.uv = input.texcoord;
    return output;
}
