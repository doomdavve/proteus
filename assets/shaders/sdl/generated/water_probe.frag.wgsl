diagnostic(off, derivative_uniformity);

@group(2u) @binding(0u) var terrainHeights : texture_2d<f32>;

@group(2u) @binding(11u) var terrainSmp : sampler;

@group(2u) @binding(1u) var reflectionTexture : texture_2d<f32>;

@group(2u) @binding(12u) var reflectionSmp : sampler;

@group(2u) @binding(2u) var shadowMap : texture_2d<f32>;

@group(2u) @binding(13u) var shadowSmp : sampler;

@group(2u) @binding(3u) var farShadowMap : texture_2d<f32>;

@group(2u) @binding(14u) var farShadowSmp : sampler;

@group(2u) @binding(4u) var waterAtlas : texture_2d<f32>;

@group(2u) @binding(15u) var waterAtlasSmp : sampler;

@group(2u) @binding(5u) var objectWakeData : texture_2d<f32>;

@group(2u) @binding(16u) var objectWakeSmp : sampler;

@group(2u) @binding(6u) var stampField : texture_2d<f32>;

@group(2u) @binding(17u) var stampFieldSmp : sampler;

@group(2u) @binding(7u) var historyField : texture_2d<f32>;

@group(2u) @binding(18u) var historyFieldSmp : sampler;

@group(2u) @binding(8u) var sceneDepth : texture_2d<f32>;

@group(2u) @binding(19u) var sceneDepthSmp : sampler;

@group(2u) @binding(9u) var lightClusters : texture_2d<f32>;

@group(2u) @binding(20u) var lightClustersSmp : sampler;

@group(2u) @binding(10u) var nordicTile : texture_2d<f32>;

@group(2u) @binding(21u) var nordicTileSmp : sampler;

struct S {
  reflectionViewProjection : mat4x4<f32>,
  lightViewProjection : mat4x4<f32>,
  farLightViewProjection : mat4x4<f32>,
  objectColor : vec4<f32>,
  cameraPosition_crossingTime : vec4<f32>,
  sunDirection_waterShadowFloor : vec4<f32>,
  waterLight_glintSheen : vec4<f32>,
  glintColor_glintSparkle : vec4<f32>,
  highlightTint_windowLight : vec4<f32>,
  detailPhase_wakeAmp_surfScale : vec4<f32>,
  reflectionRipplePhase : vec4<f32>,
  wakeOffset_presScale_histGain : vec4<f32>,
  wavePatch : vec4<f32>,
  objectLives_reflTexel : vec4<f32>,
  stampRect : vec4<f32>,
  historyRect : vec4<f32>,
  historyDecode : vec4<f32>,
  sceneDepthParams : vec4<f32>,
  atlasRect : vec4<f32>,
  shoreFoam_gustOffset : vec4<f32>,
  squallWater : vec4<f32>,
  lightClusterLayout : vec4<f32>,
  nordicPhase : vec4<f32>,
  nordicOptions : vec4<f32>,
  flagsA : vec4<i32>,
  flagsB : vec4<i32>,
  flagsC : vec4<i32>,
  flagsD : vec4<i32>,
  flagsE : vec4<i32>,
  waveParameters : array<vec4<f32>, 10u>,
  radialOrigin : array<vec4<f32>, 4u>,
  radialMotion : array<vec4<f32>, 4u>,
  stormArea : vec4<f32>,
  stormPhase : vec4<f32>,
  stormMotion : vec4<f32>,
  vesselOrigin : vec4<f32>,
  vesselMotion : vec4<f32>,
  vesselShape : vec4<f32>,
  gustWaves : array<vec4<f32>, 4u>,
  glitterWaves : array<vec4<f32>, 5u>,
  terrainRect : vec4<f32>,
}

@group(3u) @binding(0u) var<uniform> WaterFsUniforms : S;

struct S_1 {
  playerWakeOrigins : array<vec4<f32>, 64u>,
  playerWakeParameters : array<vec4<f32>, 64u>,
}

@group(3u) @binding(1u) var<uniform> WaterFsLegacyWakes : S_1;

var<private> v : vec4<f32>;

fn main_inner(v_1 : vec3<f32>) {
  let v_2 = v_1.xz;
  var v_3 : vec3<f32>;
  switch(0u) {
    default: {
      if ((WaterFsUniforms.flagsA.x == 2i)) {
        var v_4 : vec3<f32>;
        {
          var v_5 : vec3<f32>;
          v_5 = vec3<f32>();
          var v_6 : i32;
          v_6 = 0i;
          loop {
            let v_7 = v_6;
            let v_8 = v_5;
            if ((v_7 < 10i)) {
              continue;
            } else {
              v_4 = v_8;
              break;
            }

            continuing {
              let v_9 = WaterFsUniforms.waveParameters[v_7];
              let v_10 = v_9.xy;
              let v_11 = (dot(v_10, v_2) - v_9.w);
              let v_12 = sin(v_11);
              let v_13 = v_9.z;
              let v_14 = (length(v_10) * v_13);
              let v_15 = (v_10 * ((v_13 * cos(v_11)) * (1.0f + ((2.0f * v_14) * v_12))));
              v_5 = (v_8 + vec3<f32>(0.0f, v_15.x, v_15.y));
              v_6 = (v_7 + 1i);
            }
          }
        }
        v_3 = v_4;
        break;
      }
      var v_16 : vec3<f32>;
      {
        var v_17 : vec3<f32>;
        v_17 = vec3<f32>();
        var v_18 : i32;
        v_18 = 0i;
        loop {
          var v_19 : vec3<f32>;
          let v_20 = v_18;
          let v_21 = v_17;
          if ((v_20 < 3i)) {
            let v_22 = WaterFsUniforms.waveParameters[v_20];
            var v_23 : f32;
            if ((WaterFsUniforms.flagsA.z != 0i)) {
              v_23 = 1.0f;
            } else {
              v_23 = 1.0f;
            }
            let v_24 = v_23;
            let v_25 = v_22.xy;
            let v_26 = (v_25 * ((v_22.z * cos((dot(v_25, v_2) - v_22.w))) * v_24));
            v_19 = (v_21 + vec3<f32>(0.0f, v_26.x, v_26.y));
            continue;
          } else {
            v_16 = v_21;
            break;
          }

          continuing {
            v_17 = v_19;
            v_18 = (v_20 + 1i);
          }
        }
      }
      v_3 = v_16;
    }
  }
  let v_27 = v_3;
  v = vec4<f32>(v_1.y, v_27.y, v_27.z, 1.0f);
}

@fragment
fn main(@location(2u) v_28 : vec3<f32>) -> @location(0u) vec4<f32> {
  main_inner(v_28);
  return v;
}
