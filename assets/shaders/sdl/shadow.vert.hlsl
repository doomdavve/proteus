// Instanced depth-only directional shadow caster vertex shader (SDL_GPU).
// Shares slot 0 (GpuSdlVertex.position) and slot 1 (GpuSdlInstance.model_col0..3).

cbuffer ShadowVsUniforms : register(b0, space1)
{
    float4x4 light_view_projection;
};

struct VsIn
{
    float3 position : TEXCOORD0;
    float4 model_col0 : TEXCOORD1;
    float4 model_col1 : TEXCOORD2;
    float4 model_col2 : TEXCOORD3;
    float4 model_col3 : TEXCOORD4;
};

float4 main(VsIn input) : SV_Position
{
    float4 world_pos = input.model_col0 * input.position.x
        + input.model_col1 * input.position.y
        + input.model_col2 * input.position.z
        + input.model_col3;
    return mul(light_view_projection, world_pos);
}
