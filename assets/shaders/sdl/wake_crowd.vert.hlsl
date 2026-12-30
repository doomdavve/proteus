// The wakes of many boats, stamped into the same field as wake_stamp.vert's: one instance for each
// piece, and no vertices. What a piece can reach is worked out here from its record.

struct WakePiece
{
    float4 place;  // Middle X/Z in shader world, unit direction.
    float4 shape;  // Half length, age in seconds, amplitude, seconds a metre.
};
StructuredBuffer<WakePiece> pieces : register(t0, space0);

cbuffer WakeCrowdVsUniforms : register(b0, space1)
{
    float4 field;  // xy: world X/Z of the field's corner, z: its side in metres, w: life in seconds.
};

struct VsOut
{
    float4 position : SV_Position;
    float2 stampWorld : TEXCOORD0;
    nointerpolation float4 place : TEXCOORD1;
    nointerpolation float4 shape : TEXCOORD2;
    float2 across : TEXCOORD3;  // Of the field, 0 to 1.
};

static const float2 CORNERS[6] = {
    float2(-1.0, 0.0), float2(-1.0, 1.0), float2(1.0, 1.0),
    float2(-1.0, 0.0), float2(1.0, 1.0), float2(1.0, 0.0)
};

VsOut main(uint vertex : SV_VertexID, uint instance : SV_InstanceID)
{
    WakePiece piece = pieces[instance];
    // The crest runs out at 2.4 m/s to both sides; before its trough there is nothing.
    float span = piece.shape.x * piece.shape.w;
    float young = max(piece.shape.y - span, 0.0);
    float old = min(piece.shape.y + span, field.w - span);
    float inner = 2.4 * young - 6.1;
    float outer = 2.4 * old + 2.9;
    float near = inner > 0.5 ? sqrt(inner * inner - 0.25) : 0.0;
    float2 corner = CORNERS[vertex % 6];
    float v = lerp(near, outer, corner.y) * (vertex < 6 ? 1.0 : -1.0);
    float u = young < old ? corner.x * piece.shape.x : 0.0;
    float2 direction = piece.place.zw;

    VsOut output;
    output.stampWorld = piece.place.xy + direction * u + float2(-direction.y, direction.x) * v;
    output.across = (output.stampWorld - field.xy) / field.z;
    output.position = float4(2.0 * output.across.x - 1.0, 1.0 - 2.0 * output.across.y, 0.5, 1.0);
    output.place = piece.place;
    output.shape = piece.shape;
    return output;
}
