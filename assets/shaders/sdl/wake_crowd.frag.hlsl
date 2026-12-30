// One piece of the wakes of many boats: see wake_crowd.vert. Nothing continues them beyond the
// field, so they fade towards its edge.

#include "object_wake.hlsli"

cbuffer WakeCrowdFsUniforms : register(b0, space3)
{
    float4 field;  // z: its side in metres, w: life in seconds.
};

struct FsIn
{
    float4 position : SV_Position;
    float2 stampWorld : TEXCOORD0;
    nointerpolation float4 place : TEXCOORD1;
    nointerpolation float4 shape : TEXCOORD2;
    float2 across : TEXCOORD3;
};

float4 main(FsIn input) : SV_Target0
{
    float2 inside = min(input.across, 1.0 - input.across) * field.z;
    return objectWakePiece(input.stampWorld, input.place, input.shape, field.w)
        * smoothstep(0.0, 24.0, min(inside.x, inside.y));
}
