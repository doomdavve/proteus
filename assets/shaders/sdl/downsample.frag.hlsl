// Exact 4x4 box-average downsample fragment shader (SDL_GPU),
// matching assets/shaders/gpu_downsample.fs with storage_textures == 0.

Texture2D<float4> sourceTex : register(t0, space2);
SamplerState sourceSmp : register(s0, space2);

struct FsIn
{
    float4 position : SV_Position;
    float2 uv : TEXCOORD0;
};

float4 main(FsIn input) : SV_Target0
{
    float src_w = 0.0;
    float src_h = 0.0;
    sourceTex.GetDimensions(src_w, src_h);
    float2 src_size = max(float2(src_w, src_h), float2(4.0, 4.0));
    float2 dst_size = max(floor(src_size * 0.25), float2(1.0, 1.0));
    float2 block = clamp(floor(input.uv * dst_size), float2(0.0, 0.0), dst_size - 1.0) * 4.0;

    float4 sum = float4(0.0, 0.0, 0.0, 0.0);
    [unroll]
    for (int y = 0; y < 4; ++y) {
        [unroll]
        for (int x = 0; x < 4; ++x) {
            float2 uv = (block + float2((float)x, (float)y) + 0.5) / src_size;
            sum += sourceTex.SampleLevel(sourceSmp, uv, 0.0);
        }
    }
    return sum / 16.0;
}
