// Ray-cast sky backdrop fragment shader (SDL_GPU), matching assets/shaders/waterfront_sky.fs.
// Evaluates panorama-quantized sky gradient, horizon glow, sun/moon discs & halos,
// repeating RGBA8 cloud mask, ordered panorama grain, and volumetric squall clouds/rain.

Texture2D<float4> skyMask : register(t0, space2);
SamplerState skySmp : register(s0, space2);

cbuffer SkyFsUniforms : register(b0, space3)
{
    float4 skyForward_grad;          // xyz: camera forward, w: skyGradient
    float4 skyRight_scaleX;          // xyz: camera right, w: tan(fovy/2) * aspect
    float4 skyUp_scaleY;             // xyz: camera up, w: tan(fovy/2)
    float4 skyEye_cloudOffX;         // xyz: camera eye, w: cloudOffset.x
    float4 skyHorizon_cloudOffY;     // xyz: skyHorizon (0..255), w: cloudOffset.y
    float4 skyZenith_haloStrength;   // xyz: skyZenith (0..255), w: haloStrength
    float4 sunDirection_haloRadius;  // xyz: sunDirection, w: haloRadius
    float4 sunHalo_discStrength;     // xyz: sunHalo (0..255), w: discStrength
    float4 sunDisc_glowStrength;     // xyz: sunDisc (0..255), w: glowStrength
    float4 horizonGlow_moonHaloStr;  // xyz: horizonGlow (0..255), w: moonHaloStrength
    float4 cloudUnderside_moonRad;   // xyz: cloudUnderside (0..255), w: moonHaloRadius
    float4 cloudRim_moonDiscStr;     // xyz: cloudRim (0..255), w: moonDiscStrength
    float4 moonDirection_pad;        // xyz: moonDirection
    float4 moonHalo_pad;             // xyz: moonHalo (0..255)
    float4 moonDisc_pad;             // xyz: moonDisc (0..255)
    float4 squallArea;               // xy: centre XZ, z: radius, w: grown fraction
    float4 squallHeight_pad;         // x: base height, y: top height
};

struct FsIn
{
    float4 position : SV_Position;
    float2 uv : TEXCOORD0;
};

static const float SKY_PI = 3.14159265358979323846;
static const float SKY_WIDTH = 1024.0;
static const float SKY_HEIGHT = 512.0;

float skySmooth(float t)
{
    t = clamp(t, 0.0, 1.0);
    return t * t * (3.0 - 2.0 * t);
}

float3 skyMix(float3 a, float3 b, float t)
{
    return lerp(a, b, skySmooth(t));
}

float moonSpot(float u, float v, float cx, float cy, float outerR, float innerR)
{
    float d = length(float2(u - cx, v - cy));
    return skySmooth((outerR - d) / (outerR - innerR));
}

// Matches C remainderf / GLSL round(): quotient rounded to nearest integer.
float skyRemainder(float x, float y)
{
    return x - y * round(x / y);
}

float3 squallSky(float3 sky, float3 ray)
{
    float grown = squallArea.w;
    float radius = squallArea.z;
    if (grown <= 0.0 || radius <= 0.0) {
        return sky;
    }
    float3 skyEye = skyEye_cloudOffX.xyz;
    float horizontal = max(length(ray.xz), 1e-4);
    float2 direction = ray.xz / horizontal;
    float slope = ray.y / horizontal;
    float2 toCentre = squallArea.xy - skyEye.xz;
    float along = dot(toCentre, direction);
    float miss = dot(toCentre, toCentre) - along * along;
    if (miss >= radius * radius) {
        return sky;
    }
    float chord = sqrt(radius * radius - miss);
    float nearDist = max(along - chord, 0.0);
    float farDist = along + chord;
    if (farDist <= 0.0) {
        return sky;
    }

    float rain = 0.0;
    float baseDist = slope > 0.0 ? (squallHeight_pad.x - skyEye.y) / slope : 1e30;
    float inner = radius * radius * 0.85 * 0.85;
    if (miss < inner) {
        float innerChord = sqrt(inner - miss);
        float segStart = max(along - innerChord, 0.0);
        float segEnd = min(along + innerChord, baseDist);
        if (segEnd > segStart) {
            float2 p = skyEye.xz + direction * ((segStart + segEnd) * 0.5) - squallArea.xy;
            float shafts = 0.5 + 0.5 * sin(5.0 * atan2(p.y, p.x) + 4.0 * length(p) / radius);
            float showers = clamp((grown - 0.3) / 0.4, 0.0, 1.0);
            rain = 1.6 * (segEnd - segStart) / radius * showers * (0.35 + 0.65 * shafts);
        }
    }

    float ceiling = squallHeight_pad.x + (squallHeight_pad.y - squallHeight_pad.x) * grown;
    float marchStart = max(nearDist, baseDist > 1e29 ? farDist : baseDist);
    float stride = (farDist - marchStart) / 16.0;
    if (stride > 0.0) {
        for (int i = 0; i < 16; ++i) {
            float t = marchStart + stride * ((float)i + 0.5);
            float2 p = skyEye.xz + direction * t - squallArea.xy;
            float h = (skyEye.y + slope * t - squallHeight_pad.x)
                / max(ceiling - squallHeight_pad.x, 1.0);
            if (h > 1.0) {
                break;
            }
            float reach = length(p) / radius;
            float angle = atan2(p.y, p.x);
            float edge = 1.0 - 0.5 * h * h + 0.07 * sin(5.0 * angle + 7.0 * h)
                + 0.05 * sin(13.0 * angle + 3.0);
            if (reach > edge) {
                continue;
            }
            float lit = clamp(h, 0.0, 1.0);
            float cover = clamp((edge - reach) * 8.0, 0.0, 1.0) * clamp(grown * 3.0, 0.0, 1.0);
            float3 cloud = (float3(64.0, 72.0, 84.0) + lit * float3(92.0, 90.0, 86.0)) / 255.0;
            sky = lerp(sky, cloud, cover);
            break;
        }
    }
    return lerp(sky, float3(98.0, 108.0, 120.0) / 255.0, min(rain, 0.85));
}

float4 main(FsIn input) : SV_Target0
{
    float2 skyScale = float2(skyRight_scaleX.w, skyUp_scaleY.w);
    float2 screenPlane = (input.uv * 2.0 - 1.0) * skyScale;
    float3 ray = normalize(
        skyForward_grad.xyz + screenPlane.x * skyRight_scaleX.xyz - screenPlane.y * skyUp_scaleY.xyz);

    // Sample the panorama texel grid identically to waterfront_sky.fs and CPU waterfront_sky_image.
    float u = atan2(ray.x, ray.z) / 6.28318530718 + 0.5;
    int rawSx = (int)floor(u * SKY_WIDTH);
    int sx = ((rawSx % 1024) + 1024) % 1024;
    int sy = (int)clamp((1.0 - ray.y) * 0.5 * SKY_HEIGHT, 0.0, SKY_HEIGHT - 1.0);
    float elevation = 1.0 - 2.0 * (((float)sy + 0.5) / SKY_HEIGHT);
    float azimuth = (((float)sx + 0.5) / SKY_WIDTH - 0.5) * 2.0 * SKY_PI;

    float skyGradient = max(skyForward_grad.w, 1e-4);
    float3 skyHorizon = skyHorizon_cloudOffY.xyz;
    float3 skyZenith = skyZenith_haloStrength.xyz;
    float3 sunDirection = sunDirection_haloRadius.xyz;
    float haloStrength = skyZenith_haloStrength.w;
    float haloRadius = sunDirection_haloRadius.w;
    float3 sunHalo = sunHalo_discStrength.xyz;
    float discStrength = sunHalo_discStrength.w;
    float3 sunDisc = sunDisc_glowStrength.xyz;
    float glowStrength = sunDisc_glowStrength.w;
    float3 horizonGlow = horizonGlow_moonHaloStr.xyz;
    float moonHaloStrength = horizonGlow_moonHaloStr.w;
    float3 cloudUnderside = cloudUnderside_moonRad.xyz;
    float moonHaloRadius = cloudUnderside_moonRad.w;
    float3 cloudRim = cloudRim_moonDiscStr.xyz;
    float moonDiscStrength = cloudRim_moonDiscStr.w;

    float3 color = skyMix(skyHorizon, skyZenith, elevation / skyGradient);
    float bearing = skyRemainder(azimuth - atan2(sunDirection.x, sunDirection.z), 2.0 * SKY_PI);
    if (glowStrength > 0.0) {
        float along = clamp(1.0 - abs(bearing) / 1.7, 0.0, 1.0);
        float low = clamp(1.0 - abs(elevation - max(sunDirection.y, 0.0)) / 0.28, 0.0, 1.0);
        color = skyMix(color, horizonGlow, glowStrength * along * along * low * low);
    }

    float sunWidth = sqrt(max(1.0 - sunDirection.y * sunDirection.y, 1e-6));
    float sunX = bearing * sunWidth;
    float sunY = (elevation - sunDirection.y) / sunWidth;
    float sunDistance = sqrt(sunX * sunX + sunY * sunY);
    if (haloStrength > 0.0 && haloRadius > 0.0) {
        color = skyMix(color, sunHalo, haloStrength * (1.0 - clamp(sunDistance / haloRadius, 0.0, 1.0)));
    }
    if (discStrength > 0.0) {
        color = skyMix(color, sunDisc, discStrength * clamp((0.047 - sunDistance) / 0.004, 0.0, 1.0));
    }

    if (moonHaloStrength > 0.0 || moonDiscStrength > 0.0) {
        float3 moonDirection = moonDirection_pad.xyz;
        float moonAzimuth = atan2(moonDirection.x, moonDirection.z);
        float moonBearing = skyRemainder(azimuth - moonAzimuth, 2.0 * SKY_PI);
        float moonWidth = sqrt(max(1.0 - moonDirection.y * moonDirection.y, 1e-6));
        float moonX = moonBearing * moonWidth;
        float moonY = (elevation - moonDirection.y) / moonWidth;
        float moonDistance = sqrt(moonX * moonX + moonY * moonY);
        if (moonHaloStrength > 0.0 && moonHaloRadius > 0.0) {
            float h = 1.0 - clamp(moonDistance / moonHaloRadius, 0.0, 1.0);
            color = skyMix(color, moonHalo_pad.xyz, moonHaloStrength * h * h);
        }
        if (moonDiscStrength > 0.0) {
            float disc = clamp((0.042 - moonDistance) / 0.0035, 0.0, 1.0);
            if (disc > 0.0) {
                float3 moonDisc = moonDisc_pad.xyz;
                float mu = moonX / 0.042;
                float mv = moonY / 0.042;
                float r2 = min(mu * mu + mv * mv, 1.0);
                float mz = sqrt(max(1.0 - r2, 0.0));
                float relief = clamp(mu * 0.38 + mv * 0.32 + mz * 0.87, 0.0, 1.0);
                float shade = 0.84 + 0.16 * relief;
                float mare = moonSpot(mu, mv, -0.32, 0.24, 0.44, 0.18);
                mare = max(mare, moonSpot(mu, mv, -0.50, -0.04, 0.36, 0.14) * 0.88);
                mare = max(mare, moonSpot(mu, mv, 0.14, 0.30, 0.30, 0.12) * 0.78);
                mare = max(mare, moonSpot(mu, mv, 0.38, 0.06, 0.34, 0.14) * 0.85);
                mare = max(mare, moonSpot(mu, mv, 0.48, -0.22, 0.24, 0.10) * 0.72);
                float craterPit = moonSpot(mu, mv, -0.06, -0.44, 0.18, 0.06);
                float craterRim = moonSpot(mu, mv, 0.02, -0.38, 0.17, 0.05) * (1.0 - craterPit);
                float ridge = moonSpot(mu, mv, -0.04, 0.04, 0.24, 0.08);
                mare = clamp(mare - ridge * 0.30, 0.0, 1.0);
                float3 mareColor = moonDisc * float3(0.77, 0.80, 0.87);
                float3 face = lerp(moonDisc, mareColor, mare);
                face *= shade * (1.0 - 0.09 * craterPit);
                face = lerp(face, float3(255.0, 255.0, 255.0), 0.22 * craterRim);
                color = skyMix(color, face, moonDiscStrength * disc);
            }
        }
    }

    if (elevation > 0.075) {
        float horizontal = sqrt(max(1.0 - elevation * elevation, 0.0)) / elevation;
        float2 cplane = float2(sin(azimuth), cos(azimuth)) * horizontal;
        float2 cloudOffset = float2(skyEye_cloudOffX.w, skyHorizon_cloudOffY.w);
        uint fw, fh;
        skyMask.GetDimensions(fw, fh);
        float2 fieldSize = float2((float)fw, (float)fh);
        float2 baseCoord = floor(frac((cplane - cloudOffset + 16.0) / 32.0) * fieldSize);
        float2 rimCoord = floor(frac((cplane * 1.035 - cloudOffset + 16.0) / 32.0) * fieldSize);
        float4 flags = skyMask.SampleLevel(skySmp, (baseCoord + 0.5) / fieldSize, 0.0);
        flags.g = skyMask.SampleLevel(skySmp, (rimCoord + 0.5) / fieldSize, 0.0).r;
        bool underside = flags.r > 0.5;
        bool rim = flags.g > 0.5;
        if (underside || rim) {
            float3 cloud = cloudRim * 0.92;
            if (flags.b > 0.5) {
                cloud = lerp(cloudRim, cloudUnderside, 0.45);
            }
            if (!underside || flags.b > 0.8) {
                cloud = cloudUnderside * 1.035;
            }
            color = skyMix(color, cloud, (elevation - 0.075) / 0.10);
        }
    }

    // Subtle ordered grain at panorama resolution, fixed to the sky itself.
    float grain = ((sx & 1) == (sy & 1)) ? 0.6 : -0.6;
    float3 sky = floor(clamp(color + grain, 0.0, 255.0) + 0.5) / 255.0;
    return float4(squallSky(sky, ray), 1.0);
}
