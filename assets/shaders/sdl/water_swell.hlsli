float shoreHash(float2 cell)
{
    return frac(sin(dot(cell, float2(127.1, 311.7))) * 43758.5453);
}

float shoreNoise(float2 p)
{
    float2 i = floor(p);
    float2 f = frac(p);
    f = f * f * (3.0 - 2.0 * f);
    return lerp(
        lerp(shoreHash(i), shoreHash(i + float2(1.0, 0.0)), f.x),
        lerp(shoreHash(i + float2(0.0, 1.0)), shoreHash(i + float2(1.0, 1.0)), f.x),
        f.y);
}

// A 48 x 48 clip of the fixed coast grid, centred on the player. Each uint
// holds two gain / phase-advance pairs. Outside the patch the sea is flat.
float2 coastNode(uint2 cell)
{
    uint index = cell.y * 48u + cell.x;
    uint pair = coastNodes[index / 8u][(index / 2u) % 4u];
    uint n = pair >> (16u * (index % 2u));
    return float2(n & 255u, (n >> 8u) & 255u) * float2(1.0, 5.0) / 255.0;
}

void coastSample(float2 world, out float2 field, out float2 dx, out float2 dz)
{
    field = float2(1.0, 0.0);
    dx = float2(0.0, 0.0);
    dz = float2(0.0, 0.0);
    if (coastRect.z > 0.0) {
        float2 p = clamp((world - coastRect.xy) * coastRect.z, 0.0, 46.999);
        uint2 cell = (uint2)p;
        float2 t = frac(p);
        float2 a = coastNode(cell);
        float2 b = coastNode(cell + uint2(1, 0));
        float2 c = coastNode(cell + uint2(0, 1));
        float2 d = coastNode(cell + uint2(1, 1));
        field = lerp(lerp(a, b, t.x), lerp(c, d, t.x), t.y);
        dx = lerp(b - a, d - c, t.y) * coastRect.z;
        dz = lerp(c - a, d - b, t.x) * coastRect.z;
    }
}

// Shoreline wake taper from coastal phase advance (5 m at shore -> 0, <= 3.75 m -> 1).
// Independent of upwind island shelter so sheltered bays keep healthy wakes.
float3 coastWakeScale(float2 world)
{
    if (coastRect.z <= 0.0) {
        return float3(1.0, 0.0, 0.0);
    }
    float2 field, dx, dz;
    coastSample(world, field, dx, dz);
    float s = clamp(4.0 * (1.0 - field.y / 5.0), 0.0, 1.0);
    float gain = s * s * (3.0 - 2.0 * s);
    float dg = (s > 0.0 && s < 1.0) ? (-4.8 * s * (1.0 - s)) : 0.0;
    return float3(gain, dg * dx.y, dg * dz.y);
}

// The same deep-water profile as boat_water.c. All three passes use render-space X/Z.
// xy = wave vector, z = amplitude, w = reduced clock phase plus initial phase.
float3 naturalSwell(float2 world)
{
    float2 field, dx, dz;
    coastSample(world, field, dx, dz);
    float2 wind = normalize(waveParameters[0].xy);
    world += wind * field.y;
    float3 surface = float3(0.0, 0.0, 0.0);
    for (int i = 0; i < 10; ++i) {
        float4 w = waveParameters[i];
        float phase = dot(w.xy, world) - w.w;
        float sn = sin(phase);
        float ka = length(w.xy) * w.z;
        float height = w.z * (sn + ka * (sn * sn - 0.5));
        float derivative = w.z * cos(phase) * (1.0 + 2.0 * ka * sn);
        surface += float3(height, derivative * w.xy);
    }
    surface.yz += float2(dx.y, dz.y) * dot(surface.yz, wind);
    surface.yz = surface.yz * field.x + surface.x * float2(dx.x, dz.x);
    surface.x *= field.x;
    return surface;
}

// White water forms high on a steep advancing face. Break the lip into short streaks.
// A fixed spatial pattern leaves fragments behind as the crest moves through it.
float whitecap(float3 surface, float2 world)
{
    float2 wind = normalize(waveParameters[0].xy);
    float face = -dot(surface.yz, wind);
    float2 p = float2(dot(world, wind), dot(world, float2(-wind.y, wind.x)));
    float clump = shoreNoise(p * float2(0.7, 0.37));
    float flecks = shoreNoise(p * float2(3.1, 1.8));
    float steep = smoothstep(0.17, 0.39, face + 0.18 * (clump - 0.5));
    float lace = smoothstep(0.30, 0.78, 0.55 * clump + 0.45 * flecks);
    return smoothstep(0.6, 1.7, surface.x) * steep * lace;
}

// Incoming swell exposure (0..1) from the coast window without extra uniforms.
// Upwind samples look out into the approaching sea; island interiors have gain = 0.
float coastExposure(float2 world, float2 wind)
{
    if (coastRect.z <= 0.0) {
        return 1.0;
    }
    float2 f0, f1, f2, dx, dz;
    coastSample(world, f0, dx, dz);
    coastSample(world - wind * 18.0, f1, dx, dz);
    coastSample(world - wind * 30.0, f2, dx, dz);
    float nearExp = smoothstep(0.10, 0.42, f1.x) * smoothstep(0.35, 0.80, f2.x);
    float openExp = smoothstep(0.28, 0.72, f0.x);
    return max(openExp, nearExp);
}

// Phase-warped incident Trial D swell before coastal amplitude attenuation.
// Drives shoaling breakers and shore surf where surface height tapers to zero at rocks.
float3 naturalSwellIncident(float2 world, out float2 field)
{
    float2 dx, dz;
    coastSample(world, field, dx, dz);
    float2 wind = normalize(waveParameters[0].xy);
    world += wind * field.y;
    float3 surface = float3(0.0, 0.0, 0.0);
    for (int i = 0; i < 10; ++i) {
        float4 w = waveParameters[i];
        float phase = dot(w.xy, world) - w.w;
        float sn = sin(phase);
        float ka = length(w.xy) * w.z;
        float height = w.z * (sn + ka * (sn * sn - 0.5));
        float derivative = w.z * cos(phase) * (1.0 + 2.0 * ka * sn);
        surface += float3(height, derivative * w.xy);
    }
    surface.yz += float2(dx.y, dz.y) * dot(surface.yz, wind);
    return surface;
}

// Open-sea whitecaps plus coastal shoaling breakers and surf bands on exposed banks.
// Sheltered lee water has low coastExposure and stays calm.
float coastalWhitecap(float3 surface, float2 world)
{
    float cap = whitecap(surface, world);
    if (coastRect.z <= 0.0) {
        return cap;
    }
    float2 field, dx, dz;
    coastSample(world, field, dx, dz);
    if (field.y <= 0.25) {
        return cap;
    }
    float2 wind = normalize(waveParameters[0].xy);
    float exposed = coastExposure(world, wind);
    if (exposed <= 0.005) {
        return cap;
    }
    float3 raw = naturalSwellIncident(world, field);
    float rawFace = -dot(raw.yz, wind);
    float2 p = float2(dot(world, wind), dot(world, float2(-wind.y, wind.x)));
    float clump = shoreNoise(p * float2(0.85, 0.42));
    float flecks = shoreNoise(p * float2(3.6, 2.2));
    float lace = smoothstep(0.24, 0.74, 0.55 * clump + 0.45 * flecks);
    float shoal = smoothstep(0.35, 4.2, field.y) * exposed;
    float breakSteep = smoothstep(0.09, 0.30, rawFace + 0.16 * (clump - 0.5));
    float breakHigh = smoothstep(0.22, 1.05, raw.x);
    float breaker = shoal * breakSteep * breakHigh * lace;
    float nearShore = smoothstep(3.8, 4.95, field.y) * exposed;
    float surge = smoothstep(-0.28, 0.55, raw.x + 0.24 * (clump - 0.5));
    float surf = nearShore * surge * lace * 0.90;
    return max(cap, max(breaker, surf));
}
