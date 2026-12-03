#version 330

in vec2 fragTexCoord;
// Static repeating world-plane field: R/G footprint, B three tonal terraces.
uniform sampler2D skyMask;
uniform vec2 cloudOffset;
uniform vec3 skyForward;
uniform vec3 skyRight;
uniform vec3 skyUp;
uniform vec2 skyScale;
uniform vec3 skyEye;
// The same recipe as waterfront_sky_image (src/waterfront_scene.c), in 0..255 channel values.
uniform vec3 skyHorizon;
uniform vec3 skyZenith;
uniform float skyGradient;
uniform vec3 sunDirection;
uniform vec3 sunHalo;
uniform vec3 sunDisc;
uniform vec3 horizonGlow;
uniform float haloStrength;
uniform float haloRadius;
uniform float discStrength;
uniform float glowStrength;
uniform vec3 cloudUnderside;
uniform vec3 cloudRim;
uniform vec3 moonDirection;
uniform vec3 moonHalo;
uniform vec3 moonDisc;
uniform float moonHaloStrength;
uniform float moonHaloRadius;
uniform float moonDiscStrength;
// A3.5 weather patch: centre X/Z, radius and grown fraction; base and top heights. Keep in
// step with waterfront_squall_sky (src/waterfront_scene.c).
uniform vec4 squallArea;
uniform vec2 squallHeight;
out vec4 finalColor;

const float SKY_PI = 3.14159265358979323846;
const float SKY_WIDTH = 1024.0;
const float SKY_HEIGHT = 512.0;

float skySmooth(float t)
{
    t = clamp(t, 0.0, 1.0);
    return t * t * (3.0 - 2.0 * t);
}

vec3 skyMix(vec3 a, vec3 b, float t)
{
    return mix(a, b, skySmooth(t));
}

float moonSpot(float u, float v, float cx, float cy, float outer, float inner)
{
    float d = length(vec2(u - cx, v - cy));
    return skySmooth((outer - d) / (outer - inner));
}

// C's remainderf: the quotient is rounded to the nearest integer, not floored.
float skyRemainder(float x, float y)
{
    return x - y * round(x / y);
}

vec3 squallSky(vec3 sky, vec3 ray)
{
    float grown = squallArea.w, radius = squallArea.z;
    if (grown <= 0.0 || radius <= 0.0) return sky;
    float horizontal = max(length(ray.xz), 1e-4);
    vec2 direction = ray.xz / horizontal;
    float slope = ray.y / horizontal;
    vec2 to = squallArea.xy - skyEye.xz;
    float along = dot(to, direction);
    float miss = dot(to, to) - along * along;
    if (miss >= radius * radius) return sky;
    float chord = sqrt(radius * radius - miss);
    float near = max(along - chord, 0.0), far = along + chord;
    if (far <= 0.0) return sky;
    float rain = 0.0;
    float base = slope > 0.0 ? (squallHeight.x - skyEye.y) / slope : 1e30;
    float inner = radius * radius * 0.85 * 0.85;
    if (miss < inner) {
        float innerChord = sqrt(inner - miss);
        float from = max(along - innerChord, 0.0), to = min(along + innerChord, base);
        if (to > from) {
            vec2 p = skyEye.xz + direction * ((from + to) * 0.5) - squallArea.xy;
            float shafts = 0.5 + 0.5 * sin(5.0 * atan(p.y, p.x) + 4.0 * length(p) / radius);
            float showers = clamp((grown - 0.3) / 0.4, 0.0, 1.0);
            rain = 1.6 * (to - from) / radius * showers * (0.35 + 0.65 * shafts);
        }
    }
    float ceiling = squallHeight.x + (squallHeight.y - squallHeight.x) * grown;
    float from = max(near, base > 1e29 ? far : base);
    float stride = (far - from) / 16.0;
    for (int i = 0; i < 16 && stride > 0.0; ++i) {
        float t = from + stride * (float(i) + 0.5);
        vec2 p = skyEye.xz + direction * t - squallArea.xy;
        float h = (skyEye.y + slope * t - squallHeight.x) / max(ceiling - squallHeight.x, 1.0);
        if (h > 1.0) break;
        float reach = length(p) / radius;
        float angle = atan(p.y, p.x);
        float edge = 1.0 - 0.5 * h * h + 0.07 * sin(5.0 * angle + 7.0 * h)
            + 0.05 * sin(13.0 * angle + 3.0);
        if (reach > edge) continue;
        float lit = clamp(h, 0.0, 1.0);
        float cover = clamp((edge - reach) * 8.0, 0.0, 1.0) * clamp(grown * 3.0, 0.0, 1.0);
        vec3 cloud = (vec3(64.0, 72.0, 84.0) + lit * vec3(92.0, 90.0, 86.0)) / 255.0;
        sky = mix(sky, cloud, cover);
        break;
    }
    return mix(sky, vec3(98.0, 108.0, 120.0) / 255.0, min(rain, 0.85));
}

void main()
{
    vec2 plane = (fragTexCoord * 2.0 - 1.0) * skyScale;
    vec3 ray = normalize(skyForward + plane.x * skyRight - plane.y * skyUp);
    // Sample the original panorama texel exactly as the CPU walk does.
    float u = atan(ray.x, ray.z) / 6.28318530718 + 0.5;
    int sx = int(floor(u * SKY_WIDTH)) % int(SKY_WIDTH);
    int sy = int(clamp((1.0 - ray.y) * 0.5 * SKY_HEIGHT, 0.0, SKY_HEIGHT - 1.0));
    float elevation = 1.0 - 2.0 * ((float(sy) + 0.5) / SKY_HEIGHT);
    float azimuth = ((float(sx) + 0.5) / SKY_WIDTH - 0.5) * 2.0 * SKY_PI;

    vec3 color = skyMix(skyHorizon, skyZenith, elevation / skyGradient);
    float bearing = skyRemainder(azimuth - atan(sunDirection.x, sunDirection.z), 2.0 * SKY_PI);
    if (glowStrength > 0.0) {
        // Low sunlight along the horizon, strongest under the sun and fading to the opposite sky.
        float along = clamp(1.0 - abs(bearing) / 1.7, 0.0, 1.0);
        float low = clamp(1.0 - abs(elevation - max(sunDirection.y, 0.0)) / 0.28, 0.0, 1.0);
        color = skyMix(color, horizonGlow, glowStrength * along * along * low * low);
    }
    float sunWidth = sqrt(1.0 - sunDirection.y * sunDirection.y);
    float sunX = bearing * sunWidth;
    float sunY = (elevation - sunDirection.y) / sunWidth;
    float sunDistance = sqrt(sunX * sunX + sunY * sunY);
    // A warm, crisp disc with a quiet halo, anchored to the lighting direction. The 3D sea and
    // terrain occlude the sinking disc directly so no floating horizon gap opens near world edges.
    color = skyMix(color, sunHalo, haloStrength * (1.0 - clamp(sunDistance / haloRadius, 0.0, 1.0)));
    color = skyMix(color, sunDisc,
        discStrength * clamp((0.047 - sunDistance) / 0.004, 0.0, 1.0));
    if (moonHaloStrength > 0.0 || moonDiscStrength > 0.0) {
        float moonAzimuth = atan(moonDirection.x, moonDirection.z);
        float moonBearing = skyRemainder(azimuth - moonAzimuth, 2.0 * SKY_PI);
        float moonWidth = sqrt(max(1.0 - moonDirection.y * moonDirection.y, 1e-6));
        float moonX = moonBearing * moonWidth;
        float moonY = (elevation - moonDirection.y) / moonWidth;
        float moonDistance = sqrt(moonX * moonX + moonY * moonY);
        if (moonHaloStrength > 0.0 && moonHaloRadius > 0.0) {
            float h = 1.0 - clamp(moonDistance / moonHaloRadius, 0.0, 1.0);
            color = skyMix(color, moonHalo, moonHaloStrength * h * h);
        }
        if (moonDiscStrength > 0.0) {
            float disc = clamp((0.042 - moonDistance) / 0.0035, 0.0, 1.0);
            if (disc > 0.0) {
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
                vec3 mareColor = moonDisc * vec3(0.77, 0.80, 0.87);
                vec3 face = mix(moonDisc, mareColor, mare);
                face *= shade * (1.0 - 0.09 * craterPit);
                face = mix(face, vec3(255.0), 0.22 * craterRim);
                color = skyMix(color, face, moonDiscStrength * disc);
            }
        }
    }
    if (elevation > 0.075) {
        float horizontal = sqrt(1.0 - elevation * elevation) / elevation;
        vec2 plane = vec2(sin(azimuth), cos(azimuth)) * horizontal;
        ivec2 fieldSize = textureSize(skyMask, 0);
        ivec2 base = ivec2(floor(fract((plane - cloudOffset + 16.0) / 32.0) * vec2(fieldSize)));
        ivec2 rimSample = ivec2(floor(fract((plane * 1.035 - cloudOffset + 16.0) / 32.0) * vec2(fieldSize)));
        vec4 flags = texelFetch(skyMask, base, 0);
        flags.g = texelFetch(skyMask, rimSample, 0).r;
        bool underside = flags.r > 0.5, rim = flags.g > 0.5;
        if (underside || rim) {
            vec3 cloud = cloudRim * 0.92;
            if (flags.b > 0.5) cloud = mix(cloudRim, cloudUnderside, 0.45);
            if (!underside || flags.b > 0.8) cloud = cloudUnderside * 1.035;
            color = skyMix(color, cloud, (elevation - 0.075) / 0.10);
        }
    }
    // Subtle ordered grain at panorama resolution, fixed to the sky itself.
    float grain = ((sx & 1) == (sy & 1)) ? 0.6 : -0.6;
    vec3 sky = floor(clamp(color + grain, 0.0, 255.0) + 0.5) / 255.0;
    finalColor = vec4(squallSky(sky, ray), 1.0);
}
