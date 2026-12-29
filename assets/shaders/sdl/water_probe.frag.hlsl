// Test-only (validate_gpu_sdl_sea): writes the shipped water's drawn height and wave slope as numbers.
// It includes the shipped fragment shader, so there is no second copy of the waves to keep in step.
#define main waterMain
#include "water.frag.hlsl"
#undef main

float4 main(FsIn input) : SV_Target0
{
    // Height comes from water.vert; w marks a covered pixel.
    float2 p = input.worldPosition.xz;
    float2 slope = ambientWaves(p, 0.0).yz;
    float unusedFoam = 0.0;
    float3 wake = crossingWake(p, cameraPosition_crossingTime.w)
        + playerWake(p, unusedFoam) + vesselWake(p).xyz + stormWave(p).xyz
        + radialWave(p).xyz;
    float3 wakeScale = coastWakeScale(p);
    slope += wake.yz * wakeScale.x + wake.x * wakeScale.yz;
    return float4(input.worldPosition.y, slope, 1.0);
}
