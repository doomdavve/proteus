// 60 Hz ping-pong foam history and damped explicit ripple PDE fragment shader (SDL_GPU),
// matching assets/shaders/waterfront_water_history.fs (with optional RGBA8 bias/scale encoding).

Texture2D<float4> previousState : register(t0, space2);
SamplerState previousStateSmp : register(s0, space2);
Texture2D<float4> waterMask : register(t1, space2);
SamplerState waterMaskSmp : register(s1, space2);
Texture2D<float4> stampField : register(t2, space2);
SamplerState stampFieldSmp : register(s2, space2);

cbuffer WaterHistoryFsUniforms : register(b0, space3)
{
    float4 fillValue;
    float4 stampRect;          // Origin X/Z, 1/extent, half-texel guard in UV; z = 0 means no field
    float4 historyOrigin;      // xy: world corner of texel (0,0), z: spacing, w: shoreFoam
    int4 historyParams;        // x: historyMode (0=step, 1=fill), y: historyShift.x, z: historyShift.y, w: historyStep
    int4 historyCounts;        // x: sourceCount, y: hullCount, z: rgba8Encode (0=RGBA16F, 1=RGBA8), w: pad
    float4 foamCoefficients;   // x: decay, y: seed gain, zw: drift X/Z in texels/substep
    float4 rippleCoefficients; // x: courant^2, y: damping, z: height limit, w: rainImpulse
    float4 rain;               // xy: world XZ, z: radius, w: drop chance per texel per substep
    float4 sources[16];        // xy: world XZ, z: radius, w: height impulse
    float4 hulls[8];           // xy: world XZ, z: radius, w: pad
    float4 waveParameters[10];
    float4 coastRect;
    uint4 coastNodes[288];
};

#include "water_swell.hlsli"

struct FsIn
{
    float4 position : SV_Position;
};

float4 decodeState(float4 raw)
{
    if (historyCounts.z != 0) {
        float zero = 128.0 / 255.0;
        float invScale = (255.0 / 127.0) * rippleCoefficients.z;
        raw.g = (raw.g - zero) * invScale;
        raw.b = (raw.b - zero) * invScale;
    }
    return raw;
}

float4 encodeState(float foam, float hNow, float hPrev)
{
    if (historyCounts.z != 0) {
        float limit = max(rippleCoefficients.z, 1e-5);
        float zero = 128.0 / 255.0;
        float sc = 127.0 / 255.0;
        return float4(
            clamp(foam, 0.0, 1.0),
            zero + clamp(hNow / limit, -1.0, 1.0) * sc,
            zero + clamp(hPrev / limit, -1.0, 1.0) * sc,
            0.0);
    }
    return float4(foam, hNow, hPrev, 0.0);
}

float4 samplePrevious(int2 texel, int2 historySize, float2 historySizeF)
{
    texel += historyParams.yz;
    if (texel.x < 0 || texel.y < 0 || texel.x >= historySize.x || texel.y >= historySize.y) {
        return float4(0.0, 0.0, 0.0, 0.0);
    }
    float4 raw = previousState.SampleLevel(
        previousStateSmp, (float2(texel) + 0.5) / historySizeF, 0.0);
    return decodeState(raw);
}

float previousFoam(float2 texel, int2 historySize, float2 historySizeF)
{
    float2 base = floor(texel - 0.5);
    float2 f = texel - 0.5 - base;
    int2 b = int2(base);
    float a = samplePrevious(b, historySize, historySizeF).r;
    float c = samplePrevious(b + int2(1, 0), historySize, historySizeF).r;
    float d = samplePrevious(b + int2(0, 1), historySize, historySizeF).r;
    float e = samplePrevious(b + int2(1, 1), historySize, historySizeF).r;
    return lerp(lerp(a, c, f.x), lerp(d, e, f.x), f.y);
}

uint historyHash(int3 p)
{
    uint h = asuint(p.x) * 1664525u ^ asuint(p.y) * 22695477u ^ asuint(p.z) * 2654435761u;
    h ^= h >> 16;
    h *= 0x7feb352du;
    h ^= h >> 15;
    h *= 0x846ca68bu;
    h ^= h >> 16;
    return h;
}

bool closedAt(int2 texel, int2 historySize, float2 historySizeF)
{
    if (texel.x < 0 || texel.y < 0 || texel.x >= historySize.x || texel.y >= historySize.y) {
        return false;
    }
    return waterMask.SampleLevel(waterMaskSmp, (float2(texel) + 0.5) / historySizeF, 0.0).r <= 0.5;
}

bool shoreline(int2 texel, int2 historySize, float2 historySizeF)
{
    return closedAt(texel + int2(2, 0), historySize, historySizeF)
        || closedAt(texel - int2(2, 0), historySize, historySizeF)
        || closedAt(texel + int2(0, 2), historySize, historySizeF)
        || closedAt(texel - int2(0, 2), historySize, historySizeF);
}

float4 main(FsIn input) : SV_Target0
{
    if (historyParams.x == 1) {
        return fillValue;
    }

    uint hw, hh;
    previousState.GetDimensions(hw, hh);
    int2 historySize = int2((int)hw, (int)hh);
    float2 historySizeF = float2((float)hw, (float)hh);

    int2 texel = int2(input.position.xy);
    float2 world = historyOrigin.xy + (float2(texel) + 0.5) * historyOrigin.z;
    bool open = waterMask.SampleLevel(
        waterMaskSmp, (float2(texel) + 0.5) / historySizeF, 0.0).r > 0.5;
    for (int i = 0; i < 8; ++i) {
        if (i >= historyCounts.y) {
            break;
        }
        open = open && distance(world, hulls[i].xy) >= hulls[i].z;
    }
    if (!open) {
        return encodeState(0.0, 0.0, 0.0);
    }

    // Foam: drift and decay what was there, then keep the larger of it and this frame's crests.
    float foam = previousFoam(float2(texel) + 0.5 - foamCoefficients.zw, historySize, historySizeF)
        * foamCoefficients.x;
    if (dot(waveParameters[0].xy, waveParameters[0].xy) > 0.0) {
        float3 sw = naturalSwell(world);
        // fillValue.xy carries unwrapped from/to render wind angles during step mode.
        foam = max(foam, coastalWhitecap(sw, world, fillValue.xy));
        if (coastRect.z > 0.0) {
            float2 wind = swellWind();
            float2 side = float2(-wind.y, wind.x);
            bool landNear = closedAt(texel + int2(round(wind * 2.0)), historySize, historySizeF)
                || closedAt(texel + int2(round(wind * 4.0)), historySize, historySizeF)
                || closedAt(
                    texel + int2(round(wind * 2.0 + side * 2.0)), historySize, historySizeF)
                || closedAt(
                    texel + int2(round(wind * 2.0 - side * 2.0)), historySize, historySizeF);
            bool landBand = landNear
                || closedAt(texel + int2(round(wind * 8.0)), historySize, historySizeF)
                || closedAt(texel + int2(round(wind * 13.0)), historySize, historySizeF);
            bool waterUpwind
                = !closedAt(texel - int2(round(wind * 4.0)), historySize, historySizeF)
                && !closedAt(texel - int2(round(wind * 10.0)), historySize, historySizeF);
            if (landBand && waterUpwind) {
                float exposed = coastExposure(world, wind);
                if (exposed > 0.01) {
                    float2 cf;
                    float3 raw = naturalSwellIncident(world, cf);
                    float n
                        = 0.6 * shoreNoise(world * 0.55) + 0.4 * shoreNoise(world * 1.9 + 11.3);
                    float pulse = smoothstep(-0.35, 0.50, raw.x + 0.30 * (n - 0.5));
                    float band = landNear ? (0.30 + 0.70 * pulse) : (0.85 * pulse);
                    foam = max(foam, band * exposed * smoothstep(0.22, 0.70, n));
                }
            }
        }
    }
    float stampCrest = 0.0;
    if (stampRect.z > 0.0) {
        float2 uv = (world - stampRect.xy) * stampRect.z;
        if (uv.x >= stampRect.w && uv.y >= stampRect.w
            && uv.x <= (1.0 - stampRect.w) && uv.y <= (1.0 - stampRect.w)) {
            float4 s = stampField.SampleLevel(stampFieldSmp, uv, 0.0);
            float crest = clamp(s.a, 0.0, 1.0) * clamp(s.r / 0.3, 0.0, 1.0);
            stampCrest = max(s.r, 0.0);
            foam = max(foam, clamp(crest * foamCoefficients.y, 0.0, 1.0));
        }
    }

    // Ripples: damped explicit wave equation; closed texels hold zero height.
    float4 here = samplePrevious(texel, historySize, historySizeF);
    float laplacian = samplePrevious(texel + int2(1, 0), historySize, historySizeF).g
        + samplePrevious(texel - int2(1, 0), historySize, historySizeF).g
        + samplePrevious(texel + int2(0, 1), historySize, historySizeF).g
        + samplePrevious(texel - int2(0, 1), historySize, historySizeF).g
        - 4.0 * here.g;
    float height
        = (2.0 * here.g - here.b + rippleCoefficients.x * laplacian) * rippleCoefficients.y;
    for (int i = 0; i < 16; ++i) {
        if (i >= historyCounts.x) {
            break;
        }
        float d = distance(world, sources[i].xy) / sources[i].z;
        if (d < 1.0) {
            height += sources[i].w * (1.0 - d * d);
        }
    }
    if (rain.w > 0.0 && distance(world, rain.xy) < rain.z) {
        int2 cell = int2(floor(world / historyOrigin.z));
        if ((float)(historyHash(int3(cell, historyParams.w)) & 0xffffffu) < rain.w * 16777216.0) {
            height += rippleCoefficients.w;
        }
    }
    height = clamp(height, -rippleCoefficients.z, rippleCoefficients.z);

    if (historyOrigin.w > 0.0 && shoreline(texel, historySize, historySizeF)) {
        foam = max(foam, smoothstep(0.05, 0.20, stampCrest) * historyOrigin.w);
    }
    return encodeState(foam, height, here.g);
}
