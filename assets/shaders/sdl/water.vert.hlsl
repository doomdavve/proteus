// Waterfront physical water vertex shader (SDL_GPU),
// matching assets/shaders/waterfront_water.vs.

Texture2D<float4> objectWakeData : register(t0, space0);
SamplerState objectWakeSmp : register(s0, space0);
Texture2D<float4> stampField : register(t1, space0);
SamplerState stampFieldSmp : register(s1, space0);

cbuffer WaterVsUniforms : register(b0, space1)
{
    float4x4 viewProjection;
    float4x4 matModel;
    float4x4 matNormal;
    int4 waveFlags;       // x: physicalWaves (2: natural swell), y: waterPatchPass (0/1/2), z: playerWakeCount, w: objectWakeEnabled
    int4 objectFlags;     // x: objectWakePlayerCount, y: read stampField, z/w: pad
    float4 wakeParams;    // x: wakeAmplitude, y: crossingWakeTime, z: wakeOffset.x, w: wakeOffset.y
    float4 objectLives;   // x: objectWakeLife, y: objectWakeTrafficLife, z/w: pad
    float4 stampRect;     // As water.frag's.
    float4 wavePatch;     // xy: boat world XZ, z: full disp radius, w: zero disp radius
    float4 waveParameters[10];
    float4 radialOrigin[4];
    float4 radialMotion[4];
    float4 stormArea;
    float4 stormPhase;
    float4 stormMotion;
    float4 vesselOrigin;
    float4 vesselMotion;
    float4 vesselShape;
    float4 coastRect;
    uint4 coastNodes[288];
};

cbuffer WaterVsLegacyWakes : register(b1, space1)
{
    float4 playerWakeOrigins[64];
    float4 playerWakeParameters[64];
};

#include "water_swell.hlsli"

struct VsIn
{
    float3 position : TEXCOORD0;
    float4 normal_occ : TEXCOORD1;
    float2 texcoord : TEXCOORD2;
    float4 color : TEXCOORD3;
};

struct VsOut
{
    float4 position : SV_Position;
    float2 uv : TEXCOORD0;
    float4 vertexColor : TEXCOORD1;
    float3 worldPosition : TEXCOORD2;
    float3 worldNormal : TEXCOORD3;
};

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
    world -= wakeParams.zw;
    float emitted = (-world.x + 24.0) / 4.0;
    float age = clock - emitted;
    if (wakeParams.x == 0.0 || emitted <= 0.0 || emitted >= 12.0 || age <= 0.0 || age >= 12.0) {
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
    return wakeParams.x * float3(window * envelope * f,
        -((dw * envelope - window * de) * f + window * envelope * df * 2.4) / 4.0,
        window * envelope * df * (world.y + 8.0) / radius);
}

float3 objectWakePiece(float2 p, float4 a, float4 b, float life)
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
    return b.z * float3(envelope * window * shape, gradient.x, gradient.y);
}

float3 objectWake(float2 p)
{
    // Every wake there is, in one read. Beyond the field are only the players'.
    if (objectFlags.y != 0) {
        float2 uv = (p - stampRect.xy) * stampRect.z;
        if (all(uv >= stampRect.w) && all(uv <= 1.0 - stampRect.w)) {
            return stampField.SampleLevel(stampFieldSmp, uv, 0.0).xyz;
        }
    }
    uint ow, oh;
    objectWakeData.GetDimensions(ow, oh);
    float2 oSize = float2((float)ow, (float)oh);
    float3 result = float3(0.0, 0.0, 0.0);
    int count = waveFlags.z;
    for (int i = 0; i < 256; ++i) {
        if (i >= count) {
            break;
        }
        float4 a = objectWakeData.SampleLevel(
            objectWakeSmp, (float2((float)i, 0.0) + 0.5) / oSize, 0.0);
        float4 b = objectWakeData.SampleLevel(
            objectWakeSmp, (float2((float)i, 1.0) + 0.5) / oSize, 0.0);
        float life = (i >= objectFlags.x && objectLives.y > 0.0) ? objectLives.y : objectLives.x;
        result += objectWakePiece(p, a, b, life);
    }
    return result;
}

float3 playerWake(float2 p)
{
    if (waveFlags.w != 0) {
        return objectWake(p);
    }
    float sum = 0.0;
    float weight = 0.0;
    float2 sumG = float2(0.0, 0.0);
    float2 weightG = float2(0.0, 0.0);
    int count = min(waveFlags.z, 64);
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

VsOut main(VsIn input)
{
    VsOut output;
    float3 position = input.position;
    int physicalWaves = waveFlags.x;
    int waterPatchPass = waveFlags.y;
    if (physicalWaves != 0 && waterPatchPass != 1) {
        if (physicalWaves == 2) {
            position.y = naturalSwell(position.xz).x;
        } else {
            position.y = 0.0;
            for (int i = 0; i < 3; ++i) {
                float4 w = waveParameters[i];
                position.y += w.z * sin(dot(w.xy, position.xz) - w.w);
            }
        }
        float wakeY = crossingWake(position.xz, wakeParams.y).x + playerWake(position.xz).x
            + vesselWake(position.xz).x + stormWave(position.xz).x + radialWave(position.xz).x;
        if (wakeY != 0.0) {
            position.y += wakeY * coastWakeScale(position.xz).x;
        }
        if (waterPatchPass == 2) {
            position.y *= 1.0 - smoothstep(
                wavePatch.z, wavePatch.w, length(position.xz - wavePatch.xy));
        }
    }
    float4 worldPos = mul(matModel, float4(position, 1.0));
    output.position = mul(viewProjection, worldPos);
    output.uv = input.texcoord;
    output.vertexColor = (physicalWaves != 0 && waterPatchPass != 0)
        ? float4(45.0, 79.0, 104.0, 255.0) / 255.0 : input.color;
    output.worldPosition = worldPos.xyz;
    if (physicalWaves != 0) {
        output.worldNormal = float3(0.0, 1.0, 0.0);
    } else {
        float3 wn = mul(matNormal, float4(input.normal_occ.xyz, 0.0)).xyz;
        float wnLen = length(wn);
        output.worldNormal = wnLen > 1e-6 ? (wn / wnLen) : float3(0.0, 1.0, 0.0);
    }
    return output;
}
