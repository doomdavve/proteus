diagnostic(off, derivative_uniformity);

@group(2u) @binding(0u) var terrainHeights : texture_2d<f32>;

@group(2u) @binding(1u) var terrainSmp : sampler;

@group(2u) @binding(2u) var reflectionTexture : texture_2d<f32>;

@group(2u) @binding(3u) var reflectionSmp : sampler;

@group(2u) @binding(4u) var shadowMap : texture_2d<f32>;

@group(2u) @binding(5u) var shadowSmp : sampler;

@group(2u) @binding(6u) var farShadowMap : texture_2d<f32>;

@group(2u) @binding(7u) var farShadowSmp : sampler;

@group(2u) @binding(8u) var waterAtlas : texture_2d<f32>;

@group(2u) @binding(9u) var waterAtlasSmp : sampler;

@group(2u) @binding(10u) var objectWakeData : texture_2d<f32>;

@group(2u) @binding(11u) var objectWakeSmp : sampler;

@group(2u) @binding(12u) var stampField : texture_2d<f32>;

@group(2u) @binding(13u) var stampFieldSmp : sampler;

@group(2u) @binding(14u) var historyField : texture_2d<f32>;

@group(2u) @binding(15u) var historyFieldSmp : sampler;

@group(2u) @binding(16u) var sceneDepth : texture_2d<f32>;

@group(2u) @binding(17u) var sceneDepthSmp : sampler;

@group(2u) @binding(18u) var lightClusters : texture_2d<f32>;

@group(2u) @binding(19u) var lightClustersSmp : sampler;

@group(2u) @binding(20u) var nordicTile : texture_2d<f32>;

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

fn main_inner(v_1 : vec4<f32>, v_2 : vec4<f32>, v_3 : vec3<f32>, v_4 : vec3<f32>) {
  var v_5 : array<vec2<f32>, 4u>;
  var v_6 : array<f32, 4u>;
  var v_7 : array<f32, 4u>;
  var v_8 : vec4<f32>;
  switch(0u) {
    default: {
      let v_9 = v_3.xz;
      let v_10 = (max(length(dpdx(v_9)), length(dpdy(v_9))) * WaterFsUniforms.detailPhase_wakeAmp_surfScale.w);
      let v_11 = (v_9 - WaterFsUniforms.wavePatch.xy);
      let v_12 = length(v_11);
      let v_13 = WaterFsUniforms.flagsA.x;
      let v_14 = WaterFsUniforms.flagsA.y;
      let v_15 = WaterFsUniforms.coastRect.z;
      let v_16 = (v_15 > 0.0f);
      var v_17 : vec2<f32>;
      if (v_16) {
        let v_18 = clamp(((v_9 - WaterFsUniforms.coastRect.xy) * v_15), vec2<f32>(), vec2<f32>(46.99900054931640625f));
        let v_19 = vec2<u32>(v_18);
        let v_20 = fract(v_18);
        let v_21 = ((v_19.y * 48u) + v_19.x);
        let v_22 = (WaterFsUniforms.coastNodes[(v_21 / 8u)][((v_21 / 2u) % 4u)] >> ((16u * (v_21 % 2u)) & 31u));
        let v_23 = (v_19 + vec2<u32>(1u, 0u));
        let v_24 = ((v_23.y * 48u) + v_23.x);
        let v_25 = (WaterFsUniforms.coastNodes[(v_24 / 8u)][((v_24 / 2u) % 4u)] >> ((16u * (v_24 % 2u)) & 31u));
        let v_26 = (v_19 + vec2<u32>(0u, 1u));
        let v_27 = ((v_26.y * 48u) + v_26.x);
        let v_28 = (WaterFsUniforms.coastNodes[(v_27 / 8u)][((v_27 / 2u) % 4u)] >> ((16u * (v_27 % 2u)) & 31u));
        let v_29 = (v_19 + vec2<u32>(1u));
        let v_30 = ((v_29.y * 48u) + v_29.x);
        let v_31 = (WaterFsUniforms.coastNodes[(v_30 / 8u)][((v_30 / 2u) % 4u)] >> ((16u * (v_30 % 2u)) & 31u));
        let v_32 = v_20.x;
        let v_33 = vec2<f32>(v_32, v_32);
        let v_34 = v_20.y;
        v_17 = mix(mix((vec2<f32>(f32((v_22 & 255u)), f32(((v_22 >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f)), (vec2<f32>(f32((v_25 & 255u)), f32(((v_25 >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f)), v_33), mix((vec2<f32>(f32((v_28 & 255u)), f32(((v_28 >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f)), (vec2<f32>(f32((v_31 & 255u)), f32(((v_31 >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f)), v_33), vec2<f32>(v_34, v_34));
      } else {
        v_17 = vec2<f32>(1.0f, 0.0f);
      }
      let v_35 = v_17;
      let v_36 = (v_13 == 2i);
      var v_37 : bool;
      if (select(false, v_16, v_36)) {
        v_37 = (v_35.x == 0.0f);
      } else {
        v_37 = false;
      }
      var v_38 : bool;
      if (v_37) {
        v_38 = (v_35.y >= 5.0f);
      } else {
        v_38 = false;
      }
      let v_39 = v_38;
      var v_40 : bool;
      if ((v_14 == 1i)) {
        v_40 = (v_12 < WaterFsUniforms.wavePatch.w);
      } else {
        v_40 = false;
      }
      var v_41 : bool;
      if (v_40) {
        v_41 = !(v_39);
      } else {
        v_41 = false;
      }
      if (v_41) {
        discard;
        return;
      }
      var v_42 : bool;
      if ((v_14 == 2i)) {
        v_42 = (v_12 >= WaterFsUniforms.wavePatch.w);
      } else {
        v_42 = false;
      }
      if (v_42) {
        discard;
        return;
      }
      let v_43 = WaterFsUniforms.waterLight_glintSheen.xyz;
      let v_44 = ((WaterFsUniforms.objectColor.xyz * v_2.xyz) * v_43);
      let v_45 = normalize(v_4);
      var v_46 : f32;
      var v_47 : vec4<f32>;
      var v_48 : i32;
      switch(0u) {
        default: {
          let v_49 = WaterFsUniforms.flagsB.z;
          if ((v_49 == 0i)) {
            v_46 = 0.0f;
            v_47 = vec4<f32>(64.0f, 25.0f, 0.0f, 1.0f);
            v_48 = v_49;
            break;
          }
          let v_50 = WaterFsUniforms.atlasRect;
          let v_51 = ((v_9 - v_50.xy) * v_50.zw);
          let v_52 = min(v_51, (vec2<f32>(1.0f) - v_51));
          let v_53 = smoothstep(0.0f, 0.00999999977648258209f, min(v_52.x, v_52.y));
          let v_54 = textureSampleLevel(waterAtlas, waterAtlasSmp, clamp(v_51, vec2<f32>(), vec2<f32>(1.0f)), 0.0f);
          v_46 = v_53;
          v_47 = vec4<f32>((v_54.x * 63.75f), (v_54.y * 25.5f), v_54.z, v_54.w);
          v_48 = v_49;
        }
      }
      let v_55 = v_48;
      let v_56 = v_47;
      let v_57 = v_46;
      let v_58 = (0.18000000715255737305f + ((0.81999999284744262695f * smoothstep(0.10000000149011611938f, 0.64999997615814208984f, v_56.w)) * (1.0f - (0.40000000596046447754f * smoothstep(0.30000001192092895508f, 0.80000001192092895508f, v_56.z)))));
      let v_59 = v_3.z;
      let v_60 = v_3.x;
      let v_61 = (1.0f - smoothstep(28.0f, 100.0f, abs((v_60 - (12.0f - (0.09000000357627868652f * v_59))))));
      let v_62 = mix((1.0f - ((0.81999999284744262695f * v_61) * smoothstep(-190.0f, -55.0f, v_59))), v_58, v_57);
      var v_63 : f32;
      var v_64 : bool;
      var v_65 : i32;
      switch(0u) {
        default: {
          let v_66 = WaterFsUniforms.flagsC.x;
          let v_67 = (v_66 != 0i);
          var v_68 : bool;
          if (v_67) {
            v_68 = (WaterFsUniforms.flagsA.z == 0i);
          } else {
            v_68 = true;
          }
          if (v_68) {
            v_63 = 0.0f;
            v_64 = v_67;
            v_65 = v_66;
            break;
          }
          let v_69 = ((v_9 + (vec2<f32>(sin(((v_59 * 0.06100000068545341492f) + 1.29999995231628417969f)), sin(((v_60 * 0.05299999937415122986f) + 0.40000000596046447754f))) * 9.0f)) + (vec2<f32>(sin(((v_59 * 0.23000000417232513428f) + (v_60 * 0.07000000029802322388f))), sin(((v_60 * 0.18999999761581420898f) - (v_59 * 0.05000000074505805969f)))) * 3.0f));
          var v_70 : f32;
          {
            var v_71 : f32;
            v_71 = 0.0f;
            var v_72 : i32;
            v_72 = 0i;
            loop {
              let v_73 = v_72;
              let v_74 = v_71;
              if ((v_73 < 4i)) {
                continue;
              } else {
                v_70 = v_74;
                break;
              }

              continuing {
                v_71 = (v_74 + sin((dot(WaterFsUniforms.gustWaves[v_73].xy, v_69) - WaterFsUniforms.gustWaves[v_73].z)));
                v_72 = (v_73 + 1i);
              }
            }
          }
          let v_75 = (smoothstep(1.29999995231628417969f, 2.5f, v_70) * smoothstep(0.34999999403953552246f, 0.80000001192092895508f, v_62));
          let v_76 = WaterFsUniforms.squallWater.w;
          var v_77 : bool;
          if ((v_76 > 0.0f)) {
            v_77 = (WaterFsUniforms.squallWater.z > 0.0f);
          } else {
            v_77 = false;
          }
          var v_78 : f32;
          if (v_77) {
            v_78 = max(v_75, ((0.5f * v_76) * (1.0f - smoothstep(0.80000001192092895508f, 1.70000004768371582031f, (length((v_9 - WaterFsUniforms.squallWater.xy)) / WaterFsUniforms.squallWater.z)))));
          } else {
            v_78 = v_75;
          }
          v_63 = v_78;
          v_64 = v_67;
          v_65 = v_66;
        }
      }
      let v_79 = v_65;
      let v_80 = v_64;
      let v_81 = v_63;
      var v_82 : vec3<f32>;
      switch(0u) {
        default: {
          if ((v_15 <= 0.0f)) {
            v_82 = vec3<f32>(1.0f, 0.0f, 0.0f);
            break;
          }
          var v_83 : vec2<f32>;
          var v_84 : vec2<f32>;
          var v_85 : vec2<f32>;
          if (v_16) {
            let v_86 = clamp(((v_9 - WaterFsUniforms.coastRect.xy) * v_15), vec2<f32>(), vec2<f32>(46.99900054931640625f));
            let v_87 = vec2<u32>(v_86);
            let v_88 = fract(v_86);
            let v_89 = ((v_87.y * 48u) + v_87.x);
            let v_90 = (vec2<f32>(0.0f, f32((((WaterFsUniforms.coastNodes[(v_89 / 8u)][((v_89 / 2u) % 4u)] >> ((16u * (v_89 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
            let v_91 = (v_87 + vec2<u32>(1u, 0u));
            let v_92 = ((v_91.y * 48u) + v_91.x);
            let v_93 = (vec2<f32>(0.0f, f32((((WaterFsUniforms.coastNodes[(v_92 / 8u)][((v_92 / 2u) % 4u)] >> ((16u * (v_92 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
            let v_94 = (v_87 + vec2<u32>(0u, 1u));
            let v_95 = ((v_94.y * 48u) + v_94.x);
            let v_96 = (vec2<f32>(0.0f, f32((((WaterFsUniforms.coastNodes[(v_95 / 8u)][((v_95 / 2u) % 4u)] >> ((16u * (v_95 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
            let v_97 = (v_87 + vec2<u32>(1u));
            let v_98 = ((v_97.y * 48u) + v_97.x);
            let v_99 = (vec2<f32>(0.0f, f32((((WaterFsUniforms.coastNodes[(v_98 / 8u)][((v_98 / 2u) % 4u)] >> ((16u * (v_98 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
            let v_100 = v_88.x;
            let v_101 = vec2<f32>(v_100, v_100);
            let v_102 = v_88.y;
            let v_103 = vec2<f32>(v_102, v_102);
            let v_104 = mix(mix(v_90, v_93, v_101), mix(v_96, v_99, v_101), v_103);
            let v_105 = (mix((v_93 - v_90), (v_99 - v_96), v_103) * v_15);
            v_83 = (mix((v_96 - v_90), (v_99 - v_93), v_101) * v_15);
            v_84 = v_105;
            v_85 = v_104;
          } else {
            v_83 = vec2<f32>();
            v_84 = vec2<f32>();
            v_85 = vec2<f32>(1.0f, 0.0f);
          }
          let v_106 = v_85;
          let v_107 = v_84;
          let v_108 = v_83;
          let v_109 = clamp((4.0f * (1.0f - (v_106.y * 0.20000000298023223877f))), 0.0f, 1.0f);
          var v_110 : bool;
          if ((v_109 > 0.0f)) {
            v_110 = (v_109 < 1.0f);
          } else {
            v_110 = false;
          }
          var v_111 : f32;
          if (v_110) {
            v_111 = ((-4.80000019073486328125f * v_109) * (1.0f - v_109));
          } else {
            v_111 = 0.0f;
          }
          let v_112 = v_111;
          v_82 = vec3<f32>(((v_109 * v_109) * (3.0f - (2.0f * v_109))), (v_112 * v_107.y), (v_112 * v_108.y));
        }
      }
      let v_113 = v_82;
      var v_114 : vec4<f32>;
      switch(0u) {
        default: {
          let v_115 = WaterFsUniforms.vesselShape.x;
          var v_116 : bool;
          if (!((v_115 < 0.0f))) {
            v_116 = (WaterFsUniforms.vesselMotion.y <= 0.0f);
          } else {
            v_116 = true;
          }
          if (v_116) {
            v_114 = vec4<f32>();
            break;
          }
          let v_117 = WaterFsUniforms.vesselOrigin;
          let v_118 = (v_9 - v_117.xy);
          let v_119 = vec2<f32>(-(WaterFsUniforms.vesselOrigin.w), WaterFsUniforms.vesselOrigin.z);
          let v_120 = v_117.zw;
          let v_121 = dot(v_118, v_120);
          let v_122 = WaterFsUniforms.vesselMotion.x;
          let v_123 = (v_121 / v_122);
          let v_124 = (v_115 - v_123);
          var v_125 : bool;
          if (!((v_123 <= 0.0f))) {
            v_125 = (v_123 >= WaterFsUniforms.vesselMotion.z);
          } else {
            v_125 = true;
          }
          var v_126 : bool;
          if (!(v_125)) {
            v_126 = (v_124 <= 0.0f);
          } else {
            v_126 = true;
          }
          var v_127 : bool;
          if (!(v_126)) {
            v_127 = (v_124 >= WaterFsUniforms.vesselMotion.w);
          } else {
            v_127 = true;
          }
          if (v_127) {
            v_114 = vec4<f32>();
            break;
          }
          let v_128 = dot(v_118, v_119);
          let v_129 = sqrt(((v_128 * v_128) + 4.0f));
          let v_130 = WaterFsUniforms.vesselShape.z;
          let v_131 = (v_129 - (v_130 * v_124));
          let v_132 = abs(v_131);
          let v_133 = WaterFsUniforms.vesselShape.w;
          if ((v_132 >= v_133)) {
            v_114 = vec4<f32>();
            break;
          }
          let v_134 = WaterFsUniforms.vesselShape.y;
          let v_135 = (v_133 * v_133);
          let v_136 = (1.0f - ((v_131 * v_131) / v_135));
          let v_137 = ((6.28318548202514648438f / v_134) * v_131);
          let v_138 = cos(v_137);
          let v_139 = (((v_138 * v_136) * v_136) * v_136);
          let v_140 = (v_136 * (v_136 * ((((-6.28318548202514648438f / v_134) * sin(v_137)) * v_136) - (((v_138 * 6.0f) * v_131) / v_135))));
          let v_141 = WaterFsUniforms.vesselMotion.z;
          let v_142 = sin(((3.14159274101257324219f * v_123) / v_141));
          let v_143 = WaterFsUniforms.vesselMotion.w;
          let v_144 = sin(((3.14159274101257324219f * v_124) / v_143));
          let v_145 = (v_142 * v_142);
          let v_146 = (v_144 * v_144);
          let v_147 = ((3.14159274101257324219f / v_141) * sin(((6.28318548202514648438f * v_123) / v_141)));
          let v_148 = (v_145 * v_146);
          let v_149 = (v_148 * v_140);
          let v_150 = ((v_120 * (((((v_147 * v_146) - (v_145 * ((3.14159274101257324219f / v_143) * sin(((6.28318548202514648438f * v_124) / v_143))))) * v_139) + (v_149 * v_130)) / v_122)) + (v_119 * ((v_149 * v_128) / v_129)));
          v_114 = (vec4<f32>((v_148 * v_139), v_150.x, v_150.y, 0.0f) * WaterFsUniforms.vesselMotion.y);
        }
      }
      let v_151 = v_114;
      var v_152 : vec4<f32>;
      var v_153 : f32;
      switch(0u) {
        default: {
          let v_154 = WaterFsUniforms.stormArea.z;
          var v_155 : bool;
          if (!((v_154 <= 0.0f))) {
            v_155 = (WaterFsUniforms.stormArea.w <= 0.0f);
          } else {
            v_155 = true;
          }
          if (v_155) {
            v_152 = vec4<f32>();
            v_153 = v_154;
            break;
          }
          let v_156 = (v_9 - WaterFsUniforms.stormArea.xy);
          let v_157 = (v_154 * v_154);
          let v_158 = (dot(v_156, v_156) / v_157);
          if ((v_158 >= 1.0f)) {
            v_152 = vec4<f32>();
            v_153 = v_154;
            break;
          }
          let v_159 = (1.0f - v_158);
          let v_160 = ((v_159 * v_159) * v_159);
          v_5 = array<vec2<f32>, 4u>(vec2<f32>(-0.27000001072883605957f, -0.31999999284744262695f), vec2<f32>(-0.37999999523162841797f, -0.25999999046325683594f), vec2<f32>(-0.15999999642372131348f, -0.30000001192092895508f), vec2<f32>(-0.46999999880790710449f, -0.18000000715255737305f));
          v_6 = array<f32, 4u>(0.80000001192092895508f, 0.40000000596046447754f, 0.21999999880790710449f, 0.11999999731779098511f);
          v_7 = array<f32, 4u>(0.0f, 1.10000002384185791016f, 2.70000004768371582031f, 4.19999980926513671875f);
          let v_161 = (dot(v_156, vec2<f32>(-0.01300000026822090149f, 0.01700000092387199402f)) - WaterFsUniforms.stormMotion.z);
          var v_162 : vec4<f32>;
          {
            var v_163 : vec4<f32>;
            v_163 = vec4<f32>();
            var v_164 : i32;
            v_164 = 0i;
            loop {
              let v_165 = v_164;
              let v_166 = v_163;
              if ((v_165 < 4i)) {
                continue;
              } else {
                v_162 = v_166;
                break;
              }

              continuing {
                let v_167 = &(v_7[v_165]);
                let v_168 = (v_161 + (*(v_167) * 0.73000001907348632812f));
                let v_169 = (0.85000002384185791016f * cos(v_168));
                let v_170 = &(v_5[v_165]);
                let v_171 = (((dot(v_156, *(v_170)) + (0.85000002384185791016f * sin(v_168))) + *(v_167)) - WaterFsUniforms.stormPhase[v_165]);
                let v_172 = (WaterFsUniforms.stormArea.w * v_6[v_165]);
                let v_173 = ((2.0f * v_171) + 0.40000000596046447754f);
                let v_174 = (v_172 * (sin(v_171) + (0.11999999731779098511f * sin(v_173))));
                let v_175 = (v_172 * (cos(v_171) + (0.23999999463558197021f * cos(v_173))));
                let v_176 = ((((v_156 * ((-6.0f * v_159) * v_159)) / vec2<f32>(v_157, v_157)) * v_174) + ((*(v_170) + (vec2<f32>(-0.01300000026822090149f, 0.01700000092387199402f) * v_169)) * (v_160 * v_175)));
                v_163 = (v_166 + vec4<f32>((v_160 * v_174), v_176.x, v_176.y, 0.0f));
                v_164 = (v_165 + 1i);
              }
            }
          }
          v_152 = v_162;
          v_153 = v_154;
        }
      }
      let v_177 = v_153;
      let v_178 = v_152;
      var v_179 : vec4<f32>;
      {
        var v_180 : vec4<f32>;
        v_180 = vec4<f32>();
        var v_181 : i32;
        v_181 = 0i;
        loop {
          var v_182 : vec4<f32>;
          let v_183 = v_181;
          let v_184 = v_180;
          if ((v_183 < 4i)) {
            let v_185 = WaterFsUniforms.radialOrigin[v_183];
            let v_186 = v_185.w;
            if ((v_186 <= 0.0f)) {
              v_182 = v_184;
              continue;
            }
            let v_187 = (v_9 - v_185.xy);
            let v_188 = length(v_187);
            let v_189 = v_185.z;
            let v_190 = (v_188 - v_189);
            let v_191 = (v_190 * 0.5f);
            if ((abs(v_191) >= 1.0f)) {
              v_182 = v_184;
              continue;
            }
            let v_192 = (1.0f - (0.25f * (v_190 * v_190)));
            let v_193 = (1.0f - (v_189 / WaterFsUniforms.radialMotion[v_183].y));
            var v_194 : vec2<f32>;
            if ((v_188 > 0.00000999999974737875f)) {
              v_194 = ((v_187 * (((((-2.0f * v_186) * v_193) * v_193) * v_191) * v_192)) / vec2<f32>(v_188, v_188));
            } else {
              v_194 = vec2<f32>();
            }
            let v_195 = v_194;
            v_182 = (v_184 + vec4<f32>(((((v_186 * v_193) * v_193) * v_192) * v_192), v_195.x, v_195.y, 0.0f));
            continue;
          } else {
            v_179 = v_184;
            break;
          }

          continuing {
            v_180 = v_182;
            v_181 = (v_183 + 1i);
          }
        }
      }
      let v_196 = v_179;
      let v_197 = v_151.x;
      let v_198 = v_113.x;
      let v_199 = (v_197 * v_198);
      let v_200 = v_113.yz;
      let v_201 = ((v_151.yz * v_198) + (v_200 * v_197));
      let v_202 = v_201.x;
      let v_203 = v_201.y;
      let v_204 = v_178.x;
      let v_205 = (v_204 * v_198);
      let v_206 = ((v_178.yz * v_198) + (v_200 * v_204));
      let v_207 = v_206.x;
      let v_208 = v_206.y;
      let v_209 = v_196.x;
      let v_210 = (v_209 * v_198);
      let v_211 = ((v_196.yz * v_198) + (v_200 * v_209));
      let v_212 = v_211.x;
      let v_213 = v_211.y;
      let v_214 = WaterFsUniforms.flagsA.z;
      let v_215 = (v_13 != 0i);
      var v_216 : vec3<f32>;
      var v_217 : vec3<f32>;
      var v_218 : f32;
      var v_219 : f32;
      var v_220 : vec3<f32>;
      if (v_215) {
        var v_221 : vec3<f32>;
        switch(0u) {
          default: {
            if (v_36) {
              var v_222 : vec2<f32>;
              var v_223 : vec2<f32>;
              var v_224 : vec2<f32>;
              if (v_16) {
                let v_225 = clamp(((v_9 - WaterFsUniforms.coastRect.xy) * v_15), vec2<f32>(), vec2<f32>(46.99900054931640625f));
                let v_226 = vec2<u32>(v_225);
                let v_227 = fract(v_225);
                let v_228 = ((v_226.y * 48u) + v_226.x);
                let v_229 = (WaterFsUniforms.coastNodes[(v_228 / 8u)][((v_228 / 2u) % 4u)] >> ((16u * (v_228 % 2u)) & 31u));
                let v_230 = (vec2<f32>(f32((v_229 & 255u)), f32(((v_229 >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                let v_231 = (v_226 + vec2<u32>(1u, 0u));
                let v_232 = ((v_231.y * 48u) + v_231.x);
                let v_233 = (WaterFsUniforms.coastNodes[(v_232 / 8u)][((v_232 / 2u) % 4u)] >> ((16u * (v_232 % 2u)) & 31u));
                let v_234 = (vec2<f32>(f32((v_233 & 255u)), f32(((v_233 >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                let v_235 = (v_226 + vec2<u32>(0u, 1u));
                let v_236 = ((v_235.y * 48u) + v_235.x);
                let v_237 = (WaterFsUniforms.coastNodes[(v_236 / 8u)][((v_236 / 2u) % 4u)] >> ((16u * (v_236 % 2u)) & 31u));
                let v_238 = (vec2<f32>(f32((v_237 & 255u)), f32(((v_237 >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                let v_239 = (v_226 + vec2<u32>(1u));
                let v_240 = ((v_239.y * 48u) + v_239.x);
                let v_241 = (WaterFsUniforms.coastNodes[(v_240 / 8u)][((v_240 / 2u) % 4u)] >> ((16u * (v_240 % 2u)) & 31u));
                let v_242 = (vec2<f32>(f32((v_241 & 255u)), f32(((v_241 >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                let v_243 = v_227.x;
                let v_244 = vec2<f32>(v_243, v_243);
                let v_245 = v_227.y;
                let v_246 = vec2<f32>(v_245, v_245);
                let v_247 = mix(mix(v_230, v_234, v_244), mix(v_238, v_242, v_244), v_246);
                let v_248 = (mix((v_234 - v_230), (v_242 - v_238), v_246) * v_15);
                v_222 = (mix((v_238 - v_230), (v_242 - v_234), v_244) * v_15);
                v_223 = v_248;
                v_224 = v_247;
              } else {
                v_222 = vec2<f32>();
                v_223 = vec2<f32>();
                v_224 = vec2<f32>(1.0f, 0.0f);
              }
              let v_249 = v_224;
              let v_250 = v_223;
              let v_251 = v_222;
              let v_252 = normalize(WaterFsUniforms.waveParameters[0i].xy);
              var v_253 : vec3<f32>;
              {
                var v_254 : vec3<f32>;
                v_254 = vec3<f32>();
                var v_255 : i32;
                v_255 = 0i;
                loop {
                  let v_256 = v_255;
                  let v_257 = v_254;
                  if ((v_256 < 10i)) {
                    continue;
                  } else {
                    v_253 = v_257;
                    break;
                  }

                  continuing {
                    let v_258 = WaterFsUniforms.waveParameters[v_256];
                    let v_259 = v_258.xy;
                    let v_260 = (dot(v_259, (v_9 + (v_252 * v_249.y))) - v_258.w);
                    let v_261 = sin(v_260);
                    let v_262 = v_258.z;
                    let v_263 = (length(v_259) * v_262);
                    let v_264 = (v_259 * ((v_262 * cos(v_260)) * (1.0f + ((2.0f * v_263) * v_261))));
                    v_254 = (v_257 + vec3<f32>((v_262 * (v_261 + (v_263 * ((v_261 * v_261) - 0.5f)))), v_264.x, v_264.y));
                    v_255 = (v_256 + 1i);
                  }
                }
              }
              let v_265 = v_253;
              let v_266 = v_265.yz;
              let v_267 = v_249.x;
              let v_268 = v_265.x;
              var v_269 : vec3<f32> = vec3<f32>(v_265.x, (((((v_266 + (vec2<f32>(v_250.y, v_251.y) * dot(v_266, v_252)))).xy * v_267) + (vec2<f32>(v_250.x, v_251.x) * v_268))).xy);
              v_269.x = (v_268 * v_267);
              v_221 = v_269;
              break;
            }
            var v_270 : vec3<f32>;
            {
              var v_271 : vec3<f32>;
              v_271 = vec3<f32>();
              var v_272 : i32;
              v_272 = 0i;
              loop {
                var v_273 : vec3<f32>;
                let v_274 = v_272;
                let v_275 = v_271;
                if ((v_274 < 3i)) {
                  let v_276 = WaterFsUniforms.waveParameters[v_274];
                  var v_277 : f32;
                  if ((v_214 != 0i)) {
                    v_277 = (1.0f - smoothstep(0.64999997615814208984f, 2.5f, (length(v_276.xy) * v_10)));
                  } else {
                    v_277 = 1.0f;
                  }
                  let v_278 = v_277;
                  let v_279 = v_276.xy;
                  let v_280 = (dot(v_279, v_9) - v_276.w);
                  let v_281 = v_276.z;
                  let v_282 = (v_279 * ((v_281 * cos(v_280)) * v_278));
                  v_273 = (v_275 + vec3<f32>((v_281 * sin(v_280)), v_282.x, v_282.y));
                  continue;
                } else {
                  v_270 = v_275;
                  break;
                }

                continuing {
                  v_271 = v_273;
                  v_272 = (v_274 + 1i);
                }
              }
            }
            v_221 = v_270;
          }
        }
        let v_283 = v_221;
        var v_284 : f32;
        if (v_36) {
          let v_285 = normalize(WaterFsUniforms.waveParameters[0i].xy);
          let v_286 = dot(v_283.yz, v_285);
          let v_287 = vec2<f32>(dot(v_9, v_285), dot(v_9, vec2<f32>(-(v_285.y), v_285.x)));
          let v_288 = (v_287 * vec2<f32>(0.69999998807907104492f, 0.37000000476837158203f));
          let v_289 = floor(v_288);
          let v_290 = fract(v_288);
          let v_291 = ((v_290 * v_290) * (vec2<f32>(3.0f) - (v_290 * 2.0f)));
          let v_292 = v_291.x;
          let v_293 = mix(mix(fract((sin(dot(v_289, vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_289 + vec2<f32>(1.0f, 0.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_292), mix(fract((sin(dot((v_289 + vec2<f32>(0.0f, 1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_289 + vec2<f32>(1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_292), v_291.y);
          let v_294 = (v_287 * vec2<f32>(3.09999990463256835938f, 1.79999995231628417969f));
          let v_295 = floor(v_294);
          let v_296 = fract(v_294);
          let v_297 = ((v_296 * v_296) * (vec2<f32>(3.0f) - (v_296 * 2.0f)));
          let v_298 = v_297.x;
          let v_299 = mix(mix(fract((sin(dot(v_295, vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_295 + vec2<f32>(1.0f, 0.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_298), mix(fract((sin(dot((v_295 + vec2<f32>(0.0f, 1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_295 + vec2<f32>(1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_298), v_297.y);
          let v_300 = smoothstep(0.17000000178813934326f, 0.38999998569488525391f, ((0.18000000715255737305f * (v_293 - 0.5f)) - v_286));
          let v_301 = smoothstep(0.30000001192092895508f, 0.77999997138977050781f, ((0.55000001192092895508f * v_293) + (0.44999998807907104492f * v_299)));
          v_284 = (((smoothstep(0.60000002384185791016f, 1.70000004768371582031f, v_283.x) * v_300) * v_301) * (1.0f - smoothstep(WaterFsUniforms.wavePatch.z, WaterFsUniforms.wavePatch.w, v_12)));
        } else {
          v_284 = 0.0f;
        }
        let v_302 = v_284;
        let v_303 = WaterFsUniforms.cameraPosition_crossingTime.w;
        var v_304 : vec3<f32>;
        switch(0u) {
          default: {
            let v_305 = (v_9 - WaterFsUniforms.wakeOffset_presScale_histGain.xy);
            let v_306 = (24.0f - v_305.x);
            let v_307 = (v_306 * 0.25f);
            let v_308 = (v_303 - v_307);
            let v_309 = WaterFsUniforms.detailPhase_wakeAmp_surfScale.z;
            var v_310 : bool;
            if (!((v_309 == 0.0f))) {
              v_310 = (v_307 <= 0.0f);
            } else {
              v_310 = true;
            }
            var v_311 : bool;
            if (!(v_310)) {
              v_311 = (v_307 >= 12.0f);
            } else {
              v_311 = true;
            }
            var v_312 : bool;
            if (!(v_311)) {
              v_312 = (v_308 <= 0.0f);
            } else {
              v_312 = true;
            }
            var v_313 : bool;
            if (!(v_312)) {
              v_313 = (v_308 >= 12.0f);
            } else {
              v_313 = true;
            }
            if (v_313) {
              v_304 = vec3<f32>();
              break;
            }
            let v_314 = (v_305.y + 8.0f);
            let v_315 = sqrt(((v_314 * v_314) + 0.25f));
            let v_316 = (v_315 - (2.40000009536743164062f * v_308));
            if ((abs(v_316) >= 5.0f)) {
              v_304 = vec3<f32>();
              break;
            }
            let v_317 = (1.0f - ((v_316 * v_316) * 0.03999999910593032837f));
            let v_318 = (1.04719758033752441406f * v_316);
            let v_319 = sin(v_318);
            let v_320 = (((v_319 * v_317) * v_317) * v_317);
            let v_321 = (v_317 * (v_317 * (((1.04719758033752441406f * cos(v_318)) * v_317) - (((v_319 * 6.0f) * v_316) * 0.03999999910593032837f))));
            let v_322 = sin((v_306 * 0.06544984877109527588f));
            let v_323 = sin((v_308 * 0.26179939508438110352f));
            let v_324 = (v_322 * v_322);
            let v_325 = (v_323 * v_323);
            let v_326 = (0.26179939508438110352f * sin((v_306 * 0.13089969754219055176f)));
            let v_327 = (v_324 * v_325);
            let v_328 = (v_327 * v_321);
            v_304 = (vec3<f32>((v_327 * v_320), (((((v_326 * v_325) - (v_324 * (0.26179939508438110352f * sin((v_308 * 0.52359879016876220703f))))) * v_320) + (v_328 * 2.40000009536743164062f)) * -0.25f), ((v_328 * v_314) / v_315)) * v_309);
          }
        }
        let v_329 = v_304;
        var v_330 : f32;
        var v_331 : vec3<f32>;
        var v_332 : i32;
        switch(0u) {
          default: {
            let v_333 = WaterFsUniforms.flagsD.x;
            if ((v_333 != 0i)) {
              var v_334 : f32;
              var v_335 : vec3<f32>;
              switch(0u) {
                default: {
                  let v_336 = textureDimensions(objectWakeData, 0i);
                  let v_337 = vec2<f32>(f32(v_336.x), f32(v_336.y));
                  if ((WaterFsUniforms.flagsD.w != 0i)) {
                    let v_338 = ((v_9 - WaterFsUniforms.stampRect.xy) * WaterFsUniforms.stampRect.z);
                    let v_339 = v_338.x;
                    let v_340 = WaterFsUniforms.stampRect.w;
                    var v_341 : bool;
                    if ((v_339 >= v_340)) {
                      v_341 = (v_338.y >= v_340);
                    } else {
                      v_341 = false;
                    }
                    var v_342 : bool;
                    if (v_341) {
                      v_342 = (v_339 <= (1.0f - v_340));
                    } else {
                      v_342 = false;
                    }
                    var v_343 : bool;
                    if (v_342) {
                      v_343 = (v_338.y <= (1.0f - v_340));
                    } else {
                      v_343 = false;
                    }
                    if (v_343) {
                      let v_344 = textureSampleLevel(stampField, stampFieldSmp, v_338, 0.0f);
                      v_334 = v_344.w;
                      v_335 = v_344.xyz;
                      break;
                    }
                    let v_345 = WaterFsUniforms.flagsE.x;
                    var v_346 : f32;
                    var v_347 : vec3<f32>;
                    {
                      var v_348 : vec3<f32>;
                      v_348 = vec3<f32>();
                      var v_349 : f32;
                      v_349 = 0.0f;
                      var v_350 : i32;
                      v_350 = 0i;
                      loop {
                        var v_351 : vec3<f32>;
                        var v_352 : f32;
                        let v_353 = v_350;
                        let v_354 = v_349;
                        let v_355 = v_348;
                        if ((v_353 < 256i)) {
                          if ((v_353 >= v_345)) {
                            v_346 = v_354;
                            v_347 = v_355;
                            break;
                          }
                          let v_356 = i32((textureSampleLevel(objectWakeData, objectWakeSmp, ((vec2<f32>(f32(v_353), 2.0f) + vec2<f32>(0.5f)) / v_337), 0.0f).x + 0.5f));
                          let v_357 = f32(v_356);
                          let v_358 = textureSampleLevel(objectWakeData, objectWakeSmp, ((vec2<f32>(v_357, 0.0f) + vec2<f32>(0.5f)) / v_337), 0.0f);
                          let v_359 = textureSampleLevel(objectWakeData, objectWakeSmp, ((vec2<f32>(v_357, 1.0f) + vec2<f32>(0.5f)) / v_337), 0.0f);
                          var v_360 : bool;
                          if ((v_356 >= WaterFsUniforms.flagsD.z)) {
                            v_360 = (WaterFsUniforms.objectLives_reflTexel.y > 0.0f);
                          } else {
                            v_360 = false;
                          }
                          var v_361 : f32;
                          if (v_360) {
                            v_361 = WaterFsUniforms.objectLives_reflTexel.y;
                          } else {
                            v_361 = WaterFsUniforms.objectLives_reflTexel.x;
                          }
                          let v_362 = v_361;
                          var v_363 : f32;
                          var v_364 : vec3<f32>;
                          switch(0u) {
                            default: {
                              let v_365 = (v_9 - v_358.xy);
                              let v_366 = v_358.zw;
                              let v_367 = dot(v_365, v_366);
                              let v_368 = v_359.x;
                              if ((abs(v_367) >= v_368)) {
                                v_363 = v_354;
                                v_364 = vec3<f32>();
                                break;
                              }
                              let v_369 = vec2<f32>(-(v_358.w), v_358.z);
                              let v_370 = dot(v_365, v_369);
                              let v_371 = sqrt(((v_370 * v_370) + 0.25f));
                              let v_372 = v_359.y;
                              let v_373 = v_359.w;
                              let v_374 = (v_372 - (v_367 * v_373));
                              let v_375 = ((v_371 - 0.89999997615814208984f) - (2.40000009536743164062f * v_374));
                              var v_376 : bool;
                              if (!((v_375 <= -7.0f))) {
                                v_376 = (v_375 >= 2.0f);
                              } else {
                                v_376 = true;
                              }
                              if (v_376) {
                                v_363 = v_354;
                                v_364 = vec3<f32>();
                                break;
                              }
                              let v_377 = (0.25f + (0.25f * step(0.0f, v_375)));
                              let v_378 = (v_375 * v_375);
                              let v_379 = max(0.0f, (1.0f - ((v_378 * v_377) * v_377)));
                              let v_380 = (v_375 + 4.5f);
                              let v_381 = max(0.0f, (1.0f - ((v_380 * v_380) * 0.15999999642372131348f)));
                              let v_382 = (((v_379 * v_379) * v_379) - (((0.28000000119209289551f * v_381) * v_381) * v_381));
                              let v_383 = clamp((v_374 * 1.53846156597137451172f), 0.0f, 1.0f);
                              let v_384 = (0.25f * v_362);
                              let v_385 = clamp(((v_374 - ((0.75f * v_362) - (v_368 * v_373))) / v_384), 0.0f, 1.0f);
                              let v_386 = ((v_383 * v_383) * (3.0f - (2.0f * v_383)));
                              let v_387 = (1.0f - ((v_385 * v_385) * (3.0f - (2.0f * v_385))));
                              let v_388 = smoothstep(0.0f, 0.30000001192092895508f, v_372);
                              let v_389 = ((v_388 * v_386) * v_387);
                              let v_390 = (1.57079637050628662109f * (v_367 / v_368));
                              let v_391 = cos(v_390);
                              let v_392 = (v_391 * v_391);
                              let v_393 = ((((v_366 * ((((-3.14159274101257324219f / v_368) * v_391) * sin(v_390)) * v_382)) + (((v_369 * (v_370 / v_371)) + (v_366 * (2.40000009536743164062f * v_373))) * (v_392 * ((((((-6.0f * v_375) * v_377) * v_377) * v_379) * v_379) + (((v_380 * 0.26879999041557312012f) * v_381) * v_381))))) * v_389) - (v_366 * (((v_373 * v_392) * v_382) * (v_388 * (((((6.0f * v_383) * (1.0f - v_383)) * 1.53846156597137451172f) * v_387) - ((((v_386 * 6.0f) * v_385) * (1.0f - v_385)) / v_384))))));
                              let v_394 = max(0.0f, (1.0f - (v_378 * 4.93827152252197265625f)));
                              let v_395 = ((0.55000001192092895508f + (0.22499999403953552246f * sin(((2.29999995231628417969f * v_367) + (3.0f * v_374))))) + (0.22499999403953552246f * sin(((5.09999990463256835938f * v_367) - (4.19999980926513671875f * v_374)))));
                              let v_396 = v_359.z;
                              v_363 = (v_354 + ((((((clamp((v_396 * 0.55555558204650878906f), 0.0f, 1.0f) * v_392) * v_389) * v_394) * v_394) * v_394) * v_395));
                              v_364 = (vec3<f32>(((v_389 * v_392) * v_382), v_393.x, v_393.y) * v_396);
                            }
                          }
                          let v_397 = v_364;
                          let v_398 = v_363;
                          v_351 = (v_355 + v_397);
                          v_352 = v_398;
                          continue;
                        } else {
                          v_346 = v_354;
                          v_347 = v_355;
                          break;
                        }

                        continuing {
                          let v_399 = v_352;
                          v_348 = v_351;
                          v_349 = v_399;
                          v_350 = (v_353 + 1i);
                        }
                      }
                    }
                    let v_400 = v_347;
                    v_334 = v_346;
                    v_335 = v_400;
                    break;
                  }
                  let v_401 = WaterFsUniforms.flagsD.y;
                  var v_402 : f32;
                  var v_403 : vec3<f32>;
                  {
                    var v_404 : vec3<f32>;
                    v_404 = vec3<f32>();
                    var v_405 : f32;
                    v_405 = 0.0f;
                    var v_406 : i32;
                    v_406 = 0i;
                    loop {
                      var v_407 : vec3<f32>;
                      var v_408 : f32;
                      let v_409 = v_406;
                      let v_410 = v_405;
                      let v_411 = v_404;
                      if ((v_409 < 256i)) {
                        if ((v_409 >= v_401)) {
                          v_402 = v_410;
                          v_403 = v_411;
                          break;
                        }
                        let v_412 = f32(v_409);
                        let v_413 = textureSampleLevel(objectWakeData, objectWakeSmp, ((vec2<f32>(v_412, 0.0f) + vec2<f32>(0.5f)) / v_337), 0.0f);
                        let v_414 = textureSampleLevel(objectWakeData, objectWakeSmp, ((vec2<f32>(v_412, 1.0f) + vec2<f32>(0.5f)) / v_337), 0.0f);
                        var v_415 : bool;
                        if ((v_409 >= WaterFsUniforms.flagsD.z)) {
                          v_415 = (WaterFsUniforms.objectLives_reflTexel.y > 0.0f);
                        } else {
                          v_415 = false;
                        }
                        var v_416 : f32;
                        if (v_415) {
                          v_416 = WaterFsUniforms.objectLives_reflTexel.y;
                        } else {
                          v_416 = WaterFsUniforms.objectLives_reflTexel.x;
                        }
                        let v_417 = v_416;
                        var v_418 : f32;
                        var v_419 : vec3<f32>;
                        switch(0u) {
                          default: {
                            let v_420 = (v_9 - v_413.xy);
                            let v_421 = v_413.zw;
                            let v_422 = dot(v_420, v_421);
                            let v_423 = v_414.x;
                            if ((abs(v_422) >= v_423)) {
                              v_418 = v_410;
                              v_419 = vec3<f32>();
                              break;
                            }
                            let v_424 = vec2<f32>(-(v_413.w), v_413.z);
                            let v_425 = dot(v_420, v_424);
                            let v_426 = sqrt(((v_425 * v_425) + 0.25f));
                            let v_427 = v_414.y;
                            let v_428 = v_414.w;
                            let v_429 = (v_427 - (v_422 * v_428));
                            let v_430 = ((v_426 - 0.89999997615814208984f) - (2.40000009536743164062f * v_429));
                            var v_431 : bool;
                            if (!((v_430 <= -7.0f))) {
                              v_431 = (v_430 >= 2.0f);
                            } else {
                              v_431 = true;
                            }
                            if (v_431) {
                              v_418 = v_410;
                              v_419 = vec3<f32>();
                              break;
                            }
                            let v_432 = (0.25f + (0.25f * step(0.0f, v_430)));
                            let v_433 = (v_430 * v_430);
                            let v_434 = max(0.0f, (1.0f - ((v_433 * v_432) * v_432)));
                            let v_435 = (v_430 + 4.5f);
                            let v_436 = max(0.0f, (1.0f - ((v_435 * v_435) * 0.15999999642372131348f)));
                            let v_437 = (((v_434 * v_434) * v_434) - (((0.28000000119209289551f * v_436) * v_436) * v_436));
                            let v_438 = clamp((v_429 * 1.53846156597137451172f), 0.0f, 1.0f);
                            let v_439 = (0.25f * v_417);
                            let v_440 = clamp(((v_429 - ((0.75f * v_417) - (v_423 * v_428))) / v_439), 0.0f, 1.0f);
                            let v_441 = ((v_438 * v_438) * (3.0f - (2.0f * v_438)));
                            let v_442 = (1.0f - ((v_440 * v_440) * (3.0f - (2.0f * v_440))));
                            let v_443 = smoothstep(0.0f, 0.30000001192092895508f, v_427);
                            let v_444 = ((v_443 * v_441) * v_442);
                            let v_445 = (1.57079637050628662109f * (v_422 / v_423));
                            let v_446 = cos(v_445);
                            let v_447 = (v_446 * v_446);
                            let v_448 = ((((v_421 * ((((-3.14159274101257324219f / v_423) * v_446) * sin(v_445)) * v_437)) + (((v_424 * (v_425 / v_426)) + (v_421 * (2.40000009536743164062f * v_428))) * (v_447 * ((((((-6.0f * v_430) * v_432) * v_432) * v_434) * v_434) + (((v_435 * 0.26879999041557312012f) * v_436) * v_436))))) * v_444) - (v_421 * (((v_428 * v_447) * v_437) * (v_443 * (((((6.0f * v_438) * (1.0f - v_438)) * 1.53846156597137451172f) * v_442) - ((((v_441 * 6.0f) * v_440) * (1.0f - v_440)) / v_439))))));
                            let v_449 = max(0.0f, (1.0f - (v_433 * 4.93827152252197265625f)));
                            let v_450 = ((0.55000001192092895508f + (0.22499999403953552246f * sin(((2.29999995231628417969f * v_422) + (3.0f * v_429))))) + (0.22499999403953552246f * sin(((5.09999990463256835938f * v_422) - (4.19999980926513671875f * v_429)))));
                            let v_451 = v_414.z;
                            v_418 = (v_410 + ((((((clamp((v_451 * 0.55555558204650878906f), 0.0f, 1.0f) * v_447) * v_444) * v_449) * v_449) * v_449) * v_450));
                            v_419 = (vec3<f32>(((v_444 * v_447) * v_437), v_448.x, v_448.y) * v_451);
                          }
                        }
                        let v_452 = v_419;
                        let v_453 = v_418;
                        v_407 = (v_411 + v_452);
                        v_408 = v_453;
                        continue;
                      } else {
                        v_402 = v_410;
                        v_403 = v_411;
                        break;
                      }

                      continuing {
                        let v_454 = v_408;
                        v_404 = v_407;
                        v_405 = v_454;
                        v_406 = (v_409 + 1i);
                      }
                    }
                  }
                  let v_455 = v_403;
                  v_334 = v_402;
                  v_335 = v_455;
                }
              }
              let v_456 = v_335;
              v_330 = v_334;
              v_331 = v_456;
              v_332 = v_333;
              break;
            }
            let v_457 = min(WaterFsUniforms.flagsD.y, 64i);
            var v_458 : f32;
            var v_459 : f32;
            var v_460 : vec2<f32>;
            var v_461 : vec2<f32>;
            {
              var v_462 : f32;
              v_462 = 0.0f;
              var v_463 : vec2<f32>;
              v_463 = vec2<f32>();
              var v_464 : vec2<f32>;
              v_464 = vec2<f32>();
              var v_465 : f32;
              v_465 = 0.0f;
              var v_466 : i32;
              v_466 = 0i;
              loop {
                var v_467 : f32;
                var v_468 : vec2<f32>;
                var v_469 : vec2<f32>;
                var v_470 : f32;
                let v_471 = v_466;
                let v_472 = v_465;
                let v_473 = v_464;
                let v_474 = v_463;
                let v_475 = v_462;
                if ((v_471 < v_457)) {
                  let v_476 = WaterFsLegacyWakes.playerWakeOrigins[v_471];
                  let v_477 = WaterFsLegacyWakes.playerWakeParameters[v_471];
                  let v_478 = (v_9 - v_476.xy);
                  let v_479 = v_476.zw;
                  let v_480 = vec2<f32>(-(v_476.w), v_476.z);
                  let v_481 = dot(v_478, v_479);
                  let v_482 = v_477.x;
                  if ((abs(v_481) >= v_482)) {
                    v_467 = v_475;
                    v_468 = v_474;
                    v_469 = v_473;
                    v_470 = v_472;
                    continue;
                  }
                  let v_483 = v_477.w;
                  let v_484 = (v_477.y - (v_481 * v_483));
                  var v_485 : bool;
                  if (!((v_484 <= 0.40000000596046447754f))) {
                    v_485 = (v_484 >= 20.0f);
                  } else {
                    v_485 = true;
                  }
                  if (v_485) {
                    v_467 = v_475;
                    v_468 = v_474;
                    v_469 = v_473;
                    v_470 = v_472;
                    continue;
                  }
                  let v_486 = dot(v_478, v_480);
                  let v_487 = sqrt(((v_486 * v_486) + 0.25f));
                  let v_488 = ((v_487 - 0.89999997615814208984f) - (1.60000002384185791016f * v_484));
                  if ((abs(v_488) >= 4.5f)) {
                    v_467 = v_475;
                    v_468 = v_474;
                    v_469 = v_473;
                    v_470 = v_472;
                    continue;
                  }
                  let v_489 = (v_482 * v_482);
                  let v_490 = (1.0f - ((v_481 * v_481) / v_489));
                  let v_491 = (1.0f - ((v_488 * v_488) * 0.04938271641731262207f));
                  let v_492 = ((v_490 * v_490) * v_490);
                  let v_493 = ((v_491 * v_491) * v_491);
                  let v_494 = (-(v_479) * v_483);
                  let v_495 = ((v_480 * (v_486 / v_487)) - (v_494 * 1.60000002384185791016f));
                  let v_496 = (v_492 * v_493);
                  let v_497 = ((v_479 * (((((-6.0f * v_481) / v_489) * v_490) * v_490) * v_493)) + (v_495 * (v_492 * (((v_488 * -0.29629629850387573242f) * v_491) * v_491))));
                  let v_498 = clamp((v_484 - 0.40000000596046447754f), 0.0f, 1.0f);
                  let v_499 = clamp(((v_484 - 14.0f) * 0.16666667163372039795f), 0.0f, 1.0f);
                  let v_500 = ((v_498 * v_498) * (3.0f - (2.0f * v_498)));
                  let v_501 = (1.0f - ((v_499 * v_499) * (3.0f - (2.0f * v_499))));
                  let v_502 = (v_500 * v_501);
                  let v_503 = (1.04719758033752441406f * (v_488 - (1.39999997615814208984f * v_484)));
                  let v_504 = sin(v_503);
                  let v_505 = v_477.z;
                  let v_506 = ((v_505 * v_502) * v_504);
                  let v_507 = (v_473 + ((v_497 * v_506) + ((((v_494 * (((((6.0f * v_498) * (1.0f - v_498)) * v_501) - ((v_500 * v_499) * (1.0f - v_499))) * v_504)) + ((v_495 - (v_494 * 1.39999997615814208984f)) * (v_502 * (1.04719758033752441406f * cos(v_503))))) * v_505) * v_496)));
                  v_467 = (v_475 + (v_496 * v_506));
                  v_468 = (v_474 + v_497);
                  v_469 = v_507;
                  v_470 = (v_472 + v_496);
                  continue;
                } else {
                  v_458 = v_472;
                  v_459 = v_475;
                  v_460 = v_474;
                  v_461 = v_473;
                  break;
                }

                continuing {
                  let v_508 = v_470;
                  let v_509 = v_469;
                  let v_510 = v_468;
                  v_462 = v_467;
                  v_463 = v_510;
                  v_464 = v_509;
                  v_465 = v_508;
                  v_466 = (v_471 + 1i);
                }
              }
            }
            let v_511 = v_461;
            let v_512 = v_460;
            let v_513 = v_459;
            let v_514 = v_458;
            let v_515 = (1.0f + (v_514 * v_514));
            let v_516 = sqrt(v_515);
            let v_517 = (v_511 - (v_512 * ((v_513 * v_514) / v_515)));
            v_330 = 0.0f;
            v_331 = (vec3<f32>(v_513, v_517.x, v_517.y) / vec3<f32>(v_516, v_516, v_516));
            v_332 = v_333;
          }
        }
        let v_518 = v_332;
        let v_519 = v_331;
        let v_520 = (v_329 + v_519);
        let v_521 = v_520.x;
        let v_522 = ((v_520.yz * v_198) + (v_200 * v_521));
        let v_523 = (v_330 * v_198);
        let v_524 = (((vec3<f32>((v_521 * v_198), v_522.x, v_522.y) + vec3<f32>(v_199, v_202, v_203)) + vec3<f32>(v_205, v_207, v_208)) + vec3<f32>(v_210, v_212, v_213));
        let v_525 = (v_283.yz + v_524.yz);
        var v_526 : vec2<f32>;
        if ((v_14 != 0i)) {
          let v_527 = WaterFsUniforms.wavePatch.w;
          let v_528 = WaterFsUniforms.wavePatch.z;
          let v_529 = (v_527 - v_528);
          let v_530 = clamp(((v_12 - v_528) / v_529), 0.0f, 1.0f);
          let v_531 = max(v_12, 0.00100000004749745131f);
          v_526 = ((v_525 * (1.0f - ((v_530 * v_530) * (3.0f - (2.0f * v_530))))) + (((v_11 * (((-6.0f * v_530) * (1.0f - v_530)) / v_529)) / vec2<f32>(v_531, v_531)) * (v_283.x + v_524.x)));
        } else {
          v_526 = v_525;
        }
        let v_532 = v_526;
        var v_533 : bool;
        if ((v_214 != 0i)) {
          v_533 = (v_518 == 0i);
        } else {
          v_533 = false;
        }
        var v_534 : vec2<f32>;
        if (v_533) {
          v_534 = (v_532 * mix(0.55000001192092895508f, 1.0f, v_62));
        } else {
          v_534 = v_532;
        }
        let v_535 = v_534;
        let v_536 = normalize(vec3<f32>(-(v_535.x), 1.0f, -(v_535.y)));
        let v_537 = (v_44 * (vec3<f32>(0.77999997138977050781f, 0.93999999761581420898f, 1.0f) * (0.94999998807907104492f + (0.34999999403953552246f * dot(v_536.xz, vec2<f32>(0.69999998807907104492f))))));
        v_216 = v_524;
        v_217 = v_536;
        v_218 = v_302;
        v_219 = v_523;
        v_220 = v_537;
      } else {
        v_216 = vec3<f32>();
        v_217 = v_45;
        v_218 = 0.0f;
        v_219 = 0.0f;
        v_220 = (v_44 * vec3<f32>(0.72000002861022949219f, 0.89999997615814208984f, 1.0f));
      }
      let v_538 = v_220;
      let v_539 = v_219;
      let v_540 = v_218;
      let v_541 = v_217;
      let v_542 = v_216;
      let v_543 = (v_214 != 0i);
      var v_544 : vec3<f32>;
      var v_545 : vec3<f32>;
      if (v_543) {
        var v_546 : vec2<f32>;
        var v_547 : vec2<f32>;
        if (v_36) {
          let v_548 = normalize(WaterFsUniforms.waveParameters[0i].xy);
          let v_549 = normalize((v_548 + (vec2<f32>(v_548.y, -(v_548.x)) * 0.15999999642372131348f)));
          v_546 = v_548;
          v_547 = v_549;
        } else {
          v_546 = vec2<f32>(-0.60000002384185791016f, -0.80000001192092895508f);
          v_547 = vec2<f32>(0.80000001192092895508f, -0.60000002384185791016f);
        }
        let v_550 = v_547;
        let v_551 = v_546;
        let v_552 = ((dot(v_551, v_9) * 1.64999997615814208984f) - WaterFsUniforms.detailPhase_wakeAmp_surfScale.x);
        let v_553 = ((dot(v_550, v_9) * 3.70000004768371582031f) - WaterFsUniforms.detailPhase_wakeAmp_surfScale.y);
        let v_554 = (v_541.xz + (((((v_551 * cos(v_552)) * (1.0f - smoothstep(0.64999997615814208984f, 2.5f, (1.64999997615814208984f * v_10)))) + (((v_550 * cos(v_553)) * 0.44999998807907104492f) * (1.0f - smoothstep(0.64999997615814208984f, 2.5f, (3.70000004768371582031f * v_10))))) * mix(0.00400000018998980522f, 0.03500000014901161194f, v_62)) * (1.0f + (1.20000004768371582031f * v_81))));
        let v_555 = normalize(vec3<f32>(v_554.x, v_541.y, v_554.y));
        let v_556 = (v_538 * mix(vec3<f32>(0.97000002861022949219f, 1.00999999046325683594f, 1.0f), vec3<f32>(1.03999996185302734375f, 1.07000005245208740234f, 0.98000001907348632812f), vec3<f32>(v_62, v_62, v_62)));
        let v_557 = ((1.0f - smoothstep(0.80000001192092895508f, 2.0f, v_56.y)) * v_57);
        let v_558 = ((1.0f - smoothstep(0.5f, 4.0f, v_56.x)) * v_57);
        let v_559 = (0.34999999403953552246f * v_557);
        let v_560 = ((mix(v_556, ((v_556 * vec3<f32>(1.05999994277954101562f, 1.10000002384185791016f, 1.0f)) + vec3<f32>(0.01999999955296516418f, 0.02999999932944774628f, 0.00999999977648258209f)), vec3<f32>(v_559, v_559, v_559)) * (1.0f + (0.05999999865889549255f * v_558))) * (1.0f - (0.14000000059604644775f * v_81)));
        v_544 = v_555;
        v_545 = v_560;
      } else {
        v_544 = v_541;
        v_545 = v_538;
      }
      let v_561 = v_545;
      let v_562 = v_544;
      var v_563 : f32;
      var v_564 : vec2<f32>;
      var v_565 : i32;
      switch(0u) {
        default: {
          let v_566 = WaterFsUniforms.flagsE.y;
          if ((v_566 == 0i)) {
            v_563 = 0.0f;
            v_564 = vec2<f32>();
            v_565 = v_566;
            break;
          }
          let v_567 = (v_9 - WaterFsUniforms.historyRect.xy);
          let v_568 = WaterFsUniforms.historyRect.z;
          let v_569 = (v_567 * v_568);
          let v_570 = (min(v_569, (vec2<f32>(1.0f) - v_569)) * (1.0f / v_568));
          let v_571 = smoothstep(0.0f, WaterFsUniforms.historyRect.w, min(v_570.x, v_570.y));
          if ((v_571 <= 0.0f)) {
            v_563 = 0.0f;
            v_564 = vec2<f32>();
            v_565 = v_566;
            break;
          }
          let v_572 = max(f32(textureDimensions(historyField, 0i).x), 1.0f);
          let v_573 = (1.0f / v_572);
          let v_574 = textureSampleLevel(historyField, historyFieldSmp, v_569, 0.0f);
          let v_575 = vec2<f32>(v_573, 0.0f);
          let v_576 = textureSampleLevel(historyField, historyFieldSmp, (v_569 + v_575), 0.0f).y;
          let v_577 = WaterFsUniforms.historyDecode.x;
          let v_578 = WaterFsUniforms.historyDecode.y;
          let v_579 = (textureSampleLevel(historyField, historyFieldSmp, (v_569 - v_575), 0.0f).y - v_577);
          let v_580 = vec2<f32>(0.0f, v_573);
          let v_581 = (textureSampleLevel(historyField, historyFieldSmp, (v_569 + v_580), 0.0f).y - v_577);
          let v_582 = (textureSampleLevel(historyField, historyFieldSmp, (v_569 - v_580), 0.0f).y - v_577);
          let v_583 = dot(v_9, vec2<f32>(-0.60000002384185791016f, -0.80000001192092895508f));
          let v_584 = dot(v_9, vec2<f32>(0.80000001192092895508f, -0.60000002384185791016f));
          let v_585 = ((0.25f * sin((((v_584 * 3.40000009536743164062f) + (1.60000002384185791016f * sin((v_583 * 0.44999998807907104492f)))) + (0.80000001192092895508f * sin(((v_583 * 1.29999995231628417969f) + (v_584 * 0.69999998807907104492f))))))) * (0.60000002384185791016f + (0.40000000596046447754f * sin(((v_583 * 0.89999997615814208984f) + (2.0f * sin((v_584 * 1.10000002384185791016f))))))));
          let v_586 = (v_571 * smoothstep((v_585 + 0.30000001192092895508f), (v_585 + 0.64999997615814208984f), v_574.x));
          let v_587 = (1.0f - smoothstep(0.34999999403953552246f, 0.89999997615814208984f, v_10));
          let v_588 = (2.0f / (v_572 * v_568));
          let v_589 = ((((vec2<f32>((v_578 * ((v_576 - v_577) - v_579)), (v_578 * (v_581 - v_582))) / vec2<f32>(v_588, v_588)) * WaterFsUniforms.wakeOffset_presScale_histGain.w) * v_571) * v_587);
          v_563 = v_586;
          v_564 = v_589;
          v_565 = v_566;
        }
      }
      let v_590 = v_565;
      let v_591 = v_564;
      let v_592 = v_563;
      var v_593 : f32;
      if (v_543) {
        v_593 = mix(1.25f, 0.85000002384185791016f, v_62);
      } else {
        v_593 = 1.0f;
      }
      let v_594 = (v_591 * v_593);
      var v_595 : vec3<f32>;
      var v_596 : vec3<f32>;
      if ((v_590 != 0i)) {
        let v_597 = v_562.y;
        let v_598 = normalize(vec3<f32>((v_562.x - (v_594.x * v_597)), v_597, (v_562.z - (v_594.y * v_597))));
        let v_599 = (v_561 * (1.0f + (0.34999999403953552246f * dot(v_594, vec2<f32>(0.69999998807907104492f)))));
        v_595 = v_598;
        v_596 = v_599;
      } else {
        v_595 = v_562;
        v_596 = v_561;
      }
      let v_600 = v_596;
      let v_601 = v_595;
      let v_602 = (WaterFsUniforms.flagsC.y != 0i);
      var v_603 : vec3<f32>;
      var v_604 : vec3<f32>;
      if (v_602) {
        let v_605 = max(f32(textureDimensions(nordicTile, 0i).x), 1.0f);
        let v_606 = vec2<f32>(v_605, v_605);
        let v_607 = (((v_9 * vec2<f32>(0.28000000119209289551f, 0.18000000715255737305f)) - WaterFsUniforms.shoreFoam_gustOffset.zw) / v_606);
        let v_608 = smoothstep(0.20000000298023223877f, 0.69999998807907104492f, textureSampleLevel(nordicTile, nordicTileSmp, v_607, 0.0f).z);
        var v_609 : vec2<f32>;
        var v_610 : vec2<f32>;
        var v_611 : vec2<f32>;
        var v_612 : vec2<f32>;
        if (v_36) {
          let v_613 = normalize(WaterFsUniforms.waveParameters[0i].xy);
          let v_614 = vec2<f32>(-(v_613.y), v_613.x);
          let v_615 = normalize((v_613 + (v_614 * 0.14000000059604644775f)));
          let v_616 = normalize((v_613 - (v_614 * 0.18000000715255737305f)));
          v_609 = v_613;
          v_610 = v_613;
          v_611 = v_616;
          v_612 = v_615;
        } else {
          v_609 = vec2<f32>(0.28000000119209289551f, 0.95999997854232788086f);
          v_610 = vec2<f32>(0.05999999865889549255f, 0.99800002574920654297f);
          v_611 = vec2<f32>(0.70999997854232788086f, 0.70399999618530273438f);
          v_612 = vec2<f32>(-0.81999999284744262695f, 0.57200002670288085938f);
        }
        let v_617 = v_612;
        let v_618 = v_611;
        let v_619 = v_610;
        let v_620 = v_609;
        let v_621 = WaterFsUniforms.nordicPhase.x;
        let v_622 = vec2<f32>(v_620.y, -(v_620.x));
        let v_623 = ((vec2<f32>((0.63999998569488525391f * dot(v_9, v_622)), dot(v_9, v_620)) * 4.0f) - vec2<f32>(0.0f, v_621));
        let v_624 = log2(max(1.0f, (v_10 * 4.0f)));
        let v_625 = (textureSampleLevel(nordicTile, nordicTileSmp, (v_623 / v_606), v_624).xy - vec2<f32>(0.50196081399917602539f));
        let v_626 = WaterFsUniforms.nordicPhase.y;
        let v_627 = vec2<f32>(v_617.y, -(v_617.x));
        let v_628 = ((vec2<f32>((0.63999998569488525391f * dot(v_9, v_627)), dot(v_9, v_617)) * 10.0f) - vec2<f32>(0.0f, v_626));
        let v_629 = log2(max(1.0f, (v_10 * 10.0f)));
        let v_630 = (textureSampleLevel(nordicTile, nordicTileSmp, (v_628 / v_606), v_629).xy - vec2<f32>(0.50196081399917602539f));
        let v_631 = WaterFsUniforms.nordicPhase.z;
        let v_632 = vec2<f32>(v_618.y, -(v_618.x));
        let v_633 = ((vec2<f32>((0.63999998569488525391f * dot(v_9, v_632)), dot(v_9, v_618)) * 17.0f) - vec2<f32>(0.0f, v_631));
        let v_634 = log2(max(1.0f, (v_10 * 17.0f)));
        let v_635 = (textureSampleLevel(nordicTile, nordicTileSmp, (v_633 / v_606), v_634).xy - vec2<f32>(0.50196081399917602539f));
        let v_636 = WaterFsUniforms.nordicPhase.w;
        let v_637 = vec2<f32>(v_619.y, -(v_619.x));
        let v_638 = ((vec2<f32>((0.63999998569488525391f * dot(v_9, v_637)), dot(v_9, v_619)) * 32.0f) - vec2<f32>(0.0f, v_636));
        let v_639 = log2(max(1.0f, (v_10 * 32.0f)));
        let v_640 = (textureSampleLevel(nordicTile, nordicTileSmp, (v_638 / v_606), v_639).xy - vec2<f32>(0.50196081399917602539f));
        let v_641 = (((((v_622 * (0.63999998569488525391f * v_625.x)) + (v_620 * v_625.y)) + ((((v_627 * (0.63999998569488525391f * v_630.x)) + (v_617 * v_630.y)) + ((v_632 * (0.63999998569488525391f * v_635.x)) + (v_618 * v_635.y))) * 0.87000000476837158203f)) + (((v_637 * (0.63999998569488525391f * v_640.x)) + (v_619 * v_640.y)) * 0.55000001192092895508f)) * (0.31999999284744262695f + (0.75999999046325683594f * v_608)));
        let v_642 = WaterFsUniforms.nordicOptions.x;
        var v_643 : vec2<f32>;
        if ((v_642 == 1.0f)) {
          v_643 = (v_641 * 0.5f);
        } else {
          v_643 = v_641;
        }
        let v_644 = v_643;
        var v_645 : vec2<f32>;
        if ((v_642 == 2.0f)) {
          v_645 = (v_644 * 1.5f);
        } else {
          v_645 = v_644;
        }
        let v_646 = v_645;
        var v_647 : vec2<f32>;
        if (v_543) {
          v_647 = (v_646 * mix(0.44999998807907104492f, 1.0f, v_62));
        } else {
          v_647 = v_646;
        }
        let v_648 = v_647;
        let v_649 = normalize((v_601 - (vec3<f32>(v_648.x, 0.0f, v_648.y) * v_601.y)));
        let v_650 = WaterFsUniforms.nordicOptions.z;
        let v_651 = (v_650 == 1.0f);
        let v_652 = (v_650 == 2.0f);
        let v_653 = select(select(vec3<f32>(0.02500000037252902985f, 0.28999999165534973145f, 0.36000001430511474609f), vec3<f32>(0.04500000178813934326f, 0.25f, 0.43999999761581420898f), vec3<bool>(v_651, v_651, v_651)), vec3<f32>(0.05000000074505805969f, 0.33000001311302185059f, 0.28999999165534973145f), vec3<bool>(v_652, v_652, v_652));
        var v_654 : bool;
        if (v_543) {
          v_654 = (v_55 != 0i);
        } else {
          v_654 = false;
        }
        var v_655 : vec3<f32>;
        if (v_654) {
          v_655 = (v_653 + ((vec3<f32>(0.15999999642372131348f, 0.15000000596046447754f, 0.03999999910593032837f) * exp((vec3<f32>(-1.12999999523162841797f, -0.41999998688697814941f, -0.28999999165534973145f) * v_56.y))) * v_57));
        } else {
          v_655 = v_653;
        }
        let v_656 = ((v_655 * v_43) * (1.0f + clamp(dot(v_648, vec2<f32>(0.64999997615814208984f, 1.14999997615814208984f)), -0.36000001430511474609f, 0.43999999761581420898f)));
        v_603 = v_649;
        v_604 = v_656;
      } else {
        v_603 = v_601;
        v_604 = v_600;
      }
      let v_657 = v_604;
      let v_658 = v_603;
      let v_659 = (WaterFsUniforms.cameraPosition_crossingTime.xyz - v_3);
      let v_660 = normalize(v_659);
      var v_661 : vec3<f32>;
      var v_662 : f32;
      switch(0u) {
        default: {
          let v_663 = WaterFsUniforms.highlightTint_windowLight.w;
          let v_664 = WaterFsUniforms.flagsC.z;
          var v_665 : bool;
          if ((v_664 != 0i)) {
            v_665 = (v_663 <= 0.0f);
          } else {
            v_665 = true;
          }
          if (v_665) {
            v_661 = vec3<f32>();
            v_662 = v_663;
            break;
          }
          let v_666 = textureDimensions(lightClusters, 0i);
          let v_667 = vec2<f32>(f32(v_666.x), f32(v_666.y));
          var v_668 : vec2<i32>;
          var v_669 : bool;
          switch(0u) {
            default: {
              let v_670 = (v_664 == 2i);
              if (v_670) {
                v_668 = vec2<i32>(0i, WaterFsUniforms.flagsC.w);
                v_669 = v_670;
                break;
              }
              let v_671 = WaterFsUniforms.lightClusterLayout.x;
              let v_672 = floor((v_9 / vec2<f32>(v_671, v_671)));
              let v_673 = WaterFsUniforms.lightClusterLayout.y;
              let v_674 = vec2<f32>(v_673, v_673);
              let v_675 = (v_672 - (v_674 * floor((v_672 / v_674))));
              let v_676 = (i32(WaterFsUniforms.lightClusterLayout.z) + ((i32(v_675.y) * i32(v_673)) + i32(v_675.x)));
              let v_677 = textureSampleLevel(lightClusters, lightClustersSmp, ((vec2<f32>(vec2<i32>((v_676 % 256i), (v_676 / 256i))) + vec2<f32>(0.5f)) / v_667), 0.0f);
              v_668 = vec2<i32>(i32(v_677.x), i32(v_677.y));
              v_669 = v_670;
            }
          }
          let v_678 = v_669;
          let v_679 = v_668;
          let v_680 = reflect(-(v_660), v_658);
          var v_681 : vec3<f32>;
          {
            var v_682 : vec3<f32>;
            v_682 = vec3<f32>();
            var v_683 : i32;
            v_683 = 0i;
            loop {
              var v_684 : vec3<f32>;
              let v_685 = v_683;
              let v_686 = v_682;
              if ((v_685 < v_679.y)) {
                var v_687 : i32;
                switch(0u) {
                  default: {
                    if (v_678) {
                      v_687 = v_685;
                      break;
                    }
                    let v_688 = (v_679.x + v_685);
                    let v_689 = (i32(WaterFsUniforms.lightClusterLayout.w) + (v_688 / 4i));
                    let v_690 = textureSampleLevel(lightClusters, lightClustersSmp, ((vec2<f32>(vec2<i32>((v_689 % 256i), (v_689 / 256i))) + vec2<f32>(0.5f)) / v_667), 0.0f);
                    let v_691 = (v_688 % 4i);
                    if ((v_691 == 0i)) {
                      v_687 = i32(v_690.x);
                      break;
                    }
                    if ((v_691 == 1i)) {
                      v_687 = i32(v_690.y);
                      break;
                    }
                    if ((v_691 == 2i)) {
                      v_687 = i32(v_690.z);
                      break;
                    }
                    v_687 = i32(v_690.w);
                  }
                }
                let v_692 = (v_687 * 4i);
                let v_693 = textureSampleLevel(lightClusters, lightClustersSmp, ((vec2<f32>(vec2<i32>((v_692 % 256i), (v_692 / 256i))) + vec2<f32>(0.5f)) / v_667), 0.0f);
                let v_694 = (v_693.xyz - v_3);
                let v_695 = length(v_694);
                let v_696 = v_693.w;
                if ((v_695 >= v_696)) {
                  v_684 = v_686;
                  continue;
                }
                let v_697 = max(v_695, 0.00100000004749745131f);
                let v_698 = (v_694 / vec3<f32>(v_697, v_697, v_697));
                let v_699 = (v_692 + 1i);
                let v_700 = textureSampleLevel(lightClusters, lightClustersSmp, ((vec2<f32>(vec2<i32>((v_699 % 256i), (v_699 / 256i))) + vec2<f32>(0.5f)) / v_667), 0.0f);
                let v_701 = (v_692 + 3i);
                let v_702 = textureSampleLevel(lightClusters, lightClustersSmp, ((vec2<f32>(vec2<i32>((v_701 % 256i), (v_701 / 256i))) + vec2<f32>(0.5f)) / v_667), 0.0f);
                let v_703 = v_702.y;
                var v_704 : f32;
                if ((v_703 >= 0.0f)) {
                  let v_705 = (v_692 + 2i);
                  v_704 = smoothstep(v_703, v_702.x, dot(normalize(textureSampleLevel(lightClusters, lightClustersSmp, ((vec2<f32>(vec2<i32>((v_705 % 256i), (v_705 / 256i))) + vec2<f32>(0.5f)) / v_667), 0.0f).xyz), -(v_698)));
                } else {
                  v_704 = 1.0f;
                }
                let v_706 = v_704;
                let v_707 = (1.0f - (v_695 / v_696));
                let v_708 = pow(max(dot(v_680, v_698), 0.0f), 48.0f);
                v_684 = (v_686 + (v_700.xyz * ((((v_700.w * v_707) * v_707) * v_706) * ((0.15999999642372131348f * max(v_698.y, 0.0f)) + (1.20000004768371582031f * v_708)))));
                continue;
              } else {
                v_681 = v_686;
                break;
              }

              continuing {
                v_682 = v_684;
                v_683 = (v_685 + 1i);
              }
            }
          }
          v_661 = (v_681 * v_663);
          v_662 = v_663;
        }
      }
      let v_709 = v_662;
      let v_710 = v_661;
      if ((WaterFsUniforms.flagsA.w == 0i)) {
        let v_711 = (0.55000001192092895508f * v_592);
        let v_712 = mix(v_657, (vec3<f32>(0.64999997615814208984f, 0.77999997138977050781f, 0.80000001192092895508f) * v_43), vec3<f32>(v_711, v_711, v_711));
        var v_713 : vec3<f32>;
        switch(0u) {
          default: {
            var v_714 : f32;
            switch(0u) {
              default: {
                if ((WaterFsUniforms.flagsB.w == 0i)) {
                  v_714 = -1.0f;
                  break;
                }
                let v_715 = textureSampleLevel(sceneDepth, sceneDepthSmp, (v_1.xy * WaterFsUniforms.sceneDepthParams.zw), 0.0f).x;
                if ((v_715 >= 1.0f)) {
                  v_714 = -1.0f;
                  break;
                }
                let v_716 = WaterFsUniforms.sceneDepthParams.x;
                let v_717 = WaterFsUniforms.sceneDepthParams.y;
                let v_718 = (v_716 * v_717);
                let v_719 = (v_717 - v_716);
                let v_720 = ((v_718 / max((v_717 - (v_715 * v_719)), 0.00000099999999747524f)) - (v_718 / max((v_717 - (v_1.z * v_719)), 0.00000099999999747524f)));
                v_714 = select(v_720, -1.0f, (v_720 < 0.0f));
              }
            }
            let v_721 = v_714;
            if ((v_721 < 0.0f)) {
              v_713 = v_712;
              break;
            }
            let v_722 = length(v_659);
            let v_723 = ((1.0f - smoothstep(0.20000000298023223877f, (2.0f + (0.01499999966472387314f * v_722)), v_721)) * (1.0f - smoothstep(250.0f, 400.0f, v_722)));
            let v_724 = v_3.x;
            let v_725 = v_3.z;
            let v_726 = (v_723 * smoothstep(0.25f, 0.69999998807907104492f, (0.5f + (0.5f * sin(((((v_724 * 1.89999997615814208984f) + (v_725 * 1.29999995231628417969f)) + (1.5f * sin(((v_725 * 0.69999998807907104492f) - (v_724 * 0.40000000596046447754f))))) + WaterFsUniforms.detailPhase_wakeAmp_surfScale.x))))));
            var v_727 : f32;
            var v_728 : f32;
            if ((WaterFsUniforms.wakeOffset_presScale_histGain.z > 1.0f)) {
              let v_729 = (floor(((v_723 * 3.0f) + 0.5f)) * 0.3333333432674407959f);
              v_727 = (floor(((v_726 * 3.0f) + 0.5f)) * 0.3333333432674407959f);
              v_728 = v_729;
            } else {
              v_727 = v_726;
              v_728 = v_723;
            }
            let v_730 = v_728;
            let v_731 = (0.55000001192092895508f * v_727);
            v_713 = mix((v_712 * (1.0f + (0.10000000149011611938f * v_730))), (vec3<f32>(0.69999998807907104492f, 0.81999999284744262695f, 0.83999997377395629883f) * v_43), vec3<f32>(v_731, v_731, v_731));
          }
        }
        let v_732 = v_713;
        var v_733 : vec2<f32>;
        switch(0u) {
          default: {
            var v_734 : bool;
            if ((v_55 != 0i)) {
              v_734 = (WaterFsUniforms.shoreFoam_gustOffset.x <= 0.0f);
            } else {
              v_734 = true;
            }
            var v_735 : bool;
            if (!(v_734)) {
              v_735 = (v_57 <= 0.0f);
            } else {
              v_735 = true;
            }
            if (v_735) {
              v_733 = vec2<f32>();
              break;
            }
            let v_736 = max((v_56.x - WaterFsUniforms.shoreFoam_gustOffset.y), 0.0f);
            let v_737 = (1.0f - smoothstep(0.30000001192092895508f, 1.60000002384185791016f, v_736));
            let v_738 = (v_9 * 0.44999998807907104492f);
            let v_739 = floor(v_738);
            let v_740 = fract(v_738);
            let v_741 = ((v_740 * v_740) * (vec2<f32>(3.0f) - (v_740 * 2.0f)));
            let v_742 = v_741.x;
            let v_743 = (0.64999997615814208984f * mix(mix(fract((sin(dot(v_739, vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_739 + vec2<f32>(1.0f, 0.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_742), mix(fract((sin(dot((v_739 + vec2<f32>(0.0f, 1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_739 + vec2<f32>(1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_742), v_741.y));
            let v_744 = ((v_9 * 1.29999995231628417969f) + vec2<f32>(17.0f));
            let v_745 = floor(v_744);
            let v_746 = fract(v_744);
            let v_747 = ((v_746 * v_746) * (vec2<f32>(3.0f) - (v_746 * 2.0f)));
            let v_748 = v_747.x;
            let v_749 = (v_743 + (0.34999999403953552246f * mix(mix(fract((sin(dot(v_745, vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_745 + vec2<f32>(1.0f, 0.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_748), mix(fract((sin(dot((v_745 + vec2<f32>(0.0f, 1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_745 + vec2<f32>(1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_748), v_747.y)));
            v_733 = ((vec2<f32>(v_737, (((1.0f - smoothstep(0.05000000074505805969f, 0.40000000596046447754f, v_736)) * smoothstep(0.44999998807907104492f, 0.69999998807907104492f, v_749)) * (1.0f - smoothstep(150.0f, 350.0f, length(v_659))))) * v_57) * WaterFsUniforms.shoreFoam_gustOffset.x);
          }
        }
        let v_750 = v_733;
        let v_751 = (0.40000000596046447754f * v_750.y);
        let v_752 = mix((v_732 * (1.0f - (0.11999999731779098511f * v_750.x))), (vec3<f32>(0.66000002622604370117f, 0.80000001192092895508f, 0.81999999284744262695f) * v_43), vec3<f32>(v_751, v_751, v_751));
        var v_753 : f32;
        switch(0u) {
          default: {
            if ((WaterFsUniforms.flagsB.x == 0i)) {
              v_753 = 1.0f;
              break;
            }
            let v_754 = WaterFsUniforms.sunDirection_waterShadowFloor.w;
            var v_755 : f32;
            switch(0u) {
              default: {
                let v_756 = vec4<f32>(v_60, v_3.y, v_59, 1.0f);
                let v_757 = (v_756 * transpose(WaterFsUniforms.lightViewProjection));
                let v_758 = v_757.w;
                let v_759 = (v_757.xyz / vec3<f32>(v_758, v_758, v_758));
                let v_760 = v_759.x;
                let v_761 = ((v_760 * 0.5f) + 0.5f);
                let v_762 = v_759.y;
                let v_763 = (0.5f - (v_762 * 0.5f));
                let v_764 = v_759.z;
                let v_765 = max(abs(v_760), abs(v_762));
                var v_766 : bool;
                if ((v_761 > 0.0f)) {
                  v_766 = (v_761 < 1.0f);
                } else {
                  v_766 = false;
                }
                var v_767 : bool;
                if (v_766) {
                  v_767 = (v_763 > 0.0f);
                } else {
                  v_767 = false;
                }
                var v_768 : bool;
                if (v_767) {
                  v_768 = (v_763 < 1.0f);
                } else {
                  v_768 = false;
                }
                var v_769 : bool;
                if (v_768) {
                  v_769 = (v_764 > 0.0f);
                } else {
                  v_769 = false;
                }
                var v_770 : bool;
                if (v_769) {
                  v_770 = (v_764 < 1.0f);
                } else {
                  v_770 = false;
                }
                var v_771 : f32;
                if (v_770) {
                  v_771 = select(1.0f, 0.0f, ((v_764 - 0.00018000000272877514f) > textureSampleLevel(shadowMap, shadowSmp, vec2<f32>(v_761, v_763), 0.0f).x));
                } else {
                  v_771 = 1.0f;
                }
                let v_772 = v_771;
                if ((WaterFsUniforms.flagsB.y == 0i)) {
                  v_755 = v_772;
                  break;
                }
                let v_773 = (1.0f - smoothstep(0.69999998807907104492f, 0.94999998807907104492f, v_765));
                if ((v_773 >= 1.0f)) {
                  v_755 = v_772;
                  break;
                }
                let v_774 = (v_756 * transpose(WaterFsUniforms.farLightViewProjection));
                let v_775 = v_774.w;
                let v_776 = (v_774.xyz / vec3<f32>(v_775, v_775, v_775));
                let v_777 = v_776.x;
                let v_778 = ((v_777 * 0.5f) + 0.5f);
                let v_779 = v_776.y;
                let v_780 = (0.5f - (v_779 * 0.5f));
                let v_781 = v_776.z;
                var v_782 : bool;
                if ((v_778 > 0.0f)) {
                  v_782 = (v_778 < 1.0f);
                } else {
                  v_782 = false;
                }
                var v_783 : bool;
                if (v_782) {
                  v_783 = (v_780 > 0.0f);
                } else {
                  v_783 = false;
                }
                var v_784 : bool;
                if (v_783) {
                  v_784 = (v_780 < 1.0f);
                } else {
                  v_784 = false;
                }
                var v_785 : bool;
                if (v_784) {
                  v_785 = (v_781 > 0.0f);
                } else {
                  v_785 = false;
                }
                var v_786 : bool;
                if (v_785) {
                  v_786 = (v_781 < 1.0f);
                } else {
                  v_786 = false;
                }
                var v_787 : f32;
                if (v_786) {
                  v_787 = mix(select(1.0f, 0.0f, ((v_781 - 0.00011454545165179297f) > textureSampleLevel(farShadowMap, farShadowSmp, vec2<f32>(v_778, v_780), 0.0f).x)), 1.0f, smoothstep(0.80000001192092895508f, 0.98000001907348632812f, max(abs(v_777), abs(v_779))));
                } else {
                  v_787 = 1.0f;
                }
                v_755 = mix(v_787, v_772, v_773);
              }
            }
            v_753 = mix(v_754, 1.0f, v_755);
          }
        }
        let v_788 = ((v_752 * v_753) + v_710);
        v_8 = vec4<f32>(v_788.x, v_788.y, v_788.z, 1.0f);
        break;
      }
      let v_789 = vec4<f32>(v_60, v_3.y, v_59, 1.0f);
      let v_790 = (v_789 * transpose(WaterFsUniforms.reflectionViewProjection));
      let v_791 = v_790.w;
      let v_792 = max(v_791, 0.00009999999747378752f);
      let v_793 = (v_790.xy / vec2<f32>(v_792, v_792));
      let v_794 = v_3.x;
      let v_795 = v_3.z;
      let v_796 = (vec2<f32>((sin(((v_794 * 0.09000000357627868652f) + WaterFsUniforms.reflectionRipplePhase.x)) + sin(((v_795 * 0.05000000074505805969f) - WaterFsUniforms.reflectionRipplePhase.y))), (sin(((v_795 * 0.07999999821186065674f) + WaterFsUniforms.reflectionRipplePhase.z)) + sin(((v_794 * 0.03999999910593032837f) + WaterFsUniforms.reflectionRipplePhase.w)))) * 0.00249999994412064552f);
      var v_797 : vec2<f32>;
      if (v_215) {
        v_797 = (v_658.xz * 0.07999999821186065674f);
      } else {
        v_797 = v_796;
      }
      let v_798 = v_797;
      var v_799 : bool;
      if (v_543) {
        v_799 = (v_13 == 0i);
      } else {
        v_799 = false;
      }
      var v_800 : vec2<f32>;
      if (v_799) {
        v_800 = ((v_658.xz * 0.05999999865889549255f) + (v_798 * mix(0.25f, 0.75f, v_62)));
      } else {
        v_800 = v_798;
      }
      let v_801 = v_800;
      var v_802 : vec2<f32>;
      var v_803 : f32;
      if (v_602) {
        var v_804 : f32;
        if (v_543) {
          v_804 = (1.0f - smoothstep(0.10000000149011611938f, 0.30000001192092895508f, v_660.y));
        } else {
          v_804 = 0.0f;
        }
        let v_805 = v_804;
        let v_806 = v_658.xz;
        let v_807 = (v_806 * vec2<f32>(-0.09000000357627868652f, -0.23999999463558197021f));
        let v_808 = (v_806 * vec2<f32>(-28.8000011444091796875f, -48.0f));
        let v_809 = vec2<f32>(v_805, v_805);
        let v_810 = mix(((round((v_808 * 0.5f)) * 2.0f) * vec2<f32>(0.00312500004656612873f, 0.00499999988824129105f)), v_807, v_809);
        let v_811 = WaterFsUniforms.nordicOptions.w;
        var v_812 : vec2<f32>;
        if ((v_811 == 1.0f)) {
          v_812 = mix((round(v_808) * vec2<f32>(0.00312500004656612873f, 0.00499999988824129105f)), v_807, v_809);
        } else {
          v_812 = v_810;
        }
        let v_813 = (v_811 == 2.0f);
        v_802 = select(v_812, v_807, vec2<bool>(v_813, v_813));
        v_803 = v_805;
      } else {
        v_802 = v_801;
        v_803 = 0.0f;
      }
      let v_814 = v_803;
      let v_815 = v_802;
      let v_816 = (vec2<f32>(((v_793.x * 0.5f) + 0.5f), (0.5f - (v_793.y * 0.5f))) + vec2<f32>(v_815.x, -(v_815.y)));
      let v_817 = min(v_816, (vec2<f32>(1.0f) - v_816));
      let v_818 = select(smoothstep(0.0f, 0.02500000037252902985f, min(v_817.x, v_817.y)), 0.0f, (v_791 <= 0.0f));
      let v_819 = clamp(v_816, vec2<f32>(0.00400000018998980522f), vec2<f32>(0.99599999189376831055f));
      let v_820 = textureSampleLevel(reflectionTexture, reflectionSmp, v_819, 0.0f);
      let v_821 = v_820.xyz;
      let v_822 = dot(v_658, v_660);
      let v_823 = max(0.0f, v_822);
      let v_824 = (1.0f - v_823);
      let v_825 = (v_824 * v_824);
      let v_826 = mix(0.10000000149011611938f, select(0.41999998688697814941f, 0.29999998211860656738f, v_215), v_825);
      var v_827 : f32;
      if (v_543) {
        v_827 = mix(0.12999999523162841797f, mix(0.37999999523162841797f, 0.25f, v_62), v_825);
      } else {
        v_827 = v_826;
      }
      let v_828 = ((v_827 * (1.0f - (0.5f * v_81))) * v_818);
      let v_829 = mix(v_657, (v_821 * vec3<f32>(0.95999997854232788086f, 0.99000000953674316406f, 1.0f)), vec3<f32>(v_828, v_828, v_828));
      let v_830 = WaterFsUniforms.glintColor_glintSparkle.xyz;
      var v_831 : f32;
      if (any((v_830 > vec3<f32>()))) {
        var v_832 : f32;
        switch(0u) {
          default: {
            var v_833 : bool;
            if (v_80) {
              v_833 = (v_214 == 0i);
            } else {
              v_833 = true;
            }
            if (v_833) {
              v_832 = 0.0f;
              break;
            }
            let v_834 = normalize(WaterFsUniforms.sunDirection_waterShadowFloor.xyz);
            let v_835 = -(v_660);
            let v_836 = smoothstep(0.89999997615814208984f, 0.98500001430511474609f, dot(reflect(v_835, v_658), v_834));
            if ((v_836 <= 0.0f)) {
              v_832 = 0.0f;
              break;
            }
            let v_837 = (v_9 + (vec2<f32>(sin(((v_59 * 0.82999998331069946289f) + (2.0f * sin((v_60 * 0.31000000238418579102f))))), sin(((v_60 * 0.70999997854232788086f) + (2.0f * sin((v_59 * 0.37000000476837158203f)))))) * 0.89999997615814208984f));
            var v_838 : vec2<f32>;
            {
              var v_839 : vec2<f32>;
              v_839 = vec2<f32>();
              var v_840 : i32;
              v_840 = 0i;
              loop {
                let v_841 = v_840;
                let v_842 = v_839;
                if ((v_841 < 5i)) {
                  continue;
                } else {
                  v_838 = v_842;
                  break;
                }

                continuing {
                  let v_843 = WaterFsUniforms.glitterWaves[v_841].xy;
                  let v_844 = length(v_843);
                  v_839 = (v_842 + ((v_843 / vec2<f32>(v_844, v_844)) * cos((dot(v_843, v_837) - WaterFsUniforms.glitterWaves[v_841].z))));
                  v_840 = (v_841 + 1i);
                }
              }
            }
            let v_845 = v_838;
            let v_846 = dot(reflect(v_835, normalize(vec3<f32>((v_658.x - (0.10999999940395355225f * v_845.x)), v_658.y, (v_658.z - (0.10999999940395355225f * v_845.y))))), v_834);
            let v_847 = (1.0f - (0.00120000005699694157f * (1.0f + (3.0f * min(v_10, 4.0f)))));
            let v_848 = length(v_659);
            let v_849 = ((((v_836 * step(v_847, v_846)) * mix(0.34999999403953552246f, 1.0f, v_62)) * smoothstep(10.0f, 35.0f, v_848)) * (1.0f - (0.89999997615814208984f * WaterFsUniforms.squallWater.w)));
            let v_850 = WaterFsUniforms.glintColor_glintSparkle.w;
            if ((v_850 >= 1.0f)) {
              v_832 = v_849;
              break;
            }
            v_832 = ((v_849 * step(fract((dot(floor((v_837 * 1.70000004768371582031f)), vec2<f32>(0.61799997091293334961f, 0.38190001249313354492f)) * 7.30999994277954101562f)), v_850)) * (1.0f - smoothstep(1.5f, 4.5f, v_10)));
          }
        }
        let v_851 = (0.75f * v_832);
        var v_852 : f32;
        switch(0u) {
          default: {
            let v_853 = WaterFsUniforms.waterLight_glintSheen.w;
            var v_854 : bool;
            if (!((v_853 <= 0.0f))) {
              v_854 = (v_79 == 0i);
            } else {
              v_854 = true;
            }
            var v_855 : bool;
            if (!(v_854)) {
              v_855 = (v_214 == 0i);
            } else {
              v_855 = true;
            }
            if (v_855) {
              v_852 = 0.0f;
              break;
            }
            let v_856 = normalize(WaterFsUniforms.sunDirection_waterShadowFloor.xyz);
            let v_857 = reflect(-(v_660), normalize(mix(v_658, vec3<f32>(0.0f, 1.0f, 0.0f), vec3<f32>(0.34999999403953552246f))));
            let v_858 = normalize(v_857.xz);
            let v_859 = normalize(v_856.xz);
            let v_860 = v_859.y;
            let v_861 = v_859.x;
            let v_862 = abs(atan2(((v_858.x * v_860) - (v_858.y * v_861)), dot(v_858, v_859)));
            let v_863 = abs((asin(clamp(v_857.y, -1.0f, 1.0f)) - asin(clamp(v_856.y, -1.0f, 1.0f))));
            let v_864 = ((1.0f - smoothstep(0.03500000014901161194f, 0.09000000357627868652f, v_862)) * (1.0f - smoothstep(0.05999999865889549255f, 0.40000000596046447754f, v_863)));
            let v_865 = length(v_659);
            v_852 = ((v_853 * floor(((((v_864 * mix(0.40000000596046447754f, 1.0f, step(-0.25f, sin((((dot(v_9, v_859) * 1.29999995231628417969f) + (1.60000002384185791016f * sin((dot(v_9, vec2<f32>(-(v_860), v_861)) * 0.44999998807907104492f)))) + WaterFsUniforms.detailPhase_wakeAmp_surfScale.x))))) * ((mix(0.60000002384185791016f, 1.0f, v_62) * smoothstep(10.0f, 35.0f, v_865)) * (1.0f - (0.89999997615814208984f * WaterFsUniforms.squallWater.w)))) * 3.0f) + 0.34999999403953552246f))) * 0.3333333432674407959f);
          }
        }
        v_831 = max(v_851, v_852);
      } else {
        v_831 = 0.0f;
      }
      let v_866 = v_831;
      var v_867 : vec3<f32>;
      var v_868 : vec3<f32>;
      var v_869 : f32;
      if (v_602) {
        let v_870 = (0.03999999910593032837f + (0.95999997854232788086f * pow((1.0f - clamp(v_822, 0.0f, 1.0f)), 3.79999995231628417969f)));
        var v_871 : vec3<f32> = v_821;
        v_871.y = max(v_820.y, (0.83999997377395629883f * v_820.z));
        let v_872 = v_871;
        let v_873 = (v_818 * v_870);
        let v_874 = sqrt(mix((v_657 * v_657), (v_872 * v_872), vec3<f32>(v_873, v_873, v_873)));
        let v_875 = dot(v_874, vec3<f32>(0.23999999463558197021f, 0.66000002622604370117f, 0.10000000149011611938f));
        let v_876 = mix((round((v_875 * 13.0f)) * 0.07692307978868484497f), v_875, v_814);
        let v_877 = WaterFsUniforms.nordicOptions.w;
        var v_878 : f32;
        if ((v_877 == 1.0f)) {
          v_878 = mix((round((v_875 * 26.0f)) * 0.03846153989434242249f), v_875, v_814);
        } else {
          v_878 = v_876;
        }
        let v_879 = select(v_878, v_875, (v_877 == 2.0f));
        let v_880 = vec3<f32>(v_879, v_879, v_879);
        let v_881 = mix(((v_874 + v_880) - vec3<f32>(v_875, v_875, v_875)), mix(vec3<f32>(0.01600000075995922089f, 0.09000000357627868652f, 0.18999999761581420898f), vec3<f32>(0.61000001430511474609f, 0.86000001430511474609f, 0.91000002622604370117f), v_880), vec3<f32>(0.18000000715255737305f));
        let v_882 = min(1.0f, (round((pow(max(0.0f, dot(v_658, normalize((v_660 + normalize(WaterFsUniforms.sunDirection_waterShadowFloor.xyz))))), 940.0f) * 4.0f)) * 0.375f));
        let v_883 = WaterFsUniforms.nordicOptions.y;
        var v_884 : f32;
        if ((v_883 == 1.0f)) {
          v_884 = (v_882 * 0.40000000596046447754f);
        } else {
          v_884 = v_882;
        }
        let v_885 = select(v_884, 0.0f, (v_883 == 2.0f));
        v_867 = v_881;
        v_868 = vec3<f32>();
        v_869 = v_885;
      } else {
        var v_886 : vec3<f32>;
        var v_887 : f32;
        if (v_215) {
          let v_888 = normalize((v_660 + normalize(WaterFsUniforms.sunDirection_waterShadowFloor.xyz)));
          var v_889 : vec3<f32>;
          if (v_543) {
            v_889 = (vec3<f32>(0.09000000357627868652f, 0.10000000149011611938f, 0.08500000089406967163f) * mix(0.25f, 1.0f, v_62));
          } else {
            v_889 = vec3<f32>(0.28000000119209289551f, 0.25f, 0.17000000178813934326f);
          }
          let v_890 = v_889;
          let v_891 = pow(max(dot(v_658, v_888), 0.0f), 96.0f);
          v_886 = v_890;
          v_887 = v_891;
        } else {
          v_886 = vec3<f32>();
          v_887 = 0.0f;
        }
        let v_892 = v_887;
        let v_893 = v_886;
        v_867 = v_829;
        v_868 = v_893;
        v_869 = v_892;
      }
      let v_894 = v_869;
      let v_895 = v_868;
      let v_896 = v_867;
      let v_897 = max(v_866, v_894);
      var v_898 : f32;
      switch(0u) {
        default: {
          var v_899 : bool;
          if (!((WaterFsUniforms.terrainRect.z == 0.0f))) {
            v_899 = (v_897 < 0.00100000004749745131f);
          } else {
            v_899 = true;
          }
          if (v_899) {
            v_898 = 1.0f;
            break;
          }
          let v_900 = WaterFsUniforms.sunDirection_waterShadowFloor;
          let v_901 = WaterFsUniforms.terrainRect;
          let v_902 = v_901.zw;
          let v_903 = (normalize(vec2<f32>(-(v_900.x), v_900.z)) * v_902);
          let v_904 = asin(v_900.y);
          let v_905 = tan((v_904 - 0.04699999839067459106f));
          let v_906 = tan((v_904 + 0.04699999839067459106f));
          var v_907 : f32;
          var v_908 : f32;
          var v_909 : bool;
          {
            var v_910 : f32;
            v_910 = v_905;
            var v_911 : f32;
            v_911 = 32.0f;
            var v_912 : i32;
            v_912 = 0i;
            loop {
              var v_913 : f32;
              var v_914 : f32;
              let v_915 = v_912;
              let v_916 = v_911;
              let v_917 = v_910;
              if ((v_915 < 48i)) {
                let v_918 = v_3.y;
                if (((v_916 * v_917) > (655.3499755859375f - v_918))) {
                  v_907 = 0.0f;
                  v_908 = v_917;
                  v_909 = false;
                  break;
                }
                let v_919 = (((vec2<f32>(-(v_794), v_795) - v_901.xy) * v_902) + (v_903 * v_916));
                var v_920 : bool;
                if (!(any((v_919 < vec2<f32>())))) {
                  v_920 = any((v_919 > vec2<f32>(1.0f)));
                } else {
                  v_920 = true;
                }
                if (v_920) {
                  v_907 = 0.0f;
                  v_908 = v_917;
                  v_909 = false;
                  break;
                }
                let v_921 = dot(textureSampleLevel(terrainHeights, terrainSmp, v_919, 0.0f).xy, vec2<f32>(652.79998779296875f, 2.54999995231628417969f));
                var v_922 : f32;
                if ((v_921 > 0.0f)) {
                  let v_923 = max(v_917, ((v_921 - v_918) / v_916));
                  if ((v_923 >= v_906)) {
                    v_907 = 0.0f;
                    v_908 = v_923;
                    v_909 = true;
                    break;
                  }
                  v_922 = v_923;
                } else {
                  v_922 = v_917;
                }
                let v_924 = v_922;
                let v_925 = (v_916 + max(32.0f, (v_916 * 0.10999999940395355225f)));
                v_913 = v_924;
                v_914 = v_925;
                continue;
              } else {
                v_907 = 0.0f;
                v_908 = v_917;
                v_909 = false;
                break;
              }

              continuing {
                let v_926 = v_914;
                v_910 = v_913;
                v_911 = v_926;
                v_912 = (v_915 + 1i);
              }
            }
          }
          let v_927 = v_909;
          let v_928 = v_908;
          let v_929 = v_907;
          if (v_927) {
            v_898 = v_929;
            break;
          }
          v_898 = (1.0f - smoothstep(v_905, v_906, v_928));
        }
      }
      let v_930 = v_898;
      let v_931 = (WaterFsUniforms.highlightTint_windowLight.xyz * (v_894 * v_930));
      var v_932 : vec3<f32>;
      if (v_602) {
        v_932 = (mix(v_896, vec3<f32>(0.94999998807907104492f, 0.99000000953674316406f, 1.0f), v_931) + ((vec3<f32>(0.11999999731779098511f, 0.21999999880790710449f, 0.18000000715255737305f) * clamp(v_542.x, 0.0f, 1.0f)) * v_43));
      } else {
        v_932 = (v_896 + (v_895 * v_931));
      }
      let v_933 = v_932;
      var v_934 : bool;
      if (!((WaterFsUniforms.detailPhase_wakeAmp_surfScale.z > 0.0f))) {
        v_934 = (WaterFsUniforms.flagsD.y > 0i);
      } else {
        v_934 = true;
      }
      var v_935 : bool;
      if (!(v_934)) {
        v_935 = (WaterFsUniforms.vesselMotion.y > 0.0f);
      } else {
        v_935 = true;
      }
      var v_936 : bool;
      if (!(v_935)) {
        v_936 = (WaterFsUniforms.stormArea.w > 0.0f);
      } else {
        v_936 = true;
      }
      var v_937 : bool;
      if (!(v_936)) {
        v_937 = (v_210 > 0.0f);
      } else {
        v_937 = true;
      }
      var v_938 : vec3<f32>;
      if (v_937) {
        let v_939 = ((v_542.x - v_199) - v_205);
        var v_940 : f32;
        if ((WaterFsUniforms.flagsD.x != 0i)) {
          v_940 = (clamp(v_539, 0.0f, 1.0f) * clamp((v_939 * 3.33333325386047363281f), 0.0f, 1.0f));
        } else {
          v_940 = clamp((v_939 * 2.63157892227172851562f), 0.0f, 1.0f);
        }
        let v_941 = (v_940 * 0.64999997615814208984f);
        let v_942 = ((6.28318548202514648438f / max(WaterFsUniforms.vesselShape.y, 0.00100000004749745131f)) * v_199);
        let v_943 = length(vec3<f32>(v_942, v_202, v_203));
        let v_944 = max(v_941, (0.37999999523162841797f * (smoothstep(0.89999997615814208984f, 0.99000000953674316406f, (v_942 / max(v_943, 0.00009999999747378752f))) * smoothstep(0.11999999731779098511f, 0.5f, v_943))));
        let v_945 = (0.41999998688697814941f * v_205);
        let v_946 = length(vec3<f32>(v_945, v_207, v_208));
        let v_947 = max(v_944, (0.28000000119209289551f * (smoothstep(0.89999997615814208984f, 0.99000000953674316406f, (v_945 / max(v_946, 0.00009999999747378752f))) * smoothstep(0.11999999731779098511f, 0.5f, v_946))));
        let v_948 = (0.40000000596046447754f * v_210);
        let v_949 = length(vec3<f32>(v_948, v_212, v_213));
        let v_950 = max(v_947, (0.80000001192092895508f * (smoothstep(0.89999997615814208984f, 0.99000000953674316406f, (v_948 / max(v_949, 0.00009999999747378752f))) * smoothstep(0.11999999731779098511f, 0.5f, v_949))));
        let v_951 = (v_9 - WaterFsUniforms.stormArea.xy);
        let v_952 = max(v_177, 1.0f);
        let v_953 = (v_951 / vec2<f32>(v_952, v_952));
        let v_954 = max(0.0f, (1.0f - dot(v_953, v_953)));
        var v_955 : vec3<f32>;
        if ((WaterFsUniforms.stormArea.w > 0.0f)) {
          v_955 = (v_933 * (1.0f - (0.31999999284744262695f * (v_954 * v_954))));
        } else {
          v_955 = v_933;
        }
        v_938 = mix(v_955, (vec3<f32>(0.64999997615814208984f, 0.77999997138977050781f, 0.80000001192092895508f) * v_43), vec3<f32>(v_950, v_950, v_950));
      } else {
        v_938 = v_933;
      }
      let v_956 = (0.55000001192092895508f * v_592);
      let v_957 = mix(v_938, (vec3<f32>(0.64999997615814208984f, 0.77999997138977050781f, 0.80000001192092895508f) * v_43), vec3<f32>(v_956, v_956, v_956));
      var v_958 : vec3<f32>;
      if (v_36) {
        v_958 = mix(v_957, (vec3<f32>(0.89999997615814208984f, 0.98000001907348632812f, 1.0f) * v_43), vec3<f32>(v_540, v_540, v_540));
      } else {
        v_958 = v_957;
      }
      let v_959 = v_958;
      var v_960 : vec3<f32>;
      switch(0u) {
        default: {
          var v_961 : f32;
          switch(0u) {
            default: {
              if ((WaterFsUniforms.flagsB.w == 0i)) {
                v_961 = -1.0f;
                break;
              }
              let v_962 = textureSampleLevel(sceneDepth, sceneDepthSmp, (v_1.xy * WaterFsUniforms.sceneDepthParams.zw), 0.0f).x;
              if ((v_962 >= 1.0f)) {
                v_961 = -1.0f;
                break;
              }
              let v_963 = WaterFsUniforms.sceneDepthParams.x;
              let v_964 = WaterFsUniforms.sceneDepthParams.y;
              let v_965 = (v_963 * v_964);
              let v_966 = (v_964 - v_963);
              let v_967 = ((v_965 / max((v_964 - (v_962 * v_966)), 0.00000099999999747524f)) - (v_965 / max((v_964 - (v_1.z * v_966)), 0.00000099999999747524f)));
              v_961 = select(v_967, -1.0f, (v_967 < 0.0f));
            }
          }
          let v_968 = v_961;
          if ((v_968 < 0.0f)) {
            v_960 = v_959;
            break;
          }
          let v_969 = length(v_659);
          let v_970 = ((1.0f - smoothstep(0.20000000298023223877f, (2.0f + (0.01499999966472387314f * v_969)), v_968)) * (1.0f - smoothstep(250.0f, 400.0f, v_969)));
          let v_971 = (v_970 * smoothstep(0.25f, 0.69999998807907104492f, (0.5f + (0.5f * sin(((((v_794 * 1.89999997615814208984f) + (v_795 * 1.29999995231628417969f)) + (1.5f * sin(((v_795 * 0.69999998807907104492f) - (v_794 * 0.40000000596046447754f))))) + WaterFsUniforms.detailPhase_wakeAmp_surfScale.x))))));
          var v_972 : f32;
          var v_973 : f32;
          if ((WaterFsUniforms.wakeOffset_presScale_histGain.z > 1.0f)) {
            let v_974 = (floor(((v_970 * 3.0f) + 0.5f)) * 0.3333333432674407959f);
            v_972 = (floor(((v_971 * 3.0f) + 0.5f)) * 0.3333333432674407959f);
            v_973 = v_974;
          } else {
            v_972 = v_971;
            v_973 = v_970;
          }
          let v_975 = v_973;
          let v_976 = (0.55000001192092895508f * v_972);
          v_960 = mix((v_959 * (1.0f + (0.10000000149011611938f * v_975))), (vec3<f32>(0.69999998807907104492f, 0.81999999284744262695f, 0.83999997377395629883f) * v_43), vec3<f32>(v_976, v_976, v_976));
        }
      }
      let v_977 = v_960;
      var v_978 : vec2<f32>;
      switch(0u) {
        default: {
          var v_979 : bool;
          if ((v_55 != 0i)) {
            v_979 = (WaterFsUniforms.shoreFoam_gustOffset.x <= 0.0f);
          } else {
            v_979 = true;
          }
          var v_980 : bool;
          if (!(v_979)) {
            v_980 = (v_57 <= 0.0f);
          } else {
            v_980 = true;
          }
          if (v_980) {
            v_978 = vec2<f32>();
            break;
          }
          let v_981 = max((v_56.x - WaterFsUniforms.shoreFoam_gustOffset.y), 0.0f);
          let v_982 = (1.0f - smoothstep(0.30000001192092895508f, 1.60000002384185791016f, v_981));
          let v_983 = (v_9 * 0.44999998807907104492f);
          let v_984 = floor(v_983);
          let v_985 = fract(v_983);
          let v_986 = ((v_985 * v_985) * (vec2<f32>(3.0f) - (v_985 * 2.0f)));
          let v_987 = v_986.x;
          let v_988 = (0.64999997615814208984f * mix(mix(fract((sin(dot(v_984, vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_984 + vec2<f32>(1.0f, 0.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_987), mix(fract((sin(dot((v_984 + vec2<f32>(0.0f, 1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_984 + vec2<f32>(1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_987), v_986.y));
          let v_989 = ((v_9 * 1.29999995231628417969f) + vec2<f32>(17.0f));
          let v_990 = floor(v_989);
          let v_991 = fract(v_989);
          let v_992 = ((v_991 * v_991) * (vec2<f32>(3.0f) - (v_991 * 2.0f)));
          let v_993 = v_992.x;
          let v_994 = (v_988 + (0.34999999403953552246f * mix(mix(fract((sin(dot(v_990, vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_990 + vec2<f32>(1.0f, 0.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_993), mix(fract((sin(dot((v_990 + vec2<f32>(0.0f, 1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_990 + vec2<f32>(1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_993), v_992.y)));
          v_978 = ((vec2<f32>(v_982, (((1.0f - smoothstep(0.05000000074505805969f, 0.40000000596046447754f, v_981)) * smoothstep(0.44999998807907104492f, 0.69999998807907104492f, v_994)) * (1.0f - smoothstep(150.0f, 350.0f, length(v_659))))) * v_57) * WaterFsUniforms.shoreFoam_gustOffset.x);
        }
      }
      let v_995 = v_978;
      let v_996 = (0.40000000596046447754f * v_995.y);
      let v_997 = (v_866 * v_930);
      let v_998 = mix(mix((v_977 * (1.0f - (0.11999999731779098511f * v_995.x))), (vec3<f32>(0.66000002622604370117f, 0.80000001192092895508f, 0.81999999284744262695f) * v_43), vec3<f32>(v_996, v_996, v_996)), v_830, vec3<f32>(v_997, v_997, v_997));
      var v_999 : vec4<f32>;
      switch(0u) {
        default: {
          let v_1000 = smoothstep(0.5f, 1.0f, v_709);
          if ((v_1000 <= 0.0f)) {
            v_999 = vec4<f32>();
            break;
          }
          var v_1001 : f32;
          var v_1002 : vec3<f32>;
          {
            var v_1003 : vec3<f32>;
            v_1003 = vec3<f32>();
            var v_1004 : f32;
            v_1004 = 0.0f;
            var v_1005 : i32;
            v_1005 = -4i;
            loop {
              var v_1006 : vec3<f32>;
              var v_1007 : f32;
              let v_1008 = v_1005;
              let v_1009 = v_1004;
              let v_1010 = v_1003;
              if ((v_1008 <= 10i)) {
                let v_1011 = f32(v_1008);
                let v_1012 = (v_819.y - ((v_1011 * 2.0f) * WaterFsUniforms.objectLives_reflTexel.w));
                var v_1013 : bool;
                if (!((v_1012 < 0.0f))) {
                  v_1013 = (v_1012 > 1.0f);
                } else {
                  v_1013 = true;
                }
                if (v_1013) {
                  v_1006 = v_1010;
                  v_1007 = v_1009;
                  continue;
                }
                let v_1014 = textureSampleLevel(reflectionTexture, reflectionSmp, vec2<f32>(v_819.x, v_1012), 0.0f);
                let v_1015 = ((smoothstep(0.20000000298023223877f, 0.36000001430511474609f, (v_1014.x - v_1014.z)) * smoothstep(0.51999998092651367188f, 0.69999998807907104492f, v_1014.y)) * (1.0f - (abs(v_1011) / select(12.0f, 6.0f, (v_1008 < 0i)))));
                let v_1016 = (v_1015 > v_1009);
                let v_1017 = select(v_1010, v_1014.xyz, vec3<bool>(v_1016, v_1016, v_1016));
                let v_1018 = select(v_1009, v_1015, v_1016);
                v_1006 = v_1017;
                v_1007 = v_1018;
                continue;
              } else {
                v_1001 = v_1009;
                v_1002 = v_1010;
                break;
              }

              continuing {
                let v_1019 = v_1007;
                v_1003 = v_1006;
                v_1004 = v_1019;
                v_1005 = (v_1008 + 1i);
              }
            }
          }
          let v_1020 = v_1002;
          v_999 = vec4<f32>(v_1020.x, v_1020.y, v_1020.z, ((floor((((v_1001 * (mix(0.25f, 1.0f, step(-0.34999999403953552246f, (sin((((v_59 * 1.89999997615814208984f) + (1.39999997615814208984f * sin((v_60 * 0.55000001192092895508f)))) + WaterFsUniforms.detailPhase_wakeAmp_surfScale.x)) + (0.60000002384185791016f * sin((((v_60 * 2.70000004768371582031f) - (v_59 * 0.80000001192092895508f)) + WaterFsUniforms.detailPhase_wakeAmp_surfScale.y)))))) * mix(1.0f, 0.75f, v_62))) * 3.0f) + 0.30000001192092895508f)) * 0.3333333432674407959f) * v_1000));
        }
      }
      let v_1021 = v_999;
      let v_1022 = (v_1021.w * v_818);
      let v_1023 = mix(v_998, v_1021.xyz, vec3<f32>(v_1022, v_1022, v_1022));
      var v_1024 : f32;
      switch(0u) {
        default: {
          if ((WaterFsUniforms.flagsB.x == 0i)) {
            v_1024 = 1.0f;
            break;
          }
          let v_1025 = WaterFsUniforms.sunDirection_waterShadowFloor.w;
          var v_1026 : f32;
          switch(0u) {
            default: {
              let v_1027 = (v_789 * transpose(WaterFsUniforms.lightViewProjection));
              let v_1028 = v_1027.w;
              let v_1029 = (v_1027.xyz / vec3<f32>(v_1028, v_1028, v_1028));
              let v_1030 = v_1029.x;
              let v_1031 = ((v_1030 * 0.5f) + 0.5f);
              let v_1032 = v_1029.y;
              let v_1033 = (0.5f - (v_1032 * 0.5f));
              let v_1034 = v_1029.z;
              let v_1035 = max(abs(v_1030), abs(v_1032));
              var v_1036 : bool;
              if ((v_1031 > 0.0f)) {
                v_1036 = (v_1031 < 1.0f);
              } else {
                v_1036 = false;
              }
              var v_1037 : bool;
              if (v_1036) {
                v_1037 = (v_1033 > 0.0f);
              } else {
                v_1037 = false;
              }
              var v_1038 : bool;
              if (v_1037) {
                v_1038 = (v_1033 < 1.0f);
              } else {
                v_1038 = false;
              }
              var v_1039 : bool;
              if (v_1038) {
                v_1039 = (v_1034 > 0.0f);
              } else {
                v_1039 = false;
              }
              var v_1040 : bool;
              if (v_1039) {
                v_1040 = (v_1034 < 1.0f);
              } else {
                v_1040 = false;
              }
              var v_1041 : f32;
              if (v_1040) {
                v_1041 = select(1.0f, 0.0f, ((v_1034 - 0.00018000000272877514f) > textureSampleLevel(shadowMap, shadowSmp, vec2<f32>(v_1031, v_1033), 0.0f).x));
              } else {
                v_1041 = 1.0f;
              }
              let v_1042 = v_1041;
              if ((WaterFsUniforms.flagsB.y == 0i)) {
                v_1026 = v_1042;
                break;
              }
              let v_1043 = (1.0f - smoothstep(0.69999998807907104492f, 0.94999998807907104492f, v_1035));
              if ((v_1043 >= 1.0f)) {
                v_1026 = v_1042;
                break;
              }
              let v_1044 = (v_789 * transpose(WaterFsUniforms.farLightViewProjection));
              let v_1045 = v_1044.w;
              let v_1046 = (v_1044.xyz / vec3<f32>(v_1045, v_1045, v_1045));
              let v_1047 = v_1046.x;
              let v_1048 = ((v_1047 * 0.5f) + 0.5f);
              let v_1049 = v_1046.y;
              let v_1050 = (0.5f - (v_1049 * 0.5f));
              let v_1051 = v_1046.z;
              var v_1052 : bool;
              if ((v_1048 > 0.0f)) {
                v_1052 = (v_1048 < 1.0f);
              } else {
                v_1052 = false;
              }
              var v_1053 : bool;
              if (v_1052) {
                v_1053 = (v_1050 > 0.0f);
              } else {
                v_1053 = false;
              }
              var v_1054 : bool;
              if (v_1053) {
                v_1054 = (v_1050 < 1.0f);
              } else {
                v_1054 = false;
              }
              var v_1055 : bool;
              if (v_1054) {
                v_1055 = (v_1051 > 0.0f);
              } else {
                v_1055 = false;
              }
              var v_1056 : bool;
              if (v_1055) {
                v_1056 = (v_1051 < 1.0f);
              } else {
                v_1056 = false;
              }
              var v_1057 : f32;
              if (v_1056) {
                v_1057 = mix(select(1.0f, 0.0f, ((v_1051 - 0.00011454545165179297f) > textureSampleLevel(farShadowMap, farShadowSmp, vec2<f32>(v_1048, v_1050), 0.0f).x)), 1.0f, smoothstep(0.80000001192092895508f, 0.98000001907348632812f, max(abs(v_1047), abs(v_1049))));
              } else {
                v_1057 = 1.0f;
              }
              v_1026 = mix(v_1057, v_1042, v_1043);
            }
          }
          v_1024 = mix(v_1025, 1.0f, v_1026);
        }
      }
      let v_1058 = ((v_1023 * v_1024) + v_710);
      v_8 = vec4<f32>(v_1058.x, v_1058.y, v_1058.z, 1.0f);
    }
  }
  v = v_8;
}

@fragment
fn main(@builtin(position) v_1059 : vec4<f32>, @location(1u) v_1060 : vec4<f32>, @location(2u) v_1061 : vec3<f32>, @location(3u) v_1062 : vec3<f32>) -> @location(0u) vec4<f32> {
  main_inner(v_1059, v_1060, v_1061, v_1062);
  return v;
}
