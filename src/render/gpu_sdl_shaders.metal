#include <metal_stdlib>
using namespace metal;

// ---------------------------------------------------------------------------
// 3D scene pass: static and instanced geometry, vertex/object color,
// albedo texture sampling, basic directional + ambient lighting, distance fog.
// ---------------------------------------------------------------------------

struct SceneVsUniforms {
    float4x4 view_projection;
};

struct SceneFsUniforms {
    float4 sun_direction;    // xyz: unit toward light, w: direct intensity
    float4 ambient_color;    // xyz: ambient RGB
    float4 direct_color;     // xyz: direct RGB
    float4 unlit_tint;       // xyz: emissive/unlit tint RGB
    float4 camera_position;  // xyz: camera world position, w: fog opacity
    float4 fog_color_start;  // xyz: fog RGB, w: fog start distance
    float4 fog_end_pad;      // x: fog end distance
};

struct SceneVsIn {
    float3 position [[attribute(0)]];
    float3 normal [[attribute(1)]];
    float2 texcoord [[attribute(2)]];
    float4 color [[attribute(3)]];
    float4 model_col0 [[attribute(4)]];
    float4 model_col1 [[attribute(5)]];
    float4 model_col2 [[attribute(6)]];
    float4 model_col3 [[attribute(7)]];
    float3 normal_col0 [[attribute(8)]];
    float3 normal_col1 [[attribute(9)]];
    float3 normal_col2 [[attribute(10)]];
    float4 object_color [[attribute(11)]];
    float emissive [[attribute(12)]];
};

struct SceneVsOut {
    float4 position [[position]];
    float3 world_position;
    float3 world_normal;
    float2 uv;
    float4 vertex_color;
    float4 object_color [[flat]];
    float emissive [[flat]];
};

vertex SceneVsOut scene_vs_main(
    SceneVsIn in [[stage_in]],
    constant SceneVsUniforms &u [[buffer(0)]])
{
    float4x4 model = float4x4(in.model_col0, in.model_col1, in.model_col2, in.model_col3);
    float3x3 normal_mat = float3x3(in.normal_col0, in.normal_col1, in.normal_col2);
    float4 world_pos = model * float4(in.position, 1.0);
    SceneVsOut out;
    out.position = u.view_projection * world_pos;
    out.world_position = world_pos.xyz;
    float3 wn = normal_mat * in.normal;
    float len = length(wn);
    out.world_normal = len > 1e-6 ? (wn / len) : float3(0.0, 1.0, 0.0);
    out.uv = in.texcoord;
    out.vertex_color = in.color;
    out.object_color = in.object_color;
    out.emissive = in.emissive;
    return out;
}

fragment float4 scene_fs_main(
    SceneVsOut in [[stage_in]],
    constant SceneFsUniforms &u [[buffer(0)]],
    texture2d<float> albedo_tex [[texture(0)]],
    sampler albedo_smp [[sampler(0)]])
{
    float4 tex = albedo_tex.sample(albedo_smp, in.uv);
    float3 base = in.vertex_color.rgb * in.object_color.rgb * tex.rgb;
    float alpha = in.vertex_color.a * in.object_color.a * tex.a;
    float3 color;
    if (in.emissive > 0.5) {
        color = base * u.unlit_tint.rgb;
    } else {
        float3 n = normalize(in.world_normal);
        float ndl = max(dot(n, u.sun_direction.xyz), 0.0);
        float3 light = u.ambient_color.rgb + u.direct_color.rgb * (u.sun_direction.w * ndl);
        color = base * light;
        float fog_opacity = u.camera_position.w;
        float fog_start = u.fog_color_start.w;
        float fog_end = u.fog_end_pad.x;
        if (fog_opacity > 0.0 && fog_end > fog_start) {
            float dist = length(in.world_position - u.camera_position.xyz);
            float t = clamp((dist - fog_start) / (fog_end - fog_start), 0.0, 1.0);
            color = mix(color, u.fog_color_start.xyz, t * fog_opacity);
        }
    }
    return float4(saturate(color), alpha);
}

// ---------------------------------------------------------------------------
// Sky backdrop pass: gradient, sun halo/disc, and repeating RGBA8 cloud mask.
// ---------------------------------------------------------------------------

struct QuadVsIn {
    float2 position [[attribute(0)]];
    float2 texcoord [[attribute(1)]];
};

struct QuadVsOut {
    float4 position [[position]];
    float2 uv;
};

struct SkyFsUniforms {
    float4 forward_grad;      // xyz: camera forward, w: sky_gradient
    float4 right_scale_x;     // xyz: camera right, w: tan(fovy/2) * aspect
    float4 up_scale_y;        // xyz: camera up, w: tan(fovy/2)
    float4 sky_horizon_ox;    // xyz: horizon RGB (0..1), w: cloud_offset.x
    float4 sky_zenith_oy;     // xyz: zenith RGB (0..1), w: cloud_offset.y
    float4 sun_dir_halo;      // xyz: sun direction, w: halo_strength
    float4 sun_halo_radius;   // xyz: halo RGB (0..1), w: halo_radius
    float4 sun_disc_strength; // xyz: disc RGB (0..1), w: disc_strength
    float4 cloud_underside;   // xyz: cloud underside RGB (0..1)
    float4 cloud_rim;         // xyz: cloud rim RGB (0..1)
};

static float sky_smooth(float t)
{
    t = clamp(t, 0.0, 1.0);
    return t * t * (3.0 - 2.0 * t);
}

static float3 sky_mix(float3 a, float3 b, float t)
{
    return mix(a, b, sky_smooth(t));
}

static float sky_remainder(float x, float y)
{
    return x - y * rint(x / y);
}

vertex QuadVsOut sky_vs_main(QuadVsIn in [[stage_in]])
{
    QuadVsOut out;
    out.position = float4(in.position, 0.0, 1.0);
    out.uv = in.texcoord;
    return out;
}

fragment float4 sky_fs_main(
    QuadVsOut in [[stage_in]],
    constant SkyFsUniforms &u [[buffer(0)]],
    texture2d<float> sky_mask [[texture(0)]],
    sampler sky_smp [[sampler(0)]])
{
    const float SKY_PI = 3.14159265358979323846;
    float px = (in.uv.x * 2.0 - 1.0) * u.right_scale_x.w;
    float py = (1.0 - in.uv.y * 2.0) * u.up_scale_y.w;
    float3 ray = normalize(
        u.forward_grad.xyz + px * u.right_scale_x.xyz + py * u.up_scale_y.xyz);

    float elevation = ray.y;
    float azimuth = atan2(ray.x, ray.z);
    float grad = max(u.forward_grad.w, 1e-4);
    float3 color = sky_mix(u.sky_horizon_ox.xyz, u.sky_zenith_oy.xyz, elevation / grad);

    float3 sun_dir = u.sun_dir_halo.xyz;
    float bearing = sky_remainder(azimuth - atan2(sun_dir.x, sun_dir.z), 2.0 * SKY_PI);
    float sun_width = sqrt(max(1.0 - sun_dir.y * sun_dir.y, 1e-6));
    float sun_x = bearing * sun_width;
    float sun_y = (elevation - sun_dir.y) / sun_width;
    float sun_dist = sqrt(sun_x * sun_x + sun_y * sun_y);

    if (u.sun_dir_halo.w > 0.0 && u.sun_halo_radius.w > 0.0) {
        float h = 1.0 - clamp(sun_dist / u.sun_halo_radius.w, 0.0, 1.0);
        color = sky_mix(color, u.sun_halo_radius.xyz, u.sun_dir_halo.w * h);
    }
    if (u.sun_disc_strength.w > 0.0) {
        float d = clamp((0.047 - sun_dist) / 0.004, 0.0, 1.0);
        color = sky_mix(color, u.sun_disc_strength.xyz, u.sun_disc_strength.w * d);
    }

    if (elevation > 0.075) {
        float horiz = sqrt(max(1.0 - elevation * elevation, 0.0)) / elevation;
        float2 plane = float2(sin(azimuth), cos(azimuth)) * horiz;
        float2 offset = float2(u.sky_horizon_ox.w, u.sky_zenith_oy.w);
        float2 uv_base = fract((plane - offset + 16.0) / 32.0);
        float2 uv_rim = fract((plane * 1.035 - offset + 16.0) / 32.0);
        float4 flags = sky_mask.sample(sky_smp, uv_base);
        float rim_flag = sky_mask.sample(sky_smp, uv_rim).r;
        bool underside = flags.r > 0.5;
        bool rim = rim_flag > 0.5;
        if (underside || rim) {
            float3 cloud = u.cloud_rim.xyz * 0.92;
            if (flags.b > 0.5) {
                cloud = mix(u.cloud_rim.xyz, u.cloud_underside.xyz, 0.45);
            }
            if (!underside || flags.b > 0.8) {
                cloud = u.cloud_underside.xyz * 1.035;
            }
            color = sky_mix(color, cloud, (elevation - 0.075) / 0.10);
        }
    }

    return float4(saturate(color), 1.0);
}

// ---------------------------------------------------------------------------
// Nearest-neighbour presentation pass (offscreen RGBA8 target -> swapchain).
// ---------------------------------------------------------------------------

struct PresentVsUniforms {
    float4 uv_transform; // x: scale_u, y: offset_u, z: scale_v, w: offset_v
};

vertex QuadVsOut present_vs_main(
    QuadVsIn in [[stage_in]],
    constant PresentVsUniforms &u [[buffer(0)]])
{
    QuadVsOut out;
    out.position = float4(in.position, 0.0, 1.0);
    out.uv = float2(
        in.texcoord.x * u.uv_transform.x + u.uv_transform.y,
        in.texcoord.y * u.uv_transform.z + u.uv_transform.w);
    return out;
}

fragment float4 present_fs_main(
    QuadVsOut in [[stage_in]],
    texture2d<float> scene_tex [[texture(0)]],
    sampler nearest_smp [[sampler(0)]])
{
    return scene_tex.sample(nearest_smp, in.uv);
}
