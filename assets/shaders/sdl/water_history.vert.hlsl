// Water history shore-mask and PDE quad vertex shader (SDL_GPU),
// matching assets/shaders/waterfront_water_history.vs.

cbuffer WaterHistoryVsUniforms : register(b0, space1)
{
    float4x4 mvp;
};

struct VsIn
{
    float3 position : TEXCOORD0;
};

struct VsOut
{
    float4 position : SV_Position;
};

VsOut main(VsIn input)
{
    VsOut output;
    output.position = mul(mvp, float4(input.position, 1.0));
    return output;
}
