// Object wake stamp and 1x1 float-blend self-probe fragment shader (SDL_GPU),
// matching assets/shaders/waterfront_wake_stamp.fs.

Texture2D<float4> objectWakeData : register(t0, space2);
SamplerState objectWakeSmp : register(s0, space2);
Texture2D<float4> probeField : register(t1, space2);
SamplerState probeFieldSmp : register(s1, space2);

cbuffer WakeStampFsUniforms : register(b0, space3)
{
    float4 probeValue;
    int4 stampParams;   // x: stampMode (0=piece, 1=probe write, 2=probe compare), y: objectWakePlayerCount, z: clampNonNegative (RGBA8 fallback), w: pad
    float4 wakeLives;   // x: objectWakeLife, y: objectWakeTrafficLife, z/w: pad
};

struct FsIn
{
    float4 position : SV_Position;
    float2 stampWorld : TEXCOORD0;
    nointerpolation int stampPiece : TEXCOORD1;
};

#include "object_wake.hlsli"

float4 main(FsIn input) : SV_Target0
{
    int stampMode = stampParams.x;
    if (stampMode == 1) {
        return probeValue;
    }
    if (stampMode == 2) {
        uint pw, ph;
        probeField.GetDimensions(pw, ph);
        float4 sampled = probeField.SampleLevel(
            probeFieldSmp, float2(0.5, 0.5) / float2((float)pw, (float)ph), 0.0);
        float4 err = abs(sampled - probeValue);
        float maxErr = max(max(err.x, err.y), max(err.z, err.w));
        return maxErr < 0.001 ? float4(1.0, 1.0, 1.0, 1.0) : float4(0.0, 0.0, 0.0, 1.0);
    }

    uint ow, oh;
    objectWakeData.GetDimensions(ow, oh);
    float2 oSize = float2((float)ow, (float)oh);
    float4 a = objectWakeData.SampleLevel(
        objectWakeSmp, (float2((float)input.stampPiece, 0.0) + 0.5) / oSize, 0.0);
    float4 b = objectWakeData.SampleLevel(
        objectWakeSmp, (float2((float)input.stampPiece, 1.0) + 0.5) / oSize, 0.0);
    float life = (input.stampPiece >= stampParams.y && wakeLives.y > 0.0)
        ? wakeLives.y : wakeLives.x;
    float4 result = objectWakePiece(input.stampWorld, a, b, life);
    if (stampParams.z != 0) {
        result = max(result, float4(0.0, 0.0, 0.0, 0.0));
    }
    return result;
}
