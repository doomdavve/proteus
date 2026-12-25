// Waterfront city, facades, ground, windows, dual shadow maps, clustered + fallback local lights,
// reflection clip, ghost Bayer dither, and atmosphere fragment shader (SDL_GPU),
// matching assets/shaders/waterfront_city.fs.

Texture2D<float4> albedoTex : register(t0, space2);
SamplerState albedoSmp : register(s0, space2);
Texture2D<float> shadowMap : register(t1, space2);
SamplerState shadowSmp : register(s1, space2);
Texture2D<float> farShadowMap : register(t2, space2);
SamplerState farShadowSmp : register(s2, space2);
Texture2D<float4> facadeData : register(t3, space2);
SamplerState facadeDataSmp : register(s3, space2);
Texture2D<float4> lightClusters : register(t4, space2);
SamplerState lightClustersSmp : register(s4, space2);

cbuffer CityFrameUniforms : register(b0, space3)
{
    float4 ambientColor_occ;             // xyz: ambientColor, w: ambientOcclusion
    float4 directionalColor_intensity;   // xyz: directionalColor, w: directionalIntensity
    float4 directionalDirection_shadows; // xyz: directionalDirection, w: shadowsEnabled (0 or 1)
    float4x4 lightViewProjection;
    float4x4 farLightViewProjection;
    float4 farShadow_atmo_refl;          // x: farShadowsEnabled, y: farShadowTexel, z: atmosphereEnabled, w: reflectionPass
    float4 cameraPosition_fogStart;      // xyz: cameraPosition, w: fogStart
    float4 fogColor_fogEnd;              // xyz: fogColor, w: fogEnd
    float4 fog_emissive_ghost_winLight;  // x: fogOpacity, y: emissiveGain, z: ghostPixelScale, w: windowLight
    float4 windowLit_minute;             // xyz: windowLit, w: (float)windowMinute
    float4 windowDark_mask;              // xyz: windowDark, w: windowMask (0 or 1)
    float4 windowMean;                   // lit share per lighting profile (0..3)
    float4 windowAnchor_range_localCnt;  // xy: windowMaskAnchor, z: windowMaskRange, w: (float)localLightCount
    float4 lightClusterLayout;           // x: cell m, y: grid slots/axis, z: slot base, w: index base
    int4 lightClusterParams;             // x: lightClusterMode, y: lightClusterCount, z/w: pad
    float4 localLightPositionRadius[32];
    float4 localLightColorIntensity[32];
    float4 localLightDirection[32];
    float4 localLightCone[32];
};

cbuffer CityDrawUniforms : register(b1, space3)
{
    int groundPass;
    int facadePass;
    int windowPass;
    float ghostOpacity;
};

struct FsIn
{
    float4 position : SV_Position;
    float2 uv : TEXCOORD0;
    float4 vertex_color : TEXCOORD1;
    float3 world_position : TEXCOORD2;
    float3 world_normal : TEXCOORD3;
    float occlusion : TEXCOORD4;
    nointerpolation float4 object_color : TEXCOORD5;
    nointerpolation int emissive : TEXCOORD6;
    nointerpolation int facade_id : TEXCOORD7;
};

// GLSL mod(): always non-negative for y > 0 (unlike HLSL fmod()).
float gl_mod(float x, float y)
{
    return x - y * floor(x / y);
}

float2 gl_mod2(float2 x, float2 y)
{
    return x - y * floor(x / y);
}

float ground_hash(float2 cell)
{
    float3 p = frac(float3(cell.x, cell.y, cell.x) * float3(0.1031, 0.1030, 0.0973));
    p += dot(p, p.yzx + 33.33);
    return frac((p.x + p.y) * p.z);
}

float ground_noise(float2 p)
{
    float2 cell = floor(p);
    float2 t = frac(p);
    t = t * t * (3.0 - 2.0 * t);
    return lerp(
        lerp(ground_hash(cell), ground_hash(cell + float2(1.0, 0.0)), t.x),
        lerp(ground_hash(cell + float2(0.0, 1.0)), ground_hash(cell + float2(1.0, 1.0)), t.x),
        t.y) - 0.5;
}

float ground_detail(float2 p, float scale, float pixelWidth)
{
    float visible = 1.0 - smoothstep(scale * 0.25, scale, pixelWidth);
    return ground_noise(p / scale) * visible;
}

float joint_integral(float x, float coverage)
{
    return floor(x) * coverage + min(frac(x), coverage);
}

float ground_joint(float position, float period, float width, float pixelWidth)
{
    float coverage = width / period;
    float x = position / period + coverage * 0.5;
    float footprint = max(pixelWidth / period, 0.001);
    float lineVal = (joint_integral(x + footprint * 0.5, coverage)
        - joint_integral(x - footprint * 0.5, coverage)) / footprint;
    return lerp(clamp(lineVal, 0.0, 1.0), coverage, smoothstep(0.3, 1.0, footprint));
}

float3 ground_albedo(float3 worldPos, float2 uv, float4 vcol, float2 footprint)
{
    float2 p = worldPos.xz;
    float pixelWidth = max(footprint.x, footprint.y);
    int kind = (int)(uv.x + 0.5);
    float weather = ground_detail(p, 7.0, pixelWidth);
    if (kind == 1) {
        float aggregate = ground_detail(p, 0.16, pixelWidth);
        float wear = ground_detail(p + float2(19.0, 41.0), 1.7, pixelWidth);
        return vcol.rgb * (0.91 + 0.09 * weather + 0.07 * wear + 0.10 * aggregate);
    }
    if (kind == 4) {
        float clumps = ground_detail(p, 0.65, pixelWidth);
        float patches = ground_detail(p + float2(7.0, 13.0), 2.4, pixelWidth);
        return vcol.rgb * (0.97 + 0.20 * clumps + 0.14 * patches);
    }
    if (kind == 2) {
        float row = floor(p.y / 0.4);
        float x = p.x + gl_mod(row, 2.0) * 0.4;
        float joint = max(ground_joint(x, 0.8, 0.02, footprint.x),
            ground_joint(p.y, 0.4, 0.02, footprint.y));
        float tile = ground_hash(float2(floor(x / 0.8), row)) - 0.5;
        tile *= 1.0 - smoothstep(0.08, 0.3, pixelWidth);
        return vcol.rgb * (0.97 + 0.07 * weather + 0.08 * tile - 0.16 * joint);
    }
    float joint = max(ground_joint(p.x, 3.0, 0.025, footprint.x),
        ground_joint(p.y, 3.0, 0.025, footprint.y));
    float grain = ground_detail(p, 0.3, pixelWidth);
    return vcol.rgb * (0.95 + 0.12 * weather + 0.05 * grain - 0.12 * joint);
}

// Noise on a steep face: S metres along it and H metres up it, projected from the side it faces.
// LEAN shears it, so that no two layers run parallel.
float face_noise(float3 p, float2 side, float s, float h, float lean, float pixelWidth)
{
    float visible = 1.0 - smoothstep(min(s, h) * 0.25, min(s, h), pixelWidth);
    float2 along = (p.xz + lean * p.y) / s;
    return visible * lerp(ground_noise(float2(along.x, p.y / h) + 17.0),
        ground_noise(float2(along.y, p.y / h) + 53.0), side.x);
}

// A patch with a crisp outline, like those of the clouds and the water: 0 below EDGE, 1 above.
float patch(float value, float edge)
{
    return smoothstep(edge - 0.012, edge + 0.012, value);
}

float solid_hash(float3 cell)
{
    float3 p = frac(cell * float3(0.1031, 0.1030, 0.0973));
    p += dot(p, p.yzx + 33.33);
    return frac((p.x + p.y) * p.z);
}

// Noise in space, so that no slope stretches it. -0.5 to 0.5.
float solid_noise(float3 p)
{
    float3 c = floor(p);
    float3 t = frac(p);
    t = t * t * (3.0 - 2.0 * t);
    float2 o = float2(1.0, 0.0);
    float low = lerp(lerp(solid_hash(c), solid_hash(c + o.xyy), t.x),
        lerp(solid_hash(c + o.yyx), solid_hash(c + o.xyx), t.x), t.z);
    float high = lerp(lerp(solid_hash(c + o.yxy), solid_hash(c + o.xxy), t.x),
        lerp(solid_hash(c + o.yxx), solid_hash(c + o.xxx), t.x), t.z);
    return lerp(low, high, t.y) - 0.5;
}

float solid_detail(float3 p, float scale, float pixelWidth)
{
    float visible = 1.0 - smoothstep(scale * 0.25, scale, pixelWidth);
    return visible > 0.0 ? visible * solid_noise(p / scale) : 0.0;
}

// How much a surface of small lumps catches the light, about -0.5 to 0.5: the height here less the
// height a little way towards the sun. It reads as relief, and fades out as it nears a pixel.
float lump_light(float3 p, float scale, float3 toSun, float pixelWidth)
{
    float visible = 1.0 - smoothstep(scale * 0.25, scale, pixelWidth);
    return visible > 0.0
        ? visible * (solid_noise(p / scale) - solid_noise(p / scale + 0.45 * toSun)) : 0.0;
}

// Mountain land, from its height and the slope of its smoothed normal N, so that materials end in
// ragged lines rather than at the edges of the 16 m triangles. WOOD is 0..1 (birches stand there).
// Every pattern fades out as it nears a pixel. SHADE darkens the rock under its overhangs.
float3 terrain_albedo(float3 p, float3 n, float wood, float3 toSun, float pixelWidth,
    out float shade)
{
    float broad = ground_detail(p.xz, 74.0, pixelWidth);
    float mid = ground_detail(p.xz + float2(31.0, 7.0), 21.0, pixelWidth);
    float small = ground_detail(p.xz + float2(5.0, 91.0), 6.0, pixelWidth);
    float tuft = ground_detail(p.xz + float2(61.0, 23.0), 1.3, pixelWidth);
    float2 side = n.xz * n.xz + 1e-4;
    side /= side.x + side.y;
    // Near by, fray every outline: a smooth one reads as paint.
    float fray = 0.6 * solid_detail(p, 0.75, pixelWidth) + 0.7 * solid_detail(p + 37.0, 0.29, pixelWidth)
        + 0.6 * solid_detail(p + 71.0, 0.11, pixelWidth);
    mid += 0.10 * fray;
    small += 0.22 * fray;
    tuft += 0.45 * fray;

    // Bend the face before drawing on it, so that no line runs straight.
    float3 q = p;
    q.xz += 26.0 * face_noise(p, side, 60.0, 48.0, 0.0, pixelWidth);
    q.y += 30.0 * face_noise(p, side, 85.0, 120.0, 0.3, pixelWidth);
    float gully = face_noise(q, side, 47.0, 330.0, 0.12, pixelWidth);
    float rib = face_noise(q, side, 15.0, 75.0, -0.22, pixelWidth);
    float crack = face_noise(q, side, 5.0, 60.0, 0.17, pixelWidth);
    float slab = face_noise(q, side, 23.0, 13.0, 0.4, pixelWidth);
    float chip = face_noise(q, side, 5.5, 3.5, -0.5, pixelWidth);

    // Broken shelves across the face: some long, some short, none evenly spaced.
    float shelf = face_noise(q, side, 95.0, 15.0, 0.08, pixelWidth) + 0.35 * slab;
    float ledge = patch(shelf, 0.17);
    float under = patch(face_noise(q + float3(0.0, 3.5, 0.0), side, 95.0, 15.0, 0.08, pixelWidth)
        + 0.35 * slab, 0.17) * (1.0 - ledge);

    float steep = 1.0 - n.y;
    float bare = steep + 0.15 * broad + 0.12 * mid + 0.07 * small + 0.12 * gully
        + 0.12 * smoothstep(150.0, 380.0, p.y) - 0.06 * (1.0 - smoothstep(10.0, 90.0, p.y));
    bare += 0.035 * fray;
    // The sea keeps the lowest metres bare.
    // On a flat beach a metre of height is a wide strip, so the line sits lower there.
    float tide = p.y - 1.5 * mid - 1.7 * small - 0.4 * fray + 1.1 * smoothstep(0.93, 0.99, n.y);
    float shore = 1.0 - patch(tide / 10.0, 0.14);
    float rock = max(patch(bare, 0.285), shore);

    // Turf in flat tones: meadow by the shore, then heather and lichen, scree below the walls.
    float high = p.y + 130.0 * broad + 60.0 * mid;
    float tone = mid + 0.6 * small;
    float3 turf = lerp(float3(0.35, 0.49, 0.25), float3(0.41, 0.54, 0.27), patch(tone, -0.05));
    turf = lerp(turf, float3(0.48, 0.57, 0.30), patch(tone, 0.22));
    float3 heath = lerp(float3(0.41, 0.45, 0.28), float3(0.47, 0.47, 0.31), patch(tone, 0.0));
    heath = lerp(heath, float3(0.45, 0.36, 0.35), patch(small + 0.7 * broad, 0.20));
    turf = lerp(turf, heath, patch((high - 120.0) / 120.0, 0.0));
    turf = lerp(turf, float3(0.27, 0.39, 0.20), patch(wood + 0.5 * small, 0.42));
    turf *= 1.0 - 0.13 * patch(tuft + 0.4 * small, 0.17);
    float scree = patch(bare + 0.10 * rib, 0.235) * patch(mid + small, 0.0)
        * smoothstep(12.0, 40.0, p.y);
    turf = lerp(turf, float3(0.57, 0.55, 0.52) * (1.0 - 0.16 * patch(tuft + small, 0.06)), scree);

    // Granite: warm where it lies open, cool in the walls, dark in the clefts.
    float wall = smoothstep(0.36, 0.60, steep);
    float3 stone = lerp(float3(0.61, 0.585, 0.55), float3(0.49, 0.51, 0.55), wall);
    stone *= 1.0 + 0.16 * gully;
    stone *= 1.0 - 0.13 * patch(rib + 0.4 * slab, 0.06) + 0.09 * patch(slab - 0.4 * rib, 0.12);
    stone = lerp(stone, stone * float3(0.66, 0.68, 0.74), patch(crack + 0.8 * gully, 0.27));
    stone = lerp(stone, float3(0.55, 0.49, 0.39), 0.6 * patch(-gully - 0.5 * rib, 0.20) * (1.0 - wall));
    stone *= 1.0 - 0.10 * patch(chip, 0.18);
    // Grass holds on to the shelves, thinner up the wall and towards the tops.
    float green = ledge * patch(rib + 0.4 * mid + 0.55 - 0.6 * steep - p.y / 900.0, 0.0);
    stone = lerp(stone, float3(0.40, 0.48, 0.26), green);

    // Relief: tufts in the turf, blocks and grain in the rock.
    float tufts = lump_light(p, 1.1, toSun, pixelWidth)
        + 0.8 * lump_light(p + 11.0, 0.42, toSun, pixelWidth)
        + 0.7 * lump_light(p + 29.0, 0.15, toSun, pixelWidth);
    float blocks = lump_light(p + 5.0, 3.1, toSun, pixelWidth)
        + 0.8 * lump_light(p + 23.0, 0.9, toSun, pixelWidth)
        + 0.6 * lump_light(p + 41.0, 0.24, toSun, pixelWidth);
    turf *= 1.0 + 0.42 * tufts;
    stone *= 1.0 + 0.40 * blocks + 0.10 * fray;
    // Weed and wet rock below the tide line.
    stone = lerp(stone, float3(0.25, 0.25, 0.20), 0.85 * shore * (1.0 - patch(tide / 10.0, 0.045)));

    float3 color = lerp(turf, stone, rock);
    // Late snow lies in the high gullies and on their shelves.
    float snow = (p.y - 390.0) / 200.0 - 1.5 * gully - 0.8 * rib + 0.25 * ledge
        - 2.0 * max(steep - 0.36, 0.0);
    color = lerp(color, float3(0.89, 0.92, 0.96), patch(snow, 0.25));

    shade = 1.0 - 0.24 * rock * under;
    return color;
}

float3 facade_albedo(float2 p, float4 vcol, float2 footprint)
{
    float pixelWidth = max(footprint.x, footprint.y);
    int kind = (int)(vcol.a * 255.0 + 0.5);
    float weather = ground_detail(p, 6.0, pixelWidth);
    float3 color = vcol.rgb;
    if (kind == 1) {
        float row = floor(p.y / 0.09);
        float x = p.x + gl_mod(row, 2.0) * 0.13;
        float mortar = max(ground_joint(x, 0.26, 0.009, footprint.x),
            ground_joint(p.y, 0.09, 0.009, footprint.y));
        float brick = ground_hash(float2(floor(x / 0.26), row)) - 0.5;
        brick *= 1.0 - smoothstep(0.025, 0.085, pixelWidth);
        color *= 0.97 + 0.08 * brick + 0.07 * weather;
        color = lerp(color, float3(0.60, 0.56, 0.48), mortar * 0.55);
    } else if (kind == 2) {
        float grain = ground_detail(p, 0.12, pixelWidth);
        float belt = ground_joint(p.y - 0.5, 3.2, 0.10, footprint.y);
        color *= 0.98 + 0.06 * weather + 0.045 * grain - 0.10 * belt;
    } else {
        float joint = max(ground_joint(p.x - 0.5, 1.0, 0.018, footprint.x),
            ground_joint(p.y - 0.5, 3.2, 0.025, footprint.y));
        float panel = ground_hash(floor((p - 0.5) / float2(1.0, 3.2))) - 0.5;
        panel *= 1.0 - smoothstep(0.2, 0.8, pixelWidth);
        color *= 0.97 + 0.06 * panel + 0.04 * weather - 0.22 * joint;
    }
    float aa = max(footprint.y, 0.001);
    float base = 1.0 - smoothstep(1.05 - aa * 0.5, 1.05 + aa * 0.5, p.y);
    return lerp(color, color * float3(0.69, 0.72, 0.76), base);
}

uint fmix32(uint h)
{
    h ^= h >> 16;
    h *= 0x85EBCA6Bu;
    h ^= h >> 13;
    h *= 0xC2B2AE35u;
    h ^= h >> 16;
    return h;
}

bool window_lit(uint profile, uint seed, int minute)
{
    if (((((seed ^ (seed >> 15)) * 2654435761u) >> 29) >= 3u)) {
        return false;
    }
    if (minute < 0) {
        return true;
    }
    uint onBase = 960u;
    uint onSpan = 240u;
    uint offBase = 1320u;
    uint offSpan = 180u;
    uint evening = 16u;
    uint night = 3u;
    uint early = 2u;
    if (profile == 1u) {
        onBase = 420u;
        onSpan = 120u;
        offBase = 1080u;
        offSpan = 240u;
        evening = 16u;
        night = 1u;
        early = 0u;
    } else if (profile == 2u) {
        onBase = 420u;
        onSpan = 120u;
        offBase = 1260u;
        offSpan = 120u;
        evening = 4u;
        night = 1u;
        early = 1u;
    } else if (profile == 3u) {
        onBase = 420u;
        onSpan = 120u;
        offBase = 1140u;
        offSpan = 120u;
        evening = 4u;
        night = 0u;
        early = 0u;
    }
    uint r = fmix32(seed + 0x7F4A7C15u);
    uint role = r & 15u;
    uint a = (r >> 8) & 255u;
    uint b = (r >> 16) & 255u;
    uint m = ((uint)minute) % 1440u;
    uint on = onBase + (onSpan * a) / 256u;
    uint off = offBase + (offSpan * b) / 256u;
    if (role < night) {
        return m >= on || m < 300u;
    }
    if (role < night + early && m >= 300u + (120u * a) / 256u && m < 480u) {
        return true;
    }
    if (role >= evening) {
        return false;
    }
    return (m >= on && m < off) || (off > 1440u && m < off - 1440u);
}

float4 fetchFacadeTexel(int2 coord, float2 texSize)
{
    return facadeData.SampleLevel(facadeDataSmp, (float2(coord) + 0.5) / texSize, 0.0);
}

float window_mask(float3 worldPos, float2 p, float2 uvFootprint, int facadeId, out float3 outColor)
{
    outColor = float3(0.0, 0.0, 0.0);
    float2 footprint = max(uvFootprint, float2(1e-4, 1e-4));
    if (windowDark_mask.w < 0.5 || facadeId <= 0
        || distance(worldPos.xz, windowAnchor_range_localCnt.xy) < windowAnchor_range_localCnt.z) {
        return 0.0;
    }
    uint fw, fh;
    facadeData.GetDimensions(fw, fh);
    float2 texSize = float2((float)fw, (float)fh);
    int id = facadeId - 1;
    int2 at = int2(3 * (id % 256), id / 256);
    float4 seedBays = fetchFacadeTexel(at, texSize);
    float4 grid = fetchFacadeTexel(at + int2(1, 0), texSize);
    float4 sizes = fetchFacadeTexel(at + int2(2, 0), texSize);
    uint packedFloors = (uint)seedBays.w;
    uint profile = packedFloors >> 16u;
    float floors = (float)(packedFloors & 65535u);
    if (p.x < grid.x || p.y < grid.z || p.x >= grid.x + seedBays.z * grid.y
        || p.y >= grid.z + floors * grid.w) {
        return 0.0;
    }
    float bay = floor((p.x - grid.x) / grid.y);
    float level = floor((p.y - grid.z) / grid.w);
    float2 size = level < 0.5 ? sizes.xy : sizes.zw;
    float2 pitch = grid.yw;
    float2 localPos = p - grid.xz - float2(bay, level) * pitch;
    float2 lo = max(localPos - footprint * 0.5, float2(0.0, 0.0));
    float2 hi = min(localPos + footprint * 0.5, size);
    float2 inside = clamp((hi - lo) / footprint, 0.0, 1.0);
    float mean = (size.x * size.y) / (pitch.x * pitch.y);
    float settle = smoothstep(0.4, 1.0, max(footprint.x / pitch.x, footprint.y / pitch.y));
    float cover = lerp(inside.x * inside.y, mean, settle);
    uint seed = fmix32(((uint)seedBays.x | ((uint)seedBays.y << 16u))
        + (uint)bay * 0x9E3779B1u + (uint)level * 0x85EBCA77u);
    uint kind = seed % 7u;
    float3 glass = kind < 3u ? float3(138.0, 185.0, 204.0) / 255.0
        : (kind == 3u ? float3(181.0, 211.0, 221.0) / 255.0 : float3(66.0, 100.0, 120.0) / 255.0);
    float3 palette = (3.0 * float3(138.0, 185.0, 204.0) + float3(181.0, 211.0, 221.0)
        + 3.0 * float3(66.0, 100.0, 120.0)) / (7.0 * 255.0);
    int windowMinute = (int)round(windowLit_minute.w);
    float lit = window_lit(profile, seed, windowMinute) ? 1.0 : 0.0;
    float meanLit = (profile == 0u) ? windowMean.x
        : ((profile == 1u) ? windowMean.y : ((profile == 2u) ? windowMean.z : windowMean.w));
    glass = lerp(glass, palette, settle);
    lit = lerp(lit, meanLit, settle);

    float sill = 1.0 - step(size.y * 0.08, localPos.y);
    float lintel = step(size.y * (1.0 - 0.14), localPos.y);
    float jamb = step(localPos.x, size.x * 0.08);
    float3 band = glass;
    float share = lit;
    if (sill > 0.0) {
        band = (glass + float3(232.0, 228.0, 218.0) / 255.0) * 0.5;
        share = 0.0;
    } else if (lintel > 0.0) {
        band = glass * 0.4;
        share = lit * (77.0 / 255.0);
    } else if (jamb > 0.0) {
        band = glass * 0.7;
        share = lit * (153.0 / 255.0);
    }
    band = lerp(band, glass * 0.88, settle);
    share = lerp(share, lit * 0.85, settle);
    outColor = band;
    float windowLight = fog_emissive_ghost_winLight.w;
    if (windowLight > 0.0) {
        outColor = lerp(band, lerp(band * windowDark_mask.xyz, windowLit_minute.xyz, share), windowLight);
    }
    return cover;
}

float3 apply_atmosphere(float3 color, float3 worldPos)
{
    if (farShadow_atmo_refl.z < 0.5) {
        return color;
    }
    float dist = length(worldPos - cameraPosition_fogStart.xyz);
    float fog = smoothstep(cameraPosition_fogStart.w, fogColor_fogEnd.w, dist)
        * fog_emissive_ghost_winLight.x;
    return lerp(color, fogColor_fogEnd.xyz, fog);
}

// Dual orthographic shadow maps in SDL_GPU [0, 1] depth with top-down UV (v = 0.5 - ndc.y * 0.5).
float shadow_visibility(float3 worldPos, float bias, float3 farOffset)
{
    float4 nearLight = mul(lightViewProjection, float4(worldPos, 1.0));
    float3 nearNdc = nearLight.xyz / nearLight.w;
    float2 nearUv = float2(nearNdc.x * 0.5 + 0.5, 0.5 - nearNdc.y * 0.5);
    float nearZ = nearNdc.z;
    float edge = max(abs(nearNdc.x), abs(nearNdc.y));
    float nearVisibility = 1.0;
    if (nearUv.x > 0.0 && nearUv.x < 1.0 && nearUv.y > 0.0 && nearUv.y < 1.0
        && nearZ > 0.0 && nearZ < 1.0) {
        float stored = shadowMap.SampleLevel(shadowSmp, nearUv, 0.0);
        nearVisibility = (nearZ - bias > stored) ? 0.0 : 1.0;
    }
    if (farShadow_atmo_refl.x < 0.5) {
        return nearVisibility;
    }
    float nearWeight = 1.0 - smoothstep(0.70, 0.95, edge);
    if (nearWeight >= 1.0) {
        return nearVisibility;
    }

    float4 farLight = mul(farLightViewProjection, float4(worldPos + farOffset, 1.0));
    float3 farNdc = farLight.xyz / farLight.w;
    float2 farUv = float2(farNdc.x * 0.5 + 0.5, 0.5 - farNdc.y * 0.5);
    float farZ = farNdc.z;
    float farVisibility = 1.0;
    if (farUv.x > 0.0 && farUv.x < 1.0 && farUv.y > 0.0 && farUv.y < 1.0
        && farZ > 0.0 && farZ < 1.0) {
        float farStored = farShadowMap.SampleLevel(farShadowSmp, farUv, 0.0);
        farVisibility = (farZ - bias * (1400.0 / 2200.0) > farStored) ? 0.0 : 1.0;
        float farEdge = max(abs(farNdc.x), abs(farNdc.y));
        farVisibility = lerp(farVisibility, 1.0, smoothstep(0.80, 0.98, farEdge));
    }
    return lerp(farVisibility, nearVisibility, nearWeight);
}

float directional_shadow(float3 worldPos, float3 normal)
{
    if (directionalDirection_shadows.w < 0.5) {
        return 1.0;
    }
    float incidence = max(0.0, dot(normal, normalize(directionalDirection_shadows.xyz)));
    float bias = max(0.0012 * (1.0 - incidence), 0.00018);
    float3 farOffset = normal * (farShadow_atmo_refl.y * sqrt(max(1.0 - incidence * incidence, 0.0)));
    return shadow_visibility(worldPos, bias, farOffset);
}

float3 localLight(float3 worldPos, float4 positionRadius, float4 colorIntensity,
    float4 direction, float4 cone, float3 normal)
{
    float3 delta = positionRadius.xyz - worldPos;
    float radius = positionRadius.w;
    float dist = length(delta);
    if (dist >= radius) {
        return float3(0.0, 0.0, 0.0);
    }
    float3 towardLight = delta / max(dist, 0.001);
    float incidence = max(0.0, dot(normal, towardLight));
    float attenuation = 1.0 - dist / radius;
    float spot = 1.0;
    if (cone.y >= 0.0) {
        spot = smoothstep(cone.y, cone.x, dot(normalize(direction.xyz), -towardLight));
    }
    return colorIntensity.rgb * (colorIntensity.a * incidence * attenuation * attenuation * spot);
}

float4 lightTexel(int index, float2 texSize)
{
    int2 coord = int2(index % 256, index / 256);
    return lightClusters.SampleLevel(lightClustersSmp, (float2(coord) + 0.5) / texSize, 0.0);
}

float3 clusterLight(float3 worldPos, int lightIdx, float3 normal, float2 texSize)
{
    int base = lightIdx * 4;
    return localLight(worldPos,
        lightTexel(base, texSize),
        lightTexel(base + 1, texSize),
        lightTexel(base + 2, texSize),
        lightTexel(base + 3, texSize),
        normal);
}

void addLocalLights(float3 worldPos, inout float3 illumination, float3 normal)
{
    int mode = lightClusterParams.x;
    if (mode == 0) {
        int count = (int)round(windowAnchor_range_localCnt.w);
        for (int index = 0; index < count && index < 32; ++index) {
            illumination += localLight(worldPos,
                localLightPositionRadius[index],
                localLightColorIntensity[index],
                localLightDirection[index],
                localLightCone[index],
                normal);
        }
        return;
    }

    uint lw, lh;
    lightClusters.GetDimensions(lw, lh);
    float2 texSize = float2((float)lw, (float)lh);
    if (mode == 2) {
        int total = lightClusterParams.y;
        for (int lightIdx = 0; lightIdx < total; ++lightIdx) {
            illumination += clusterLight(worldPos, lightIdx, normal, texSize);
        }
        return;
    }

    float2 cell = gl_mod2(floor(worldPos.xz / lightClusterLayout.x),
        float2(lightClusterLayout.y, lightClusterLayout.y));
    int slot = (int)cell.y * (int)lightClusterLayout.y + (int)cell.x;
    float4 header = lightTexel((int)lightClusterLayout.z + slot, texSize);
    int offset = (int)header.x;
    int count = (int)header.y;
    for (int k = 0; k < count && k < 16; ++k) {
        int at = offset + k;
        float4 slots = lightTexel((int)lightClusterLayout.w + at / 4, texSize);
        int comp = at % 4;
        float rawIdx = (comp == 0) ? slots.x : ((comp == 1) ? slots.y : ((comp == 2) ? slots.z : slots.w));
        illumination += clusterLight(worldPos, (int)rawIdx, normal, texSize);
    }
}

float4 main(FsIn input) : SV_Target0
{
    // Compute derivatives up front before any pixel-divergent branches/discards.
    float2 groundFootprint = max(abs(ddx(input.world_position.xz)), abs(ddy(input.world_position.xz)));
    float2 uvFootprint = max(abs(ddx(input.uv)), abs(ddy(input.uv)));
    // The mean of the two pixel axes: a slope seen edge on stretches only one of them.
    float terrainFootprint = sqrt(length(ddx(input.world_position)) * length(ddy(input.world_position)));

    if (ghostOpacity > 0.0) {
        static const int bayer[16] = {
            0, 8, 2, 10,
            12, 4, 14, 6,
            3, 11, 1, 9,
            15, 7, 13, 5
        };
        float pixelScale = max(fog_emissive_ghost_winLight.z, 1e-4);
        int2 cell = int2(floor(input.position.xy / pixelScale)) & 3;
        if (((float)bayer[cell.y * 4 + cell.x] + 0.5) / 16.0 >= ghostOpacity) {
            discard;
        }
        return float4(90.0 / 255.0, 240.0 / 255.0, 1.0, 1.0);
    }

    bool isReflection = farShadow_atmo_refl.w > 0.5;
    float emissiveGain = fog_emissive_ghost_winLight.y;

    float4 albedo = albedoTex.Sample(albedoSmp, input.uv) * input.object_color * input.vertex_color;
    float3 normal = normalize(input.world_normal);
    if (groundPass == 2) {
        float2 flat = input.uv;
        float3 smoothed = float3(flat.x, sqrt(max(1.0 - dot(flat, flat), 0.0)), flat.y);
        float shade;
        float3 land = terrain_albedo(
            input.world_position, smoothed, input.vertex_color.a,
            normalize(directionalDirection_shadows.xyz), terrainFootprint, shade);
        albedo = float4(land * shade, 1.0) * input.object_color;
        // Keep some of the facets: the chunky planes are part of the look.
        normal = normalize(lerp(normal, smoothed, 0.65));
    } else if (groundPass != 0) {
        albedo = float4(ground_albedo(input.world_position, input.uv, input.vertex_color, groundFootprint),
            input.vertex_color.a) * input.object_color;
    }
    if (facadePass != 0) {
        albedo = float4(facade_albedo(input.uv, input.vertex_color, uvFootprint), 1.0) * input.object_color;
    }

    if (input.emissive != 0) {
        if (isReflection && input.world_position.y < 0.0) {
            discard;
        }
        if (windowPass != 0) {
            int packed = (int)(input.vertex_color.a * 255.0 + 0.5);
            float share = (float)(packed >> 2) / 63.0;
            float windowLight = fog_emissive_ghost_winLight.w;
            if (share > 0.0 && windowLight > 0.0) {
                uint seed = (uint)(input.uv.x + 0.5) | ((uint)(input.uv.y + 0.5) << 16u);
                int windowMinute = (int)round(windowLit_minute.w);
                if (!window_lit((uint)(packed & 3), seed, windowMinute)) {
                    share = 0.0;
                }
            }
            if (windowLight > 0.0) {
                albedo.rgb = lerp(albedo.rgb,
                    lerp(albedo.rgb * windowDark_mask.xyz, windowLit_minute.xyz, share), windowLight);
            }
            albedo.a = 1.0;
        }
        float gain = isReflection ? 1.0 : emissiveGain;
        return float4(apply_atmosphere(albedo.rgb * gain, input.world_position), albedo.a);
    }

    float directional = max(0.0, dot(normal, normalize(directionalDirection_shadows.xyz)));
    float occlusion = input.occlusion;
    if (facadePass != 0) {
        occlusion *= 1.0 - smoothstep(0.0, 4.0, input.uv.y);
    }
    float3 illumination = ambientColor_occ.xyz * (1.0 - ambientColor_occ.w * occlusion)
        + directionalColor_intensity.xyz * directionalColor_intensity.w * directional
            * directional_shadow(input.world_position, normal);
    addLocalLights(input.world_position, illumination, normal);

    float3 lit = clamp(illumination, 0.0, 1.25);
    float3 wall = apply_atmosphere(min(albedo.rgb * lit, float3(1.0, 1.0, 1.0)), input.world_position);
    if (facadePass != 0) {
        float3 glass;
        float cover = window_mask(input.world_position, input.uv, uvFootprint, input.facade_id, glass);
        if (cover > 0.0) {
            float gain = isReflection ? 1.0 : emissiveGain;
            wall = lerp(wall, apply_atmosphere(glass * gain, input.world_position), cover);
        }
    }
    if (isReflection && input.world_position.y < 0.0) {
        discard;
    }
    return float4(wall, albedo.a);
}
