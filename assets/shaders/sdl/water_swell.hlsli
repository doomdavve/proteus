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

// The same deep-water profile as boat_water.c. All three passes use render-space X/Z.
// xy = wave vector, z = amplitude, w = reduced clock phase plus initial phase.
float3 naturalSwell(float2 world)
{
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
