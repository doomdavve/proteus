// Textured colored 2D UI / quad / fixture fragment shader (SDL_GPU, ready for RE3.4),
// matching assets/shaders/gpu_fixture.fs (texture0 * colDiffuse * fragColor).

Texture2D<float4> albedoTex : register(t0, space2);
SamplerState albedoSmp : register(s0, space2);

cbuffer FixtureFsUniforms : register(b0, space3)
{
    float4 col_diffuse;
};

struct FsIn
{
    float4 position : SV_Position;
    float2 uv : TEXCOORD0;
    float4 color : TEXCOORD1;
};

float4 main(FsIn input) : SV_Target0
{
    return albedoTex.Sample(albedoSmp, input.uv) * col_diffuse * input.color;
}
