// Test-only (validate_gpu_sdl_sea): writes the shipped water's drawn height and wave slope as numbers.
// It includes the shipped fragment shader, so there is no second copy of the waves to keep in step.
#define main waterMain
#include "water.frag.hlsl"
#undef main

float4 main(FsIn input) : SV_Target0
{
    // Height comes from water.vert; w marks a covered pixel.
    return float4(input.worldPosition.y, ambientWaves(input.worldPosition.xz, 0.0).yz, 1.0);
}
