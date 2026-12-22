// HDR bloom dual-filter pyramid and WaterfrontGrade composite fragment shader (SDL_GPU),
// matching assets/shaders/gpu_post.fs.
// Modes:
//   0: bright-pass threshold/knee + 5-tap downsample (HDR -> bloom[0])
//   1: 5-tap dual-filter downsample (bloom[i-1] -> bloom[i])
//   2: 8-tap tent upsample (bloom[i] -> bloom[i-1] with additive ONE+ONE blend)
//   3: hue-preserving clamp + bloom add + WaterfrontGrade composite -> RGBA8 target

Texture2D<float4> sourceTex : register(t0, space2);
SamplerState sourceSmp : register(s0, space2);

Texture2D<float4> bloomTex : register(t1, space2);
SamplerState bloomSmp : register(s1, space2);

cbuffer PostFsUniforms : register(b0, space3)
{
    float4 source_texel; // xy: one texel of sourceTex in UV, zw: unused
    float4 bloom_params; // x: threshold, y: knee, z: strength, w: unused
    float4 grade_params; // x: exposure, y: contrast, z: saturation, w: unused
    float4 grade_lift;   // xyz: shadow lift, w: unused
    float4 grade_gain;   // xyz: highlight gain, w: unused
    int4 post_mode;      // x: postMode (0..3), yzw: unused
};

struct FsIn
{
    float4 position : SV_Position;
    float2 uv : TEXCOORD0;
};

float3 bright(float3 color)
{
    float knee = max(bloom_params.y, 1e-4);
    float peak = max(color.r, max(color.g, color.b));
    float excess = max(peak - bloom_params.x, 0.0);
    float weight = excess < knee ? (excess * excess) / (2.0 * knee) : excess - 0.5 * knee;
    return color * weight / max(peak, 1e-4);
}

float3 down_filter(float2 uv)
{
    float2 d = source_texel.xy;
    float3 sum = sourceTex.Sample(sourceSmp, uv).rgb * 4.0;
    sum += sourceTex.Sample(sourceSmp, uv + float2(-d.x, -d.y)).rgb;
    sum += sourceTex.Sample(sourceSmp, uv + float2(d.x, -d.y)).rgb;
    sum += sourceTex.Sample(sourceSmp, uv + float2(-d.x, d.y)).rgb;
    sum += sourceTex.Sample(sourceSmp, uv + float2(d.x, d.y)).rgb;
    return sum / 8.0;
}

float3 up_filter(float2 uv)
{
    float2 d = source_texel.xy;
    float3 sum = sourceTex.Sample(sourceSmp, uv + float2(-2.0 * d.x, 0.0)).rgb;
    sum += sourceTex.Sample(sourceSmp, uv + float2(2.0 * d.x, 0.0)).rgb;
    sum += sourceTex.Sample(sourceSmp, uv + float2(0.0, -2.0 * d.y)).rgb;
    sum += sourceTex.Sample(sourceSmp, uv + float2(0.0, 2.0 * d.y)).rgb;
    sum += sourceTex.Sample(sourceSmp, uv + float2(-d.x, -d.y)).rgb * 2.0;
    sum += sourceTex.Sample(sourceSmp, uv + float2(d.x, -d.y)).rgb * 2.0;
    sum += sourceTex.Sample(sourceSmp, uv + float2(-d.x, d.y)).rgb * 2.0;
    sum += sourceTex.Sample(sourceSmp, uv + float2(d.x, d.y)).rgb * 2.0;
    return sum / 12.0;
}

float4 main(FsIn input) : SV_Target0
{
    if (post_mode.x == 0) {
        float2 d = source_texel.xy;
        float3 sum = bright(sourceTex.Sample(sourceSmp, input.uv).rgb) * 4.0;
        sum += bright(sourceTex.Sample(sourceSmp, input.uv + float2(-d.x, -d.y)).rgb);
        sum += bright(sourceTex.Sample(sourceSmp, input.uv + float2(d.x, -d.y)).rgb);
        sum += bright(sourceTex.Sample(sourceSmp, input.uv + float2(-d.x, d.y)).rgb);
        sum += bright(sourceTex.Sample(sourceSmp, input.uv + float2(d.x, d.y)).rgb);
        return float4(sum / 8.0, 1.0);
    }
    if (post_mode.x == 1) {
        return float4(down_filter(input.uv), 1.0);
    }
    if (post_mode.x == 2) {
        return float4(up_filter(input.uv), 1.0);
    }

    // Light above 1 keeps its hue: scale it back to the clamp instead of clipping each channel,
    // so a warm lamp stays warm and only its bloom shows the excess.
    float3 color = sourceTex.Sample(sourceSmp, input.uv).rgb;
    color /= max(1.0, max(color.r, max(color.g, color.b)));
    color += bloomTex.Sample(bloomSmp, input.uv).rgb * bloom_params.z;
    color *= grade_params.x;
    color = color * grade_gain.xyz + grade_lift.xyz * max(1.0 - color, 0.0);
    float luma = dot(color, float3(0.299, 0.587, 0.114));
    color = lerp(float3(luma, luma, luma), color, grade_params.z);
    color = (color - 0.5) * grade_params.y + 0.5;
    return float4(saturate(color), 1.0);
}
