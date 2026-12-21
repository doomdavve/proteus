// Fullscreen quad presentation / solid overlay vertex shader (SDL_GPU).

cbuffer PresentVsUniforms : register(b0, space1)
{
    float4 uv_transform; // x: scale_u, y: offset_u, z: scale_v, w: offset_v
};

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
    output.uv = float2(
        input.texcoord.x * uv_transform.x + uv_transform.y,
        input.texcoord.y * uv_transform.z + uv_transform.w);
    return output;
}
