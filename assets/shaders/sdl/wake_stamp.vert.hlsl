// Object wake stamp vertex shader (SDL_GPU), matching assets/shaders/waterfront_wake_stamp.vs.

cbuffer WakeStampVsUniforms : register(b0, space1)
{
    float4x4 mvp;
};

struct VsIn
{
    float2 position : TEXCOORD0;   // Field texels [0..size].
    float2 worldPos : TEXCOORD1;   // Shader world X/Z.
    float pieceIndex : TEXCOORD2;  // Integer piece index [0..255].
};

struct VsOut
{
    float4 position : SV_Position;
    float2 stampWorld : TEXCOORD0;
    nointerpolation int stampPiece : TEXCOORD1;
};

VsOut main(VsIn input)
{
    VsOut output;
    output.position = mul(mvp, float4(input.position, 0.0, 1.0));
    output.stampWorld = input.worldPos;
    output.stampPiece = (int)(input.pieceIndex + 0.5);
    return output;
}
