// Instanced 3D waterfront city / scenery / actors vertex shader (SDL_GPU),
// matching assets/shaders/waterfront_city.vs.

cbuffer CityVsUniforms : register(b0, space1)
{
    float4x4 view_projection;
    int facade_pass;
    int pad0;
    int pad1;
    int pad2;
};

struct VsIn
{
    float3 position : TEXCOORD0;
    float4 normal_occ : TEXCOORD1; // xyz: normal (y = facade_id on facade meshes), w: 1 + baked AO
    float2 texcoord : TEXCOORD2;
    float4 color : TEXCOORD3;
    float4 model_col0 : TEXCOORD4;
    float4 model_col1 : TEXCOORD5;
    float4 model_col2 : TEXCOORD6;
    float4 model_col3 : TEXCOORD7;
    float3 normal_col0 : TEXCOORD8;
    float3 normal_col1 : TEXCOORD9;
    float3 normal_col2 : TEXCOORD10;
    float4 object_color : TEXCOORD11;
    float emissive : TEXCOORD12;
};

struct VsOut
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

VsOut main(VsIn input)
{
    VsOut output;
    float4 world_pos = input.model_col0 * input.position.x
        + input.model_col1 * input.position.y
        + input.model_col2 * input.position.z
        + input.model_col3;

    float3 normal_in = input.normal_occ.xyz;
    int facade_id = 0;
    if (facade_pass != 0) {
        facade_id = (int)(input.normal_occ.y + 0.5);
        normal_in.y = 0.0;
    }

    float3 wn = input.normal_col0 * normal_in.x
        + input.normal_col1 * normal_in.y
        + input.normal_col2 * normal_in.z;
    float wn_len = length(wn);

    output.position = mul(view_projection, world_pos);
    output.uv = input.texcoord;
    output.vertex_color = input.color;
    output.world_position = world_pos.xyz;
    output.world_normal = wn_len > 1e-6 ? (wn / wn_len) : float3(0.0, 1.0, 0.0);
    output.occlusion = clamp((input.normal_occ.w - 1.0) / 255.0, 0.0, 1.0);
    output.object_color = input.object_color;
    output.emissive = input.emissive > 0.5 ? 1 : 0;
    output.facade_id = facade_id;
    return output;
}
