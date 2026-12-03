#include <metal_stdlib>
using namespace metal;

struct VsIn {
    float2 position [[attribute(0)]];
    float2 texcoord [[attribute(1)]];
    float2 scale_offset [[attribute(2)]];
};

struct VsOut {
    float4 position [[position]];
    float2 uv;
};

vertex VsOut vs_main(VsIn in [[stage_in]])
{
    VsOut out;
    out.position = float4(in.position.x * in.scale_offset.x + in.scale_offset.y,
        in.position.y, 0.0, 1.0);
    out.uv = in.texcoord;
    return out;
}

fragment float4 sample_fs_main(
    VsOut in [[stage_in]],
    texture2d<float> tex [[texture(0)]],
    sampler smp [[sampler(0)]])
{
    return tex.sample(smp, in.uv);
}

fragment float4 resolve_fs_main(
    VsOut in [[stage_in]],
    texture2d<float> tex [[texture(0)]],
    sampler smp [[sampler(0)]])
{
    return float4(0.5 * tex.sample(smp, in.uv).rgb, 1.0);
}
