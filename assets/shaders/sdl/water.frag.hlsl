// Waterfront full classic + Nordic water fragment shader (SDL_GPU),
// matching assets/shaders/waterfront_water.fs:
// - waterPatchPass 0/1/2, physical ambient/crossing/object/legacy/vessel/storm/radial wakes
// - RGBA16F (or analytic fallback) wake stamp + outside piece list
// - 60 Hz water history foam + ripples (RGBA16F or RGBA8 bias/scale decoded)
// - waterAtlas shore distance/depth/shelter/chop + TW4a-4 resting shore tone
// - opaque sceneDepth [0,1] linearization & submerged wall lapping band
// - planar reflection + dusk emitter streaks (top-down UV)
// - dual orthographic [0,1] shadow maps
// - clustered RGBA32F local lamplight pools & glints
// - far-water gusts, sun glitter, calm sun sheen, and Nordic tiled ripples/stepping/glints

Texture2D<float4> terrainHeights : register(t0, space2);
SamplerState terrainSmp : register(s0, space2);
Texture2D<float4> reflectionTexture : register(t1, space2);
SamplerState reflectionSmp : register(s1, space2);
Texture2D<float> shadowMap : register(t2, space2);
SamplerState shadowSmp : register(s2, space2);
Texture2D<float> farShadowMap : register(t3, space2);
SamplerState farShadowSmp : register(s3, space2);
Texture2D<float4> waterAtlas : register(t4, space2);
SamplerState waterAtlasSmp : register(s4, space2);
Texture2D<float4> objectWakeData : register(t5, space2);
SamplerState objectWakeSmp : register(s5, space2);
Texture2D<float4> stampField : register(t6, space2);
SamplerState stampFieldSmp : register(s6, space2);
Texture2D<float4> historyField : register(t7, space2);
SamplerState historyFieldSmp : register(s7, space2);
Texture2D<float> sceneDepth : register(t8, space2);
SamplerState sceneDepthSmp : register(s8, space2);
Texture2D<float4> lightClusters : register(t9, space2);
SamplerState lightClustersSmp : register(s9, space2);
Texture2D<float4> nordicTile : register(t10, space2);
SamplerState nordicTileSmp : register(s10, space2);

cbuffer WaterFsUniforms : register(b0, space3)
{
    float4x4 reflectionViewProjection;
    float4x4 lightViewProjection;
    float4x4 farLightViewProjection;

    float4 objectColor;
    float4 cameraPosition_crossingTime;    // xyz: cameraPosition, w: crossingWakeTime
    float4 sunDirection_waterShadowFloor;  // xyz: sunDirection, w: waterShadowFloor
    float4 waterLight_glintSheen;          // xyz: waterLight, w: glintSheen
    float4 glintColor_glintSparkle;        // xyz: glintColor, w: glintSparkle
    float4 highlightTint_windowLight;      // xyz: highlightTint, w: windowLight
    float4 detailPhase_wakeAmp_surfScale;  // xy: detailRipplePhase, z: wakeAmplitude, w: surfacePixelScale
    float4 reflectionRipplePhase;          // xyzw: four timeline reflection ripple phases
    float4 wakeOffset_presScale_histGain;  // xy: wakeOffset, z: presentedPixelScale, w: historySlopeGain
    float4 wavePatch;                      // xy: boat world XZ, z: full disp radius, w: zero disp radius
    float4 objectLives_reflTexel;          // x: objectWakeLife, y: objectWakeTrafficLife, zw: reflectionTexel
    float4 stampRect;                      // xy: origin, z: 1/extent, w: half-texel guard
    float4 historyRect;                    // xy: origin, z: 1/extent, w: edge fade m
    float4 historyDecode;                  // x: offset (0 or 128/255), y: scale, zw: swell wind from/to render angles
    float4 sceneDepthParams;               // x: near, y: far, z: 1/width, w: 1/height
    float4 atlasRect;                      // xy: origin, zw: 1/extent
    float4 shoreFoam_gustOffset;           // xy: shoreFoam, zw: gustOffset
    float4 squallWater;                    // xy: centre XZ, z: radius, w: grown
    float4 lightClusterLayout;             // x: cell m, y: grid slots/axis, z: slot base, w: index base
    float4 nordicPhase;
    float4 nordicOptions;

    int4 flagsA;  // x: physicalWaves (2: natural swell), y: waterPatchPass, z: waterfrontWater, w: reflectionsEnabled
    int4 flagsB;  // x: shadowsEnabled, y: farShadowsEnabled, z: atlasEnabled, w: sceneDepthEnabled
    int4 flagsC;  // x: farWaterEnabled, y: nordicEnabled, z: lightClusterMode, w: lightClusterCount
    int4 flagsD;  // x: objectWakeEnabled, y: playerWakeCount, z: objectWakePlayerCount, w: stampEnabled
    int4 flagsE;  // x: stampOutsideCount, y: historyEnabled, z/w: pad

    float4 waveParameters[10];
    float4 radialOrigin[4];
    float4 radialMotion[4];
    float4 stormArea;
    float4 stormPhase;
    float4 stormMotion;
    float4 vesselOrigin;
    float4 vesselMotion;
    float4 vesselShape;
    float4 gustWaves[4];
    float4 glitterWaves[5];
    float4 terrainRect;
    float4 coastRect;
    uint4 coastNodes[288];
};

cbuffer WaterFsLegacyWakes : register(b1, space3)
{
    float4 playerWakeOrigins[64];
    float4 playerWakeParameters[64];
};

#include "water_swell.hlsli"

struct FsIn
{
    float4 position : SV_Position;
    float2 uv : TEXCOORD0;
    float4 vertexColor : TEXCOORD1;
    float3 worldPosition : TEXCOORD2;
    float3 worldNormal : TEXCOORD3;
};

float2 gl_mod2(float2 x, float2 y)
{
    return x - y * floor(x / y);
}

// Dual orthographic shadow maps in SDL_GPU [0, 1] depth with top-down UV.
float shadow_visibility(float3 worldPos, float bias)
{
    float4 nearLight = mul(lightViewProjection, float4(worldPos, 1.0));
    float3 nearNdc = nearLight.xyz / nearLight.w;
    float2 nearUv = float2(nearNdc.x * 0.5 + 0.5, 0.5 - nearNdc.y * 0.5);
    float nearZ = nearNdc.z;
    float edge = max(abs(nearNdc.x), abs(nearNdc.y));
    float nearVisibility = 1.0;
    if (nearUv.x > 0.0 && nearUv.x < 1.0 && nearUv.y > 0.0 && nearUv.y < 1.0
        && nearZ > 0.0 && nearZ < 1.0) {
        nearVisibility = (nearZ - bias > shadowMap.SampleLevel(shadowSmp, nearUv, 0.0)) ? 0.0 : 1.0;
    }
    if (flagsB.y == 0) {
        return nearVisibility;
    }
    float nearWeight = 1.0 - smoothstep(0.70, 0.95, edge);
    if (nearWeight >= 1.0) {
        return nearVisibility;
    }
    float4 farLight = mul(farLightViewProjection, float4(worldPos, 1.0));
    float3 farNdc = farLight.xyz / farLight.w;
    float2 farUv = float2(farNdc.x * 0.5 + 0.5, 0.5 - farNdc.y * 0.5);
    float farZ = farNdc.z;
    float farVisibility = 1.0;
    if (farUv.x > 0.0 && farUv.x < 1.0 && farUv.y > 0.0 && farUv.y < 1.0
        && farZ > 0.0 && farZ < 1.0) {
        farVisibility = (farZ - bias * (1400.0 / 2200.0)
            > farShadowMap.SampleLevel(farShadowSmp, farUv, 0.0)) ? 0.0 : 1.0;
        float farEdge = max(abs(farNdc.x), abs(farNdc.y));
        farVisibility = lerp(farVisibility, 1.0, smoothstep(0.80, 0.98, farEdge));
    }
    return lerp(farVisibility, nearVisibility, nearWeight);
}

float waterShadow(float3 worldPos)
{
    if (flagsB.x == 0) {
        return 1.0;
    }
    return lerp(sunDirection_waterShadowFloor.w, 1.0, shadow_visibility(worldPos, 0.00018));
}

float4 atlasPlace(float2 p, out float weight)
{
    weight = 0.0;
    if (flagsB.z == 0) {
        return float4(64.0, 25.0, 0.0, 1.0);
    }
    float2 uv = (p - atlasRect.xy) * atlasRect.zw;
    float2 edge = min(uv, float2(1.0, 1.0) - uv);
    weight = smoothstep(0.0, 0.01, min(edge.x, edge.y));
    float4 t = waterAtlas.SampleLevel(waterAtlasSmp, clamp(uv, float2(0.0, 0.0), float2(1.0, 1.0)), 0.0);
    return float4(t.r * 63.75, t.g * 25.5, t.b, t.a);
}

float handExposure(float2 p)
{
    float dockAxis = 12.0 - 0.09 * p.y;
    float inDock = 1.0 - smoothstep(28.0, 100.0, abs(p.x - dockAxis));
    float northOfMouth = smoothstep(-190.0, -55.0, p.y);
    return 1.0 - 0.82 * inDock * northOfMouth;
}

float exposure(float2 p, float4 place, float weight)
{
    float atlas = 0.18 + 0.82 * smoothstep(0.10, 0.65, place.w)
        * (1.0 - 0.4 * smoothstep(0.3, 0.8, place.z));
    return lerp(handExposure(p), atlas, weight);
}

float resolved(float frequency, float footprint)
{
    return 1.0 - smoothstep(0.65, 2.5, frequency * footprint);
}

float3 ambientWaves(float2 world, float footprint)
{
    if (flagsA.x == 2) {
        return naturalSwell(world);
    }
    float3 result = float3(0.0, 0.0, 0.0);
    for (int i = 0; i < 3; ++i) {
        float4 w = waveParameters[i];
        float filtering = (flagsA.z != 0) ? resolved(length(w.xy), footprint) : 1.0;
        float phase = dot(w.xy, world) - w.w;
        float2 g = w.xy * (w.z * cos(phase) * filtering);
        result += float3(w.z * sin(phase), g.x, g.y);
    }
    return result;
}

float4 radialWave(float2 world)
{
    float4 result = float4(0.0, 0.0, 0.0, 0.0);
    for (int i = 0; i < 4; ++i) {
        float4 o = radialOrigin[i];
        if (o.w <= 0.0) {
            continue;
        }
        float2 delta = world - o.xy;
        float d = length(delta);
        float x = (d - o.z) / 2.0;
        if (abs(x) >= 1.0) {
            continue;
        }
        float q = 1.0 - x * x;
        float fade = 1.0 - o.z / radialMotion[i].y;
        float slope = -2.0 * o.w * fade * fade * x * q;
        float h = o.w * fade * fade * q * q;
        float2 g = d > 0.00001 ? (slope * delta / d) : float2(0.0, 0.0);
        result += float4(h, g.x, g.y,
            -radialMotion[i].x * slope
                - 2.0 * o.w * fade * radialMotion[i].x / radialMotion[i].y * q * q);
    }
    return result;
}

float4 stormWave(float2 world)
{
    if (stormArea.z <= 0.0 || stormArea.w <= 0.0) {
        return float4(0.0, 0.0, 0.0, 0.0);
    }
    float2 p = world - stormArea.xy;
    float r2 = dot(p, p) / (stormArea.z * stormArea.z);
    if (r2 >= 1.0) {
        return float4(0.0, 0.0, 0.0, 0.0);
    }
    float edge = 1.0 - r2;
    float envelope = edge * edge * edge;
    float2 envelopeGradient = -6.0 * edge * edge * p / (stormArea.z * stormArea.z);
    float2 waves[4] = {
        float2(-0.27, -0.32),
        float2(-0.38, -0.26),
        float2(-0.16, -0.30),
        float2(-0.47, -0.18),
    };
    float speeds[4] = { 3.2, 3.75, 2.45, 4.15 };
    float amplitudes[4] = { 0.8, 0.4, 0.22, 0.12 };
    float offsets[4] = { 0.0, 1.1, 2.7, 4.2 };
    float phases[4] = { stormPhase.x, stormPhase.y, stormPhase.z, stormPhase.w };
    float2 bendWave = float2(-0.013, 0.017);
    float bendPhase = dot(p, bendWave) - stormMotion.z;
    float4 result = float4(0.0, 0.0, 0.0, 0.0);
    for (int i = 0; i < 4; ++i) {
        float bend = bendPhase + offsets[i] * 0.73;
        float bendSlope = 0.85 * cos(bend);
        float phase = dot(p, waves[i]) + 0.85 * sin(bend) + offsets[i] - phases[i];
        float a = stormArea.w * amplitudes[i];
        float h = a * (sin(phase) + 0.12 * sin(2.0 * phase + 0.4));
        float slope = a * (cos(phase) + 0.24 * cos(2.0 * phase + 0.4));
        float2 phaseGradient = waves[i] + bendWave * bendSlope;
        float2 grad = envelopeGradient * h + phaseGradient * (envelope * slope);
        result += float4(envelope * h, grad.x, grad.y,
            -envelope * slope * (speeds[i] + 0.37 * bendSlope));
    }
    result.w -= dot(result.yz, stormMotion.xy);
    return result;
}

float4 vesselWake(float2 world)
{
    if (vesselShape.x < 0.0 || vesselMotion.y <= 0.0) {
        return float4(0.0, 0.0, 0.0, 0.0);
    }
    float2 p = world - vesselOrigin.xy;
    float2 side = float2(-vesselOrigin.w, vesselOrigin.z);
    float emitted = dot(p, vesselOrigin.zw) / vesselMotion.x;
    float age = vesselShape.x - emitted;
    if (emitted <= 0.0 || emitted >= vesselMotion.z || age <= 0.0 || age >= vesselMotion.w) {
        return float4(0.0, 0.0, 0.0, 0.0);
    }
    float transverse = dot(p, side);
    float radius = sqrt(transverse * transverse + 4.0);
    float q = radius - vesselShape.z * age;
    if (abs(q) >= vesselShape.w) {
        return float4(0.0, 0.0, 0.0, 0.0);
    }
    float pi = 3.14159265359;
    float k = 2.0 * pi / vesselShape.y;
    float width2 = vesselShape.w * vesselShape.w;
    float edge = 1.0 - q * q / width2;
    float f = cos(k * q) * edge * edge * edge;
    float df = -k * sin(k * q) * edge * edge * edge
        - cos(k * q) * 6.0 * q / width2 * edge * edge;
    float sw = sin(pi * emitted / vesselMotion.z);
    float se = sin(pi * age / vesselMotion.w);
    float window = sw * sw;
    float envelope = se * se;
    float dw = pi / vesselMotion.z * sin(2.0 * pi * emitted / vesselMotion.z);
    float de = pi / vesselMotion.w * sin(2.0 * pi * age / vesselMotion.w);
    float along = ((dw * envelope - window * de) * f + window * envelope * df * vesselShape.z)
        / vesselMotion.x;
    float across = window * envelope * df * transverse / radius;
    float2 grad = vesselOrigin.zw * along + side * across;
    return vesselMotion.y * float4(window * envelope * f, grad.x, grad.y,
        window * (de * f - envelope * df * vesselShape.z));
}

float3 crossingWake(float2 world, float clock)
{
    world -= wakeOffset_presScale_histGain.xy;
    float emitted = (-world.x + 24.0) / 4.0;
    float age = clock - emitted;
    if (detailPhase_wakeAmp_surfScale.z == 0.0 || emitted <= 0.0 || emitted >= 12.0
        || age <= 0.0 || age >= 12.0) {
        return float3(0.0, 0.0, 0.0);
    }
    float radius = sqrt((world.y + 8.0) * (world.y + 8.0) + 0.25);
    float q = radius - 2.4 * age;
    if (abs(q) >= 5.0) {
        return float3(0.0, 0.0, 0.0);
    }
    float pi = 3.14159265359;
    float k = 2.0 * pi / 6.0;
    float edge = 1.0 - q * q / 25.0;
    float f = sin(k * q) * edge * edge * edge;
    float df = k * cos(k * q) * edge * edge * edge
        - sin(k * q) * 6.0 * q / 25.0 * edge * edge;
    float sw = sin(pi * emitted / 12.0);
    float se = sin(pi * age / 12.0);
    float window = sw * sw;
    float envelope = se * se;
    float dw = pi / 12.0 * sin(2.0 * pi * emitted / 12.0);
    float de = pi / 12.0 * sin(2.0 * pi * age / 12.0);
    return detailPhase_wakeAmp_surfScale.z * float3(window * envelope * f,
        -((dw * envelope - window * de) * f + window * envelope * df * 2.4) / 4.0,
        window * envelope * df * (world.y + 8.0) / radius);
}

float3 objectWakePiece(float2 p, float4 a, float4 b, float life, inout float crestFoam)
{
    float2 delta = p - a.xy;
    float2 direction = a.zw;
    float u = dot(delta, direction);
    if (abs(u) >= b.x) {
        return float3(0.0, 0.0, 0.0);
    }
    float2 normal = float2(-direction.y, direction.x);
    float v = dot(delta, normal);
    float radius = sqrt(v * v + 0.25);
    float clock = b.y;
    float age = clock - u * b.w;
    float q = radius - 0.9 - 2.4 * age;
    if (q <= -7.0 || q >= 2.0) {
        return float3(0.0, 0.0, 0.0);
    }
    float inverseWidth = 0.25 + 0.25 * step(0.0, q);
    float crestEdge = max(0.0, 1.0 - q * q * inverseWidth * inverseWidth);
    float troughQ = q + 4.5;
    float troughEdge = max(0.0, 1.0 - troughQ * troughQ / 6.25);
    float shape = crestEdge * crestEdge * crestEdge
        - 0.28 * troughEdge * troughEdge * troughEdge;
    float shapeSlope = -6.0 * q * inverseWidth * inverseWidth * crestEdge * crestEdge
        + 0.28 * 6.0 * troughQ / 6.25 * troughEdge * troughEdge;
    float riseT = clamp(age / 0.65, 0.0, 1.0);
    float fallT = clamp((age - (0.75 * life - b.x * b.w)) / (0.25 * life), 0.0, 1.0);
    float rise = riseT * riseT * (3.0 - 2.0 * riseT);
    float fall = 1.0 - fallT * fallT * (3.0 - 2.0 * fallT);
    float birth = smoothstep(0.0, 0.3, clock);
    float envelope = birth * rise * fall;
    float envelopeAge = birth * (6.0 * riseT * (1.0 - riseT) / 0.65 * fall
        - rise * 6.0 * fallT * (1.0 - fallT) / (0.25 * life));
    float angle = 3.14159265359 * u / (2.0 * b.x);
    float c = cos(angle);
    float window = c * c;
    float windowU = -3.14159265359 / b.x * c * sin(angle);
    float2 qG = normal * (v / radius) + direction * (2.4 * b.w);
    float2 gradient = envelope * (direction * (windowU * shape) + qG * (window * shapeSlope))
        - direction * (b.w * window * shape * envelopeAge);
    float narrow = max(0.0, 1.0 - q * q / (0.45 * 0.45));
    float breakup = 0.55 + 0.225 * sin(2.3 * u + 3.0 * age) + 0.225 * sin(5.1 * u - 4.2 * age);
    crestFoam += clamp(b.z / 1.8, 0.0, 1.0) * window * envelope * narrow * narrow * narrow * breakup;
    return b.z * float3(envelope * window * shape, gradient.x, gradient.y);
}

float3 objectWakeRecord(float2 p, int i, float2 oSize, inout float crestFoam)
{
    float4 a = objectWakeData.SampleLevel(
        objectWakeSmp, (float2((float)i, 0.0) + 0.5) / oSize, 0.0);
    float4 b = objectWakeData.SampleLevel(
        objectWakeSmp, (float2((float)i, 1.0) + 0.5) / oSize, 0.0);
    float life = (i >= flagsD.z && objectLives_reflTexel.y > 0.0)
        ? objectLives_reflTexel.y : objectLives_reflTexel.x;
    return objectWakePiece(p, a, b, life, crestFoam);
}

float3 objectWake(float2 p, inout float crestFoam)
{
    float3 result = float3(0.0, 0.0, 0.0);
    uint ow, oh;
    objectWakeData.GetDimensions(ow, oh);
    float2 oSize = float2((float)ow, (float)oh);
    if (flagsD.w != 0) {
        float2 uv = (p - stampRect.xy) * stampRect.z;
        if (uv.x >= stampRect.w && uv.y >= stampRect.w
            && uv.x <= (1.0 - stampRect.w) && uv.y <= (1.0 - stampRect.w)) {
            float4 s = stampField.SampleLevel(stampFieldSmp, uv, 0.0);
            crestFoam = s.w;
            return s.xyz;
        }
        int outCount = flagsE.x;
        for (int i = 0; i < 256; ++i) {
            if (i >= outCount) {
                break;
            }
            float idxF = objectWakeData.SampleLevel(
                objectWakeSmp, (float2((float)i, 2.0) + 0.5) / oSize, 0.0).x;
            result += objectWakeRecord(p, (int)(idxF + 0.5), oSize, crestFoam);
        }
        return result;
    }
    int count = flagsD.y;
    for (int i = 0; i < 256; ++i) {
        if (i >= count) {
            break;
        }
        result += objectWakeRecord(p, i, oSize, crestFoam);
    }
    return result;
}

float3 playerWake(float2 p, inout float crestFoam)
{
    if (flagsD.x != 0) {
        return objectWake(p, crestFoam);
    }
    float sum = 0.0;
    float weight = 0.0;
    float2 sumG = float2(0.0, 0.0);
    float2 weightG = float2(0.0, 0.0);
    int count = min(flagsD.y, 64);
    for (int i = 0; i < count; ++i) {
        float4 a = playerWakeOrigins[i];
        float4 b = playerWakeParameters[i];
        float2 delta = p - a.xy;
        float2 direction = a.zw;
        float2 normal = float2(-direction.y, direction.x);
        float u = dot(delta, direction);
        if (abs(u) >= b.x) {
            continue;
        }
        float age = b.y - u * b.w;
        if (age <= 0.4 || age >= 20.0) {
            continue;
        }
        float v = dot(delta, normal);
        float radius = sqrt(v * v + 0.25);
        float q = radius - 0.9 - 1.6 * age;
        if (abs(q) >= 4.5) {
            continue;
        }
        float l = 1.0 - u * u / (b.x * b.x);
        float r = 1.0 - q * q / 20.25;
        float wl = l * l * l;
        float wq = r * r * r;
        float dl = -6.0 * u / (b.x * b.x) * l * l;
        float dq = -6.0 * q / 20.25 * r * r;
        float2 ageG = -direction * b.w;
        float2 qG = normal * (v / radius) - 1.6 * ageG;
        float w = wl * wq;
        float2 wg = direction * (dl * wq) + qG * (wl * dq);
        float riseT = clamp((age - 0.4), 0.0, 1.0);
        float fallT = clamp((age - 14.0) / 6.0, 0.0, 1.0);
        float rise = riseT * riseT * (3.0 - 2.0 * riseT);
        float fall = 1.0 - fallT * fallT * (3.0 - 2.0 * fallT);
        float de = 6.0 * riseT * (1.0 - riseT) * fall - rise * fallT * (1.0 - fallT);
        float envelope = rise * fall;
        float k = 6.28318530718 / 6.0;
        float phase = q - 1.4 * age;
        float2 phaseG = qG - 1.4 * ageG;
        float wave = sin(k * phase);
        float slope = k * cos(k * phase);
        float value = b.z * envelope * wave;
        float2 valueG = b.z * (ageG * (de * wave) + phaseG * (envelope * slope));
        sum += w * value;
        sumG += wg * value + valueG * w;
        weight += w;
        weightG += wg;
    }
    float divisor = sqrt(1.0 + weight * weight);
    float2 g = sumG - sum * weight / (1.0 + weight * weight) * weightG;
    return float3(sum, g.x, g.y) / divisor;
}

float2 historySlope(float2 world, float footprint, out float outHistoryFoam)
{
    outHistoryFoam = 0.0;
    if (flagsE.y == 0) {
        return float2(0.0, 0.0);
    }
    float2 uv = (world - historyRect.xy) * historyRect.z;
    float extent = 1.0 / historyRect.z;
    float2 edge = min(uv, float2(1.0, 1.0) - uv) * extent;
    float fade = smoothstep(0.0, historyRect.w, min(edge.x, edge.y));
    if (fade <= 0.0) {
        return float2(0.0, 0.0);
    }
    uint hw, hh;
    historyField.GetDimensions(hw, hh);
    float texel = 1.0 / max((float)hw, 1.0);
    float4 here = historyField.SampleLevel(historyFieldSmp, uv, 0.0);
    float east = (historyField.SampleLevel(historyFieldSmp, uv + float2(texel, 0.0), 0.0).g
        - historyDecode.x) * historyDecode.y;
    float west = (historyField.SampleLevel(historyFieldSmp, uv - float2(texel, 0.0), 0.0).g
        - historyDecode.x) * historyDecode.y;
    float north = (historyField.SampleLevel(historyFieldSmp, uv + float2(0.0, texel), 0.0).g
        - historyDecode.x) * historyDecode.y;
    float south = (historyField.SampleLevel(historyFieldSmp, uv - float2(0.0, texel), 0.0).g
        - historyDecode.x) * historyDecode.y;
    float lace;
    if (flagsA.x == 2) {
        float a0 = historyDecode.z;
        float a1 = historyDecode.w;
        float2 w0 = float2(cos(a0), sin(a0));
        float along0 = dot(world, w0);
        float across0 = dot(world, float2(-w0.y, w0.x));
        lace = 0.5 + 0.25
            * sin(across0 * 3.4 + 1.6 * sin(along0 * 0.45) + 0.8 * sin(along0 * 1.3 + across0 * 0.7))
            * (0.6 + 0.4 * sin(along0 * 0.9 + 2.0 * sin(across0 * 1.1)));
        float span = a1 - a0;
        if (abs(span) > 1e-4) {
            float t = clamp((coastRect.w - a0) / span, 0.0, 1.0);
            float2 w1 = float2(cos(a1), sin(a1));
            float along1 = dot(world, w1);
            float across1 = dot(world, float2(-w1.y, w1.x));
            float lace1 = 0.5 + 0.25
                * sin(across1 * 3.4 + 1.6 * sin(along1 * 0.45)
                    + 0.8 * sin(along1 * 1.3 + across1 * 0.7))
                * (0.6 + 0.4 * sin(along1 * 0.9 + 2.0 * sin(across1 * 1.1)));
            lace = lerp(lace, lace1, t);
        }
    } else {
        float along = dot(world, float2(-0.6, -0.8));
        float across = dot(world, float2(0.8, -0.6));
        lace = 0.5 + 0.25
            * sin(across * 3.4 + 1.6 * sin(along * 0.45) + 0.8 * sin(along * 1.3 + across * 0.7))
            * (0.6 + 0.4 * sin(along * 0.9 + 2.0 * sin(across * 1.1)));
    }
    outHistoryFoam = fade * smoothstep(lace - 0.2, lace + 0.15, here.r);
    float resolvedRipple = 1.0 - smoothstep(0.35, 0.9, footprint);
    return float2(east - west, north - south) / (2.0 * texel * extent)
        * wakeOffset_presScale_histGain.w * fade * resolvedRipple;
}

// SDL_GPU [0, 1] perspective depth linearization matching gpu_sdl_mat4_perspective_zo.
float linearDepth(float depth)
{
    float n = sceneDepthParams.x;
    float f = sceneDepthParams.y;
    return (n * f) / max(f - depth * (f - n), 1e-6);
}

float waterBehind(float4 fragCoord)
{
    if (flagsB.w == 0) {
        return -1.0;
    }
    float opaque = sceneDepth.SampleLevel(sceneDepthSmp, fragCoord.xy * sceneDepthParams.zw, 0.0);
    if (opaque >= 1.0) {
        return -1.0;
    }
    float behind = linearDepth(opaque) - linearDepth(fragCoord.z);
    return behind < 0.0 ? -1.0 : behind;
}

float2 shoreContact(float3 worldPos, float4 place, float weight)
{
    if (flagsB.z == 0 || shoreFoam_gustOffset.x <= 0.0 || weight <= 0.0) {
        return float2(0.0, 0.0);
    }
    float2 p = worldPos.xz;
    float d = max(place.x - shoreFoam_gustOffset.y, 0.0);
    float wet = 1.0 - smoothstep(0.3, 1.6, d);
    float n = 0.65 * shoreNoise(p * 0.45) + 0.35 * shoreNoise(p * 1.3 + 17.0);
    float edge = (1.0 - smoothstep(0.05, 0.4, d)) * smoothstep(0.45, 0.7, n);
    float dist = length(cameraPosition_crossingTime.xyz - worldPos);
    edge *= 1.0 - smoothstep(150.0, 350.0, dist);
    return float2(wet, edge) * weight * shoreFoam_gustOffset.x;
}

float3 shoreTone(float3 color, float3 worldPos, float4 place, float weight)
{
    float2 contact = shoreContact(worldPos, place, weight);
    color *= 1.0 - 0.12 * contact.x;
    return lerp(color, float3(0.66, 0.80, 0.82) * waterLight_glintSheen.xyz, 0.4 * contact.y);
}

float3 shoreShade(float3 color, float3 worldPos, float4 fragCoord)
{
    float behind = waterBehind(fragCoord);
    if (behind < 0.0) {
        return color;
    }
    float dist = length(cameraPosition_crossingTime.xyz - worldPos);
    float band = (1.0 - smoothstep(0.2, 2.0 + 0.015 * dist, behind))
        * (1.0 - smoothstep(250.0, 400.0, dist));
    float lap = 0.5 + 0.5 * sin(worldPos.x * 1.9 + worldPos.z * 1.3
        + 1.5 * sin(worldPos.z * 0.7 - worldPos.x * 0.4) + detailPhase_wakeAmp_surfScale.x);
    float lightVal = band * smoothstep(0.25, 0.7, lap);
    if (wakeOffset_presScale_histGain.z > 1.0) {
        band = floor(band * 3.0 + 0.5) / 3.0;
        lightVal = floor(lightVal * 3.0 + 0.5) / 3.0;
    }
    color *= 1.0 + 0.10 * band;
    return lerp(color, float3(0.70, 0.82, 0.84) * waterLight_glintSheen.xyz, 0.55 * lightVal);
}

float gustAmount(float2 p, float exposed)
{
    if (flagsC.x == 0 || flagsA.z == 0) {
        return 0.0;
    }
    float2 q = p + 9.0 * float2(sin(p.y * 0.061 + 1.3), sin(p.x * 0.053 + 0.4))
        + 3.0 * float2(sin(p.y * 0.23 + p.x * 0.07), sin(p.x * 0.19 - p.y * 0.05));
    float sum = 0.0;
    for (int i = 0; i < 4; ++i) {
        sum += sin(dot(gustWaves[i].xy, q) - gustWaves[i].z);
    }
    float gust = smoothstep(1.3, 2.5, sum) * smoothstep(0.35, 0.8, exposed);
    if (squallWater.w > 0.0 && squallWater.z > 0.0) {
        float d = length(p - squallWater.xy) / squallWater.z;
        gust = max(gust, 0.5 * squallWater.w * (1.0 - smoothstep(0.8, 1.7, d)));
    }
    return gust;
}

float sunGlitter(float3 worldPos, float3 normal, float3 viewDirection, float footprint, float exposed)
{
    if (flagsC.x == 0 || flagsA.z == 0) {
        return 0.0;
    }
    float3 sun = normalize(sunDirection_waterShadowFloor.xyz);
    float path = smoothstep(0.90, 0.985, dot(reflect(-viewDirection, normal), sun));
    if (path <= 0.0) {
        return 0.0;
    }
    float2 p = worldPos.xz;
    p += 0.9 * float2(
        sin(p.y * 0.83 + 2.0 * sin(p.x * 0.31)),
        sin(p.x * 0.71 + 2.0 * sin(p.y * 0.37)));
    float2 tilt = float2(0.0, 0.0);
    for (int i = 0; i < 5; ++i) {
        float2 k = glitterWaves[i].xy;
        tilt += k / length(k) * cos(dot(k, p) - glitterWaves[i].z);
    }
    float3 facet = normalize(float3(normal.x - 0.11 * tilt.x, normal.y, normal.z - 0.11 * tilt.y));
    float align = dot(reflect(-viewDirection, facet), sun);
    float threshold = 1.0 - 0.0012 * (1.0 + 3.0 * min(footprint, 4.0));
    float dist = length(cameraPosition_crossingTime.xyz - worldPos);
    float sparkle = path * step(threshold, align) * lerp(0.35, 1.0, exposed)
        * smoothstep(10.0, 35.0, dist) * (1.0 - 0.9 * squallWater.w);
    float glintSparkle = glintColor_glintSparkle.w;
    if (glintSparkle >= 1.0) {
        return sparkle;
    }
    float keep = step(frac(dot(floor(p * 1.7), float2(0.6180, 0.3819)) * 7.31), glintSparkle);
    return sparkle * keep * (1.0 - smoothstep(1.5, 4.5, footprint));
}

float sunSheen(float3 worldPos, float3 normal, float3 viewDirection, float exposed)
{
    float glintSheen = waterLight_glintSheen.w;
    if (glintSheen <= 0.0 || flagsC.x == 0 || flagsA.z == 0) {
        return 0.0;
    }
    float3 sun = normalize(sunDirection_waterShadowFloor.xyz);
    float3 calm = normalize(lerp(normal, float3(0.0, 1.0, 0.0), 0.35));
    float3 r = reflect(-viewDirection, calm);
    float2 across = normalize(r.xz);
    float2 toward = normalize(sun.xz);
    float bearing = abs(atan2(across.x * toward.y - across.y * toward.x, dot(across, toward)));
    float rise = abs(asin(clamp(r.y, -1.0, 1.0)) - asin(clamp(sun.y, -1.0, 1.0)));
    float road = (1.0 - smoothstep(0.035, 0.09, bearing)) * (1.0 - smoothstep(0.06, 0.40, rise));
    float dist = length(cameraPosition_crossingTime.xyz - worldPos);
    float2 w = worldPos.xz;
    float2 side = float2(-toward.y, toward.x);
    float swell = sin(dot(w, toward) * 1.3 + 1.6 * sin(dot(w, side) * 0.45)
        + detailPhase_wakeAmp_surfScale.x);
    road *= lerp(0.4, 1.0, step(-0.25, swell));
    road *= lerp(0.6, 1.0, exposed) * smoothstep(10.0, 35.0, dist) * (1.0 - 0.9 * squallWater.w);
    return glintSheen * floor(road * 3.0 + 0.35) / 3.0;
}

float4 lightTexel(int index, float2 texSize)
{
    int2 coord = int2(index % 256, index / 256);
    return lightClusters.SampleLevel(lightClustersSmp, (float2(coord) + 0.5) / texSize, 0.0);
}

int2 lightList(float3 worldPos, float2 texSize)
{
    if (flagsC.z == 2) {
        return int2(0, flagsC.w);
    }
    float2 cell = gl_mod2(floor(worldPos.xz / lightClusterLayout.x),
        float2(lightClusterLayout.y, lightClusterLayout.y));
    int slot = (int)cell.y * (int)lightClusterLayout.y + (int)cell.x;
    float4 header = lightTexel((int)lightClusterLayout.z + slot, texSize);
    return int2((int)header.x, (int)header.y);
}

int listedLight(int2 list, int k, float2 texSize)
{
    if (flagsC.z == 2) {
        return k;
    }
    int at = list.x + k;
    float4 slots = lightTexel((int)lightClusterLayout.w + at / 4, texSize);
    int lane = at % 4;
    if (lane == 0) return (int)slots.x;
    if (lane == 1) return (int)slots.y;
    if (lane == 2) return (int)slots.z;
    return (int)slots.w;
}

float3 waterLocalLight(float3 worldPos, float3 normal, float3 viewDirection)
{
    float windowLight = highlightTint_windowLight.w;
    if (flagsC.z == 0 || windowLight <= 0.0) {
        return float3(0.0, 0.0, 0.0);
    }
    uint lw, lh;
    lightClusters.GetDimensions(lw, lh);
    float2 texSize = float2((float)lw, (float)lh);
    float3 sum = float3(0.0, 0.0, 0.0);
    int2 list = lightList(worldPos, texSize);
    float3 mirrored = reflect(-viewDirection, normal);
    for (int k = 0; k < list.y; ++k) {
        int base = listedLight(list, k, texSize) * 4;
        float4 positionRadius = lightTexel(base, texSize);
        float3 delta = positionRadius.xyz - worldPos;
        float dist = length(delta);
        if (dist >= positionRadius.w) {
            continue;
        }
        float3 towardLight = delta / max(dist, 0.001);
        float4 colorIntensity = lightTexel(base + 1, texSize);
        float4 cone = lightTexel(base + 3, texSize);
        float spot = 1.0;
        if (cone.y >= 0.0) {
            spot = smoothstep(cone.y, cone.x,
                dot(normalize(lightTexel(base + 2, texSize).xyz), -towardLight));
        }
        float attenuation = 1.0 - dist / positionRadius.w;
        float glint = pow(max(dot(mirrored, towardLight), 0.0), 48.0);
        sum += colorIntensity.rgb * (colorIntensity.a * attenuation * attenuation * spot
            * (0.16 * max(towardLight.y, 0.0) + 1.2 * glint));
    }
    return sum * windowLight;
}

float emitterKey(float3 c)
{
    return smoothstep(0.20, 0.36, c.r - c.b) * smoothstep(0.52, 0.70, c.g);
}

// Top-down reflection UV: toward-viewer streak scans in -V (opposite to GL bottom-up +V).
float4 duskStreak(float3 worldPos, float2 uv, float exposed)
{
    float dusk = smoothstep(0.5, 1.0, highlightTint_windowLight.w);
    if (dusk <= 0.0) {
        return float4(0.0, 0.0, 0.0, 0.0);
    }
    float3 color = float3(0.0, 0.0, 0.0);
    float reach = 0.0;
    for (int i = -4; i <= 10; ++i) {
        float v = uv.y - (float)i * 2.0 * objectLives_reflTexel.w;
        if (v < 0.0 || v > 1.0) {
            continue;
        }
        float3 c = reflectionTexture.SampleLevel(reflectionSmp, float2(uv.x, v), 0.0).rgb;
        float weight = emitterKey(c) * (1.0 - abs((float)i) / (i < 0 ? 6.0 : 12.0));
        if (weight > reach) {
            reach = weight;
            color = c;
        }
    }
    float2 w = worldPos.xz;
    float swell = sin(w.y * 1.9 + 1.4 * sin(w.x * 0.55) + detailPhase_wakeAmp_surfScale.x)
        + 0.6 * sin(w.x * 2.7 - w.y * 0.8 + detailPhase_wakeAmp_surfScale.y);
    reach *= lerp(0.25, 1.0, step(-0.35, swell)) * lerp(1.0, 0.75, exposed);
    return float4(color, floor(reach * 3.0 + 0.3) / 3.0 * dusk);
}

float waveCrestFoam(float3 wave, float k)
{
    float kh = k * wave.x;
    float energy = length(float3(kh, wave.y, wave.z));
    return smoothstep(0.90, 0.99, kh / max(energy, 0.0001))
        * smoothstep(0.12, 0.50, energy);
}

float2 nordicBand(float2 p, float span, float2 dir, float density, float phase, float tileWidth)
{
    float2 across = float2(dir.y, -dir.x);
    float2 uv = float2(0.64 * dot(p, across), dot(p, dir)) * density - float2(0.0, phase);
    float lod = log2(max(1.0, span * density));
    float2 tilt = nordicTile.SampleLevel(nordicTileSmp, uv / tileWidth, lod).rg - 128.0 / 255.0;
    return 0.64 * tilt.x * across + tilt.y * dir;
}

float2 nordicSwellBands(float2 p, float span, float2 swellDir, float tileWidth)
{
    float2 side = float2(-swellDir.y, swellDir.x);
    float2 chopDir = normalize(swellDir + side * 0.14);
    float2 chopDir2 = normalize(swellDir - side * 0.18);
    float2 swell = nordicBand(p, span, swellDir, 4.0, nordicPhase.x, tileWidth);
    float2 chop = nordicBand(p, span, chopDir, 10.0, nordicPhase.y, tileWidth)
        + nordicBand(p, span, chopDir2, 17.0, nordicPhase.z, tileWidth);
    float2 fine = nordicBand(p, span, swellDir, 32.0, nordicPhase.w, tileWidth);
    return swell + 0.87 * chop + 0.55 * fine;
}

float2 nordicSlope(float2 p, float span)
{
    uint nw, nh;
    nordicTile.GetDimensions(nw, nh);
    float tileWidth = max((float)nw, 1.0);
    float2 uv = (p * float2(0.28, 0.18) - shoreFoam_gustOffset.zw) / tileWidth;
    float strength = smoothstep(0.20, 0.70, nordicTile.SampleLevel(nordicTileSmp, uv, 0.0).b);
    if (flagsA.x == 2) {
        float a0 = historyDecode.z;
        float a1 = historyDecode.w;
        float2 bands = nordicSwellBands(p, span, float2(cos(a0), sin(a0)), tileWidth);
        float windSpan = a1 - a0;
        if (abs(windSpan) > 1e-4) {
            float t = clamp((coastRect.w - a0) / windSpan, 0.0, 1.0);
            float2 bands1 = nordicSwellBands(p, span, float2(cos(a1), sin(a1)), tileWidth);
            bands = lerp(bands, bands1, t);
        }
        return (0.32 + 0.76 * strength) * bands;
    }
    float2 swellDir = float2(0.28, 0.96);
    float2 chopDir = float2(-0.82, 0.572);
    float2 chopDir2 = float2(0.71, 0.704);
    float2 fineDir = float2(0.06, 0.998);
    float2 swell = nordicBand(p, span, swellDir, 4.0, nordicPhase.x, tileWidth);
    float2 chop = nordicBand(p, span, chopDir, 10.0, nordicPhase.y, tileWidth)
        + nordicBand(p, span, chopDir2, 17.0, nordicPhase.z, tileWidth);
    float2 fine = nordicBand(p, span, fineDir, 32.0, nordicPhase.w, tileWidth);
    return (0.32 + 0.76 * strength) * (swell + 0.87 * chop + 0.55 * fine);
}

// Estimate the highest terrain angle from this water point towards the sun. The ground
// grid uses simulation X (opposite render X). Increase spacing for distant ridges.
float sunVisibility(float3 world, float strength)
{
    if (terrainRect.z == 0.0 || strength < 0.001)
        return 1.0;
    float3 sun = sunDirection_waterShadowFloor.xyz;
    float2 uv = (float2(-world.x, world.z) - terrainRect.xy) * terrainRect.zw;
    float2 stepUv = normalize(float2(-sun.x, sun.z)) * terrainRect.zw;
    // Approximate the sky disc by the slopes to its bottom and top edges (radius 0.047 rad).
    float elevation = asin(sun.y);
    float low = tan(elevation - 0.047);
    float high = tan(elevation + 0.047);
    float horizon = low;
    float d = 32.0;
    for (int i = 0; i < 48; ++i) {
        // Heights are unsigned 16-bit centimetres. No more distant sample can block the disc.
        if (d * horizon > 655.35 - world.y)
            break;
        float2 at = uv + d * stepUv;
        if (any(at < 0.0) || any(at > 1.0))
            break;
        float2 packedHeight = terrainHeights.SampleLevel(terrainSmp, at, 0.0).rg;
        float height = dot(packedHeight, float2(652.8, 2.55));
        if (height > 0.0) {
            horizon = max(horizon, (height - world.y) / d);
            if (horizon >= high)
                return 0.0;
        }
        d += max(32.0, d * 0.11);
    }
    return 1.0 - smoothstep(low, high, horizon);
}

float3 nordicColor(
    float3 base, float3 reflection, float coverage, float3 normal, float3 viewDir,
    float skyline, out float glint)
{
    float cosine = clamp(dot(normal, viewDir), 0.0, 1.0);
    float fresnel = 0.04 + 0.96 * pow(1.0 - cosine, 3.8);
    reflection.g = max(reflection.g, 0.84 * reflection.b);
    float3 color = sqrt(lerp(base * base, reflection * reflection, coverage * fresnel));
    float luma = dot(color, float3(0.24, 0.66, 0.10));
    float level = lerp(round(luma * 13.0) / 13.0, luma, skyline);
    if (nordicOptions.w == 1.0) {
        level = lerp(round(luma * 26.0) / 26.0, luma, skyline);
    }
    if (nordicOptions.w == 2.0) {
        level = luma;
    }
    float3 ink = lerp(float3(0.016, 0.09, 0.19), float3(0.61, 0.86, 0.91), level);
    color = lerp(color + level - luma, ink, 0.18);
    float shine = max(0.0, dot(normal, normalize(viewDir + normalize(sunDirection_waterShadowFloor.xyz))));
    glint = min(1.0, round(pow(shine, 940.0) * 4.0) * 0.375);
    if (nordicOptions.y == 1.0) {
        glint *= 0.4;
    }
    if (nordicOptions.y == 2.0) {
        glint = 0.0;
    }
    return color;
}

float4 main(FsIn input) : SV_Target0
{
    float footprint = max(length(ddx(input.worldPosition.xz)),
        length(ddy(input.worldPosition.xz))) * detailPhase_wakeAmp_surfScale.w;
    float boatDistance = length(input.worldPosition.xz - wavePatch.xy);
    int physicalWaves = flagsA.x;
    int waterPatchPass = flagsA.y;
    float2 coastField, coastDx, coastDz;
    coastSample(input.worldPosition.xz, coastField, coastDx, coastDz);
    bool flatShore = physicalWaves == 2 && coastRect.z > 0.0
        && coastField.x == 0.0 && coastField.y >= 5.0;
    if (waterPatchPass == 1 && boatDistance < wavePatch.w && !flatShore) {
        discard;
    }
    if (waterPatchPass == 2 && boatDistance >= wavePatch.w) {
        discard;
    }

    float3 waterLight = waterLight_glintSheen.xyz;
    float3 base = objectColor.rgb
        * input.vertexColor.rgb * waterLight;
    float3 normal = normalize(input.worldNormal);
    float weight = 0.0;
    float4 place = atlasPlace(input.worldPosition.xz, weight);
    float exposed = exposure(input.worldPosition.xz, place, weight);
    float gust = gustAmount(input.worldPosition.xz, exposed);

    float swellFoam = 0.0;
    float objectCrestFoam = 0.0;
    float3 wake = float3(0.0, 0.0, 0.0);
    float3 wakeScale = coastWakeScale(input.worldPosition.xz);
    float3 vessel = vesselWake(input.worldPosition.xz).xyz;
    float3 storm = stormWave(input.worldPosition.xz).xyz;
    float3 radial = radialWave(input.worldPosition.xz).xyz;
    vessel = float3(vessel.x * wakeScale.x, vessel.yz * wakeScale.x + vessel.x * wakeScale.yz);
    storm = float3(storm.x * wakeScale.x, storm.yz * wakeScale.x + storm.x * wakeScale.yz);
    radial = float3(radial.x * wakeScale.x, radial.yz * wakeScale.x + radial.x * wakeScale.yz);
    int waterfrontWater = flagsA.z;

    if (physicalWaves != 0) {
        float3 ambient = ambientWaves(input.worldPosition.xz, footprint);
        if (physicalWaves == 2) {
            swellFoam = coastalWhitecap(ambient, input.worldPosition.xz, historyDecode.zw)
                * (1.0 - smoothstep(wavePatch.z, wavePatch.w, boatDistance));
        }
        float2 slope = ambient.yz;
        float surfaceHeight = ambient.x;
        float3 localWake = crossingWake(input.worldPosition.xz, cameraPosition_crossingTime.w)
            + playerWake(input.worldPosition.xz, objectCrestFoam);
        localWake = float3(
            localWake.x * wakeScale.x, localWake.yz * wakeScale.x + localWake.x * wakeScale.yz);
        objectCrestFoam *= wakeScale.x;
        wake = localWake + vessel + storm + radial;
        slope += wake.yz;
        surfaceHeight += wake.x;
        if (waterPatchPass != 0) {
            float span = wavePatch.w - wavePatch.z;
            float t = clamp((boatDistance - wavePatch.z) / span, 0.0, 1.0);
            float fade = 1.0 - t * t * (3.0 - 2.0 * t);
            float2 fadeGradient = -6.0 * t * (1.0 - t) / span
                * (input.worldPosition.xz - wavePatch.xy) / max(boatDistance, 0.001);
            slope = slope * fade + surfaceHeight * fadeGradient;
        }
        if (waterfrontWater != 0 && flagsD.x == 0) {
            slope *= lerp(0.55, 1.0, exposed);
        }
        normal = normalize(float3(-slope.x, 1.0, -slope.y));
        base *= float3(0.78, 0.94, 1.0) * (0.95 + 0.35 * dot(normal.xz, float2(0.7, 0.7)));
    } else {
        base *= float3(0.72, 0.90, 1.0);
    }

    if (waterfrontWater != 0) {
        float2 detail;
        if (physicalWaves == 2) {
            float a0 = historyDecode.z;
            float a1 = historyDecode.w;
            float2 w0 = float2(cos(a0), sin(a0));
            float2 c0 = normalize(w0 + 0.16 * float2(w0.y, -w0.x));
            float lr0 = dot(w0, input.worldPosition.xz) * 1.65 - detailPhase_wakeAmp_surfScale.x;
            float sr0 = dot(c0, input.worldPosition.xz) * 3.7 - detailPhase_wakeAmp_surfScale.y;
            detail = w0 * cos(lr0) * resolved(1.65, footprint)
                + c0 * cos(sr0) * 0.45 * resolved(3.7, footprint);
            float windSpan = a1 - a0;
            if (abs(windSpan) > 1e-4) {
                float t = clamp((coastRect.w - a0) / windSpan, 0.0, 1.0);
                float2 w1 = float2(cos(a1), sin(a1));
                float2 c1 = normalize(w1 + 0.16 * float2(w1.y, -w1.x));
                float lr1 = dot(w1, input.worldPosition.xz) * 1.65 - detailPhase_wakeAmp_surfScale.x;
                float sr1 = dot(c1, input.worldPosition.xz) * 3.7 - detailPhase_wakeAmp_surfScale.y;
                float2 detail1 = w1 * cos(lr1) * resolved(1.65, footprint)
                    + c1 * cos(sr1) * 0.45 * resolved(3.7, footprint);
                detail = lerp(detail, detail1, t);
            }
        } else {
            float2 wind = float2(-0.6, -0.8);
            float2 crossing = float2(0.8, -0.6);
            float longRipple = dot(wind, input.worldPosition.xz) * 1.65 - detailPhase_wakeAmp_surfScale.x;
            float shortRipple = dot(crossing, input.worldPosition.xz) * 3.7 - detailPhase_wakeAmp_surfScale.y;
            detail = wind * cos(longRipple) * resolved(1.65, footprint)
                + crossing * cos(shortRipple) * 0.45 * resolved(3.7, footprint);
        }
        float2 slope = normal.xz + detail * lerp(0.004, 0.035, exposed) * (1.0 + 1.2 * gust);
        normal = normalize(float3(slope.x, normal.y, slope.y));
        base *= lerp(float3(0.97, 1.01, 1.0), float3(1.04, 1.07, 0.98), exposed);
        float shallow = (1.0 - smoothstep(0.8, 2.0, place.y)) * weight;
        float shore = (1.0 - smoothstep(0.5, 4.0, place.x)) * weight;
        base = lerp(base, base * float3(1.06, 1.10, 1.0) + float3(0.02, 0.03, 0.01), 0.35 * shallow);
        base *= 1.0 + 0.06 * shore;
        base *= 1.0 - 0.14 * gust;
    }

    float historyFoam = 0.0;
    float2 ripples = historySlope(input.worldPosition.xz, footprint, historyFoam)
        * (waterfrontWater != 0 ? lerp(1.25, 0.85, exposed) : 1.0);
    if (flagsE.y != 0) {
        normal = normalize(float3(normal.x - ripples.x * normal.y, normal.y,
            normal.z - ripples.y * normal.y));
        base *= 1.0 + 0.35 * dot(ripples, float2(0.7, 0.7));
    }

    int nordicEnabled = flagsC.y;
    if (nordicEnabled != 0) {
        float2 tilt = nordicSlope(input.worldPosition.xz, footprint);
        if (nordicOptions.x == 1.0) {
            tilt *= 0.5;
        }
        if (nordicOptions.x == 2.0) {
            tilt *= 1.5;
        }
        if (waterfrontWater != 0) {
            tilt *= lerp(0.45, 1.0, exposed);
        }
        normal = normalize(normal - float3(tilt.x, 0.0, tilt.y) * normal.y);
        float3 body = float3(0.025, 0.29, 0.36);
        if (nordicOptions.z == 1.0) {
            body = float3(0.045, 0.25, 0.44);
        }
        if (nordicOptions.z == 2.0) {
            body = float3(0.05, 0.33, 0.29);
        }
        if (waterfrontWater != 0 && flagsB.z != 0) {
            float3 transmission = exp(-float3(1.13, 0.42, 0.29) * place.y);
            body += float3(0.16, 0.15, 0.04) * transmission * weight;
        }
        base = body * waterLight;
        base *= 1.0 + clamp(dot(tilt, float2(0.65, 1.15)), -0.36, 0.44);
    }

    float3 viewDirection = normalize(cameraPosition_crossingTime.xyz - input.worldPosition);
    float3 lamplight = waterLocalLight(input.worldPosition, normal, viewDirection);
    if (flagsA.w == 0) {
        base = shoreShade(
            lerp(base, float3(0.65, 0.78, 0.80) * waterLight, 0.55 * historyFoam),
            input.worldPosition, input.position);
        base = shoreTone(base, input.worldPosition, place, weight);
        return float4(base * waterShadow(input.worldPosition) + lamplight, 1.0);
    }

    float4 reflectedPosition = mul(reflectionViewProjection, float4(input.worldPosition, 1.0));
    float2 reflNdc = reflectedPosition.xy / max(reflectedPosition.w, 0.0001);
    float2 reflectionUv = float2(reflNdc.x * 0.5 + 0.5, 0.5 - reflNdc.y * 0.5);
    float2 ripple = float2(
        sin(input.worldPosition.x * 0.09 + reflectionRipplePhase.x)
            + sin(input.worldPosition.z * 0.05 - reflectionRipplePhase.y),
        sin(input.worldPosition.z * 0.08 + reflectionRipplePhase.z)
            + sin(input.worldPosition.x * 0.04 + reflectionRipplePhase.w)) * 0.0025;
    if (physicalWaves != 0) {
        ripple = normal.xz * 0.08;
    }
    if (waterfrontWater != 0 && physicalWaves == 0) {
        ripple = normal.xz * 0.06 + ripple * lerp(0.25, 0.75, exposed);
    }
    float skyline = 0.0;
    if (nordicEnabled != 0) {
        if (waterfrontWater != 0) {
            skyline = 1.0 - smoothstep(0.10, 0.30, viewDirection.y);
        }
        float2 grid = float2(320.0, 200.0);
        float2 offset = -normal.xz * float2(0.09, 0.24);
        ripple = lerp(round(offset * grid * 0.5) * 2.0 / grid, offset, skyline);
        if (nordicOptions.w == 1.0) {
            ripple = lerp(round(offset * grid) / grid, offset, skyline);
        }
        if (nordicOptions.w == 2.0) {
            ripple = offset;
        }
    }
    reflectionUv += float2(ripple.x, -ripple.y);
    float2 edge = min(reflectionUv, float2(1.0, 1.0) - reflectionUv);
    float coverage = smoothstep(0.0, 0.025, min(edge.x, edge.y));
    if (reflectedPosition.w <= 0.0) {
        coverage = 0.0;
    }
    reflectionUv = clamp(reflectionUv, float2(0.004, 0.004), float2(0.996, 0.996));
    float3 reflection = reflectionTexture.SampleLevel(reflectionSmp, reflectionUv, 0.0).rgb;
    float viewDot = max(0.0, dot(normal, viewDirection));
    float reflectionAmount = lerp(0.10, physicalWaves != 0 ? 0.30 : 0.42,
        (1.0 - viewDot) * (1.0 - viewDot));
    if (waterfrontWater != 0) {
        reflectionAmount = lerp(0.13, lerp(0.38, 0.25, exposed),
            (1.0 - viewDot) * (1.0 - viewDot));
    }
    reflectionAmount *= 1.0 - 0.5 * gust;
    float3 color = lerp(base, reflection * float3(0.96, 0.99, 1.0), reflectionAmount * coverage);
    float glint = 0.0;
    float3 glintColor = glintColor_glintSparkle.xyz;
    if (any(glintColor > 0.0)) {
        glint = 0.75 * sunGlitter(input.worldPosition, normal, viewDirection, footprint, exposed);
        glint = max(glint, sunSheen(input.worldPosition, normal, viewDirection, exposed));
    }
    float shine = 0.0;
    float3 highlight = 0.0;
    if (nordicEnabled != 0) {
        color = nordicColor(base, reflection, coverage, normal, viewDirection, skyline, shine);
    } else if (physicalWaves != 0) {
        float3 halfVector = normalize(viewDirection + normalize(sunDirection_waterShadowFloor.xyz));
        highlight = waterfrontWater != 0
            ? float3(0.09, 0.10, 0.085) * lerp(0.25, 1.0, exposed)
            : float3(0.28, 0.25, 0.17);
        shine = pow(max(dot(normal, halfVector), 0.0), 96.0);
    }
    float visible = sunVisibility(input.worldPosition, max(glint, shine));
    float3 lit = shine * visible * highlightTint_windowLight.xyz;
    if (nordicEnabled != 0) {
        color = lerp(color, float3(0.95, 0.99, 1.0), lit)
            + float3(0.12, 0.22, 0.18) * clamp(wake.x, 0.0, 1.0) * waterLight;
    } else {
        color += highlight * lit;
    }

    if (detailPhase_wakeAmp_surfScale.z > 0.0 || flagsD.y > 0 || vesselMotion.y > 0.0
        || stormArea.w > 0.0 || radial.x > 0.0) {
        float wakeHeight = wake.x - vessel.x - storm.x;
        float crest = flagsD.x != 0
            ? clamp(objectCrestFoam, 0.0, 1.0) * clamp(wakeHeight / 0.3, 0.0, 1.0)
            : clamp(wakeHeight / 0.38, 0.0, 1.0);
        float foam = crest * 0.65;
        foam = max(foam, 0.38 * waveCrestFoam(vessel, 6.2831853 / max(vesselShape.y, 0.001)));
        foam = max(foam, 0.28 * waveCrestFoam(storm, 0.42));
        foam = max(foam, 0.8 * waveCrestFoam(radial, 0.4));
        float2 stormDelta = (input.worldPosition.xz - stormArea.xy) / max(stormArea.z, 1.0);
        float stormT = max(0.0, 1.0 - dot(stormDelta, stormDelta));
        float stormShade = stormT * stormT;
        if (stormArea.w > 0.0) {
            color *= 1.0 - 0.32 * stormShade;
        }
        color = lerp(color, float3(0.65, 0.78, 0.80) * waterLight, foam);
    }
    float3 histColor = (physicalWaves == 2)
        ? lerp(float3(0.68, 0.82, 0.85), float3(0.90, 0.98, 1.0),
            smoothstep(0.35, 0.85, historyFoam))
        : float3(0.65, 0.78, 0.80);
    float histStrength = (physicalWaves == 2) ? lerp(0.55, 0.82, historyFoam) : 0.55;
    color = lerp(color, histColor * waterLight, histStrength * historyFoam);
    if (physicalWaves == 2) {
        color = lerp(color, float3(0.90, 0.98, 1.0) * waterLight, swellFoam);
    }
    color = shoreShade(color, input.worldPosition, input.position);
    color = shoreTone(color, input.worldPosition, place, weight);
    color = lerp(color, glintColor, glint * visible);
    float4 streak = duskStreak(input.worldPosition, reflectionUv, exposed);
    color = lerp(color, streak.rgb, streak.a * coverage);
    return float4(color * waterShadow(input.worldPosition) + lamplight, 1.0);
}
