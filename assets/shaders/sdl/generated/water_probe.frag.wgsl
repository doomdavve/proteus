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
  coastRect : vec4<f32>,
  coastNodes : array<vec4<u32>, 288u>,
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
        let v_4 = normalize(WaterFsUniforms.waveParameters[0i].xy);
        let v_5 = WaterFsUniforms.coastRect.z;
        var v_6 : vec2<f32>;
        var v_7 : vec2<f32>;
        var v_8 : vec2<f32>;
        var v_9 : vec2<f32>;
        if ((v_5 > 0.0f)) {
          let v_10 = clamp(((v_2 - WaterFsUniforms.coastRect.xy) * v_5), vec2<f32>(), vec2<f32>(46.99900054931640625f));
          let v_11 = vec2<u32>(v_10);
          let v_12 = fract(v_10);
          let v_13 = ((v_11.y * 48u) + v_11.x);
          let v_14 = (WaterFsUniforms.coastNodes[(v_13 / 8u)][((v_13 / 2u) % 4u)] >> ((16u * (v_13 % 2u)) & 31u));
          let v_15 = (vec2<f32>(f32((v_14 & 255u)), f32(((v_14 >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
          let v_16 = (v_11 + vec2<u32>(1u, 0u));
          let v_17 = ((v_16.y * 48u) + v_16.x);
          let v_18 = (WaterFsUniforms.coastNodes[(v_17 / 8u)][((v_17 / 2u) % 4u)] >> ((16u * (v_17 % 2u)) & 31u));
          let v_19 = (vec2<f32>(f32((v_18 & 255u)), f32(((v_18 >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
          let v_20 = (v_11 + vec2<u32>(0u, 1u));
          let v_21 = ((v_20.y * 48u) + v_20.x);
          let v_22 = (WaterFsUniforms.coastNodes[(v_21 / 8u)][((v_21 / 2u) % 4u)] >> ((16u * (v_21 % 2u)) & 31u));
          let v_23 = (vec2<f32>(f32((v_22 & 255u)), f32(((v_22 >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
          let v_24 = (v_11 + vec2<u32>(1u));
          let v_25 = ((v_24.y * 48u) + v_24.x);
          let v_26 = (WaterFsUniforms.coastNodes[(v_25 / 8u)][((v_25 / 2u) % 4u)] >> ((16u * (v_25 % 2u)) & 31u));
          let v_27 = (vec2<f32>(f32((v_26 & 255u)), f32(((v_26 >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
          let v_28 = v_12.x;
          let v_29 = vec2<f32>(v_28, v_28);
          let v_30 = v_12.y;
          let v_31 = vec2<f32>(v_30, v_30);
          let v_32 = mix(mix(v_15, v_19, v_29), mix(v_23, v_27, v_29), v_31);
          let v_33 = (mix((v_19 - v_15), (v_27 - v_23), v_31) * v_5);
          let v_34 = (mix((v_23 - v_15), (v_27 - v_19), v_29) * v_5);
          v_6 = v_32;
          v_7 = v_34;
          v_8 = v_33;
          v_9 = (v_2 + (v_4 * v_32.y));
        } else {
          v_6 = vec2<f32>(1.0f, 0.0f);
          v_7 = vec2<f32>();
          v_8 = vec2<f32>();
          v_9 = v_2;
        }
        let v_35 = v_9;
        let v_36 = v_8;
        let v_37 = v_7;
        let v_38 = v_6;
        var v_39 : vec3<f32>;
        {
          var v_40 : vec3<f32>;
          v_40 = vec3<f32>();
          var v_41 : i32;
          v_41 = 0i;
          loop {
            let v_42 = v_41;
            let v_43 = v_40;
            if ((v_42 < 10i)) {
              continue;
            } else {
              v_39 = v_43;
              break;
            }

            continuing {
              let v_44 = WaterFsUniforms.waveParameters[v_42];
              let v_45 = v_44.xy;
              let v_46 = (dot(v_45, v_35) - v_44.w);
              let v_47 = sin(v_46);
              let v_48 = v_44.z;
              let v_49 = (length(v_45) * v_48);
              let v_50 = (v_45 * ((v_48 * cos(v_46)) * (1.0f + ((2.0f * v_49) * v_47))));
              v_40 = (v_43 + vec3<f32>((v_48 * (v_47 + (v_49 * ((v_47 * v_47) - 0.5f)))), v_50.x, v_50.y));
              v_41 = (v_42 + 1i);
            }
          }
        }
        let v_51 = v_39;
        let v_52 = v_51.yz;
        v_3 = vec3<f32>(v_51.x, (((((v_52 + (vec2<f32>(v_36.y, v_37.y) * dot(v_52, v_4)))).xy * v_38.x) + (vec2<f32>(v_36.x, v_37.x) * v_51.x))).xy);
        break;
      }
      var v_53 : vec3<f32>;
      {
        var v_54 : vec3<f32>;
        v_54 = vec3<f32>();
        var v_55 : i32;
        v_55 = 0i;
        loop {
          var v_56 : vec3<f32>;
          let v_57 = v_55;
          let v_58 = v_54;
          if ((v_57 < 3i)) {
            let v_59 = WaterFsUniforms.waveParameters[v_57];
            var v_60 : f32;
            if ((WaterFsUniforms.flagsA.z != 0i)) {
              v_60 = 1.0f;
            } else {
              v_60 = 1.0f;
            }
            let v_61 = v_60;
            let v_62 = v_59.xy;
            let v_63 = (v_62 * ((v_59.z * cos((dot(v_62, v_2) - v_59.w))) * v_61));
            v_56 = (v_58 + vec3<f32>(0.0f, v_63.x, v_63.y));
            continue;
          } else {
            v_53 = v_58;
            break;
          }

          continuing {
            v_54 = v_56;
            v_55 = (v_57 + 1i);
          }
        }
      }
      v_3 = v_53;
    }
  }
  let v_64 = v_3;
  v = vec4<f32>(v_1.y, v_64.y, v_64.z, 1.0f);
}

@fragment
fn main(@location(2u) v_65 : vec3<f32>) -> @location(0u) vec4<f32> {
  main_inner(v_65);
  return v;
}
