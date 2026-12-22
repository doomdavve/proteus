// Console backdrop 9-tap blur fragment shader (SDL_GPU, ready for RE3.4),
// matching the inline blur shader in apps/wake_velocity/wake_console.c.

Texture2D<float4> sourceTex : register(t0, space2);
SamplerState sourceSmp : register(s0, space2);

cbuffer ConsoleBlurFsUniforms : register(b0, space3)
{
    float4 texel_size; // xy: 1/src_width, 1/src_height; zw: unused
};

struct FsIn
{
    float4 position : SV_Position;
    float2 uv : TEXCOORD0;
};

float4 main(FsIn input) : SV_Target0
{
    float2 texel = texel_size.xy;
    float4 sum = float4(0.0, 0.0, 0.0, 0.0);
    [unroll]
    for (int y = -1; y <= 1; ++y) {
        [unroll]
        for (int x = -1; x <= 1; ++x) {
            float weight = (float)((2 - abs(x)) * (2 - abs(y)));
            float2 uv = clamp(
                input.uv + float2((float)x, (float)y) * texel * 1.5,
                texel * 0.5,
                float2(1.0, 1.0) - texel * 0.5);
            sum += sourceTex.Sample(sourceSmp, uv) * weight;
        }
    }
    return sum / 16.0;
}
