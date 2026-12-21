// Console backdrop 9-tap blur vertex shader (SDL_GPU, ready for RE3.4).
// Uses the device fullscreen quad vertex layout (position FLOAT2, texcoord FLOAT2 in [0,1]).
// pos_rect maps [0,1]x[0,1] into target pixel space (x, y, w, h) converted to top-down NDC via
// target_inv_size.xy; uv_rect maps [0,1]x[0,1] into source texture UV (u0, v0, u_span, v_span).

cbuffer ConsoleBlurVsUniforms : register(b0, space1)
{
    float4 pos_rect;        // x, y, w, h in target logical pixels
    float4 uv_rect;         // u0, v0, u_span, v_span in source UV
    float4 target_inv_size; // x: 1/target_w, y: 1/target_h, zw: unused
};

struct VsIn
{
    float2 position : TEXCOORD0;
    float2 texcoord : TEXCOORD1;
};

struct VsOut
{
    float4 position : SV_Position;
    float2 uv : TEXCOORD0;
};

VsOut main(VsIn input)
{
    VsOut output;
    float2 px = pos_rect.xy + input.texcoord * pos_rect.zw;
    float2 ndc = float2(
        px.x * 2.0 * target_inv_size.x - 1.0,
        1.0 - px.y * 2.0 * target_inv_size.y);
    output.position = float4(ndc, 0.0, 1.0);
    output.uv = uv_rect.xy + input.texcoord * uv_rect.zw;
    return output;
}
