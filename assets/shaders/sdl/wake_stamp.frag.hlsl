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

// Same signed ridge and derivatives as boat_wake_objects.c and waterfront_wake_stamp.fs.
float4 objectWakePiece(float2 p, float4 a, float4 b, float life)
{
    float2 delta = p - a.xy;
    float2 direction = a.zw;
    float u = dot(delta, direction);
    if (abs(u) >= b.x) {
        return float4(0.0, 0.0, 0.0, 0.0);
    }
    float2 normal = float2(-direction.y, direction.x);
    float v = dot(delta, normal);
    float radius = sqrt(v * v + 0.25);
    float clock = b.y;
    float age = clock - u * b.w;
    float q = radius - 0.9 - 2.4 * age;
    if (q <= -7.0 || q >= 2.0) {
        return float4(0.0, 0.0, 0.0, 0.0);
    }
    float inverseWidth = 0.25 + 0.25 * step(0.0, q);
    float crestEdge = max(0.0, 1.0 - q * q * inverseWidth * inverseWidth);
    float troughQ = q + 4.5;
    float troughEdge = max(0.0, 1.0 - troughQ * troughQ / 6.25);
    float shape = crestEdge * crestEdge * crestEdge
        - 0.28 * troughEdge * troughEdge * troughEdge;
    float shapeSlope = -6.0 * q * inverseWidth * inverseWidth * crestEdge * crestEdge
        + 0.28 * 6.0 * troughQ / 6.25 * troughEdge * troughEdge;
    float riseT = clamp(age / 0.65, 0.0, 1.0);
    float fallT = clamp((age - (0.75 * life - b.x * b.w)) / (0.25 * life), 0.0, 1.0);
    float rise = riseT * riseT * (3.0 - 2.0 * riseT);
    float fall = 1.0 - fallT * fallT * (3.0 - 2.0 * fallT);
    float birth = smoothstep(0.0, 0.3, clock);
    float envelope = birth * rise * fall;
    float envelopeAge = birth * (6.0 * riseT * (1.0 - riseT) / 0.65 * fall
        - rise * 6.0 * fallT * (1.0 - fallT) / (0.25 * life));
    float angle = 3.14159265359 * u / (2.0 * b.x);
    float c = cos(angle);
    float window = c * c;
    float windowU = -3.14159265359 / b.x * c * sin(angle);
    float2 qG = normal * (v / radius) + direction * (2.4 * b.w);
    float2 gradient = envelope * (direction * (windowU * shape) + qG * (window * shapeSlope))
        - direction * (b.w * window * shape * envelopeAge);
    float narrow = max(0.0, 1.0 - q * q / (0.45 * 0.45));
    float breakup = 0.55 + 0.225 * sin(2.3 * u + 3.0 * age) + 0.225 * sin(5.1 * u - 4.2 * age);
    float foam = clamp(b.z / 1.8, 0.0, 1.0) * window * envelope * narrow * narrow * narrow * breakup;
    return float4(b.z * float3(envelope * window * shape, gradient), foam);
}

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
