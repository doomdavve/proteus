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
      var v_83 : bool;
      switch(0u) {
        default: {
          let v_84 = (v_15 <= 0.0f);
          if (v_84) {
            v_82 = vec3<f32>(1.0f, 0.0f, 0.0f);
            v_83 = v_84;
            break;
          }
          var v_85 : vec2<f32>;
          var v_86 : vec2<f32>;
          var v_87 : vec2<f32>;
          if (v_16) {
            let v_88 = clamp(((v_9 - WaterFsUniforms.coastRect.xy) * v_15), vec2<f32>(), vec2<f32>(46.99900054931640625f));
            let v_89 = vec2<u32>(v_88);
            let v_90 = fract(v_88);
            let v_91 = ((v_89.y * 48u) + v_89.x);
            let v_92 = (vec2<f32>(0.0f, f32((((WaterFsUniforms.coastNodes[(v_91 / 8u)][((v_91 / 2u) % 4u)] >> ((16u * (v_91 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
            let v_93 = (v_89 + vec2<u32>(1u, 0u));
            let v_94 = ((v_93.y * 48u) + v_93.x);
            let v_95 = (vec2<f32>(0.0f, f32((((WaterFsUniforms.coastNodes[(v_94 / 8u)][((v_94 / 2u) % 4u)] >> ((16u * (v_94 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
            let v_96 = (v_89 + vec2<u32>(0u, 1u));
            let v_97 = ((v_96.y * 48u) + v_96.x);
            let v_98 = (vec2<f32>(0.0f, f32((((WaterFsUniforms.coastNodes[(v_97 / 8u)][((v_97 / 2u) % 4u)] >> ((16u * (v_97 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
            let v_99 = (v_89 + vec2<u32>(1u));
            let v_100 = ((v_99.y * 48u) + v_99.x);
            let v_101 = (vec2<f32>(0.0f, f32((((WaterFsUniforms.coastNodes[(v_100 / 8u)][((v_100 / 2u) % 4u)] >> ((16u * (v_100 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
            let v_102 = v_90.x;
            let v_103 = vec2<f32>(v_102, v_102);
            let v_104 = v_90.y;
            let v_105 = vec2<f32>(v_104, v_104);
            let v_106 = mix(mix(v_92, v_95, v_103), mix(v_98, v_101, v_103), v_105);
            let v_107 = (mix((v_95 - v_92), (v_101 - v_98), v_105) * v_15);
            v_85 = (mix((v_98 - v_92), (v_101 - v_95), v_103) * v_15);
            v_86 = v_107;
            v_87 = v_106;
          } else {
            v_85 = vec2<f32>();
            v_86 = vec2<f32>();
            v_87 = vec2<f32>(1.0f, 0.0f);
          }
          let v_108 = v_87;
          let v_109 = v_86;
          let v_110 = v_85;
          let v_111 = clamp((4.0f * (1.0f - (v_108.y * 0.20000000298023223877f))), 0.0f, 1.0f);
          var v_112 : bool;
          if ((v_111 > 0.0f)) {
            v_112 = (v_111 < 1.0f);
          } else {
            v_112 = false;
          }
          var v_113 : f32;
          if (v_112) {
            v_113 = ((-4.80000019073486328125f * v_111) * (1.0f - v_111));
          } else {
            v_113 = 0.0f;
          }
          let v_114 = v_113;
          v_82 = vec3<f32>(((v_111 * v_111) * (3.0f - (2.0f * v_111))), (v_114 * v_109.y), (v_114 * v_110.y));
          v_83 = v_84;
        }
      }
      let v_115 = v_83;
      let v_116 = v_82;
      var v_117 : vec4<f32>;
      switch(0u) {
        default: {
          let v_118 = WaterFsUniforms.vesselShape.x;
          var v_119 : bool;
          if (!((v_118 < 0.0f))) {
            v_119 = (WaterFsUniforms.vesselMotion.y <= 0.0f);
          } else {
            v_119 = true;
          }
          if (v_119) {
            v_117 = vec4<f32>();
            break;
          }
          let v_120 = WaterFsUniforms.vesselOrigin;
          let v_121 = (v_9 - v_120.xy);
          let v_122 = vec2<f32>(-(WaterFsUniforms.vesselOrigin.w), WaterFsUniforms.vesselOrigin.z);
          let v_123 = v_120.zw;
          let v_124 = dot(v_121, v_123);
          let v_125 = WaterFsUniforms.vesselMotion.x;
          let v_126 = (v_124 / v_125);
          let v_127 = (v_118 - v_126);
          var v_128 : bool;
          if (!((v_126 <= 0.0f))) {
            v_128 = (v_126 >= WaterFsUniforms.vesselMotion.z);
          } else {
            v_128 = true;
          }
          var v_129 : bool;
          if (!(v_128)) {
            v_129 = (v_127 <= 0.0f);
          } else {
            v_129 = true;
          }
          var v_130 : bool;
          if (!(v_129)) {
            v_130 = (v_127 >= WaterFsUniforms.vesselMotion.w);
          } else {
            v_130 = true;
          }
          if (v_130) {
            v_117 = vec4<f32>();
            break;
          }
          let v_131 = dot(v_121, v_122);
          let v_132 = sqrt(((v_131 * v_131) + 4.0f));
          let v_133 = WaterFsUniforms.vesselShape.z;
          let v_134 = (v_132 - (v_133 * v_127));
          let v_135 = abs(v_134);
          let v_136 = WaterFsUniforms.vesselShape.w;
          if ((v_135 >= v_136)) {
            v_117 = vec4<f32>();
            break;
          }
          let v_137 = WaterFsUniforms.vesselShape.y;
          let v_138 = (v_136 * v_136);
          let v_139 = (1.0f - ((v_134 * v_134) / v_138));
          let v_140 = ((6.28318548202514648438f / v_137) * v_134);
          let v_141 = cos(v_140);
          let v_142 = (((v_141 * v_139) * v_139) * v_139);
          let v_143 = (v_139 * (v_139 * ((((-6.28318548202514648438f / v_137) * sin(v_140)) * v_139) - (((v_141 * 6.0f) * v_134) / v_138))));
          let v_144 = WaterFsUniforms.vesselMotion.z;
          let v_145 = sin(((3.14159274101257324219f * v_126) / v_144));
          let v_146 = WaterFsUniforms.vesselMotion.w;
          let v_147 = sin(((3.14159274101257324219f * v_127) / v_146));
          let v_148 = (v_145 * v_145);
          let v_149 = (v_147 * v_147);
          let v_150 = ((3.14159274101257324219f / v_144) * sin(((6.28318548202514648438f * v_126) / v_144)));
          let v_151 = (v_148 * v_149);
          let v_152 = (v_151 * v_143);
          let v_153 = ((v_123 * (((((v_150 * v_149) - (v_148 * ((3.14159274101257324219f / v_146) * sin(((6.28318548202514648438f * v_127) / v_146))))) * v_142) + (v_152 * v_133)) / v_125)) + (v_122 * ((v_152 * v_131) / v_132)));
          v_117 = (vec4<f32>((v_151 * v_142), v_153.x, v_153.y, 0.0f) * WaterFsUniforms.vesselMotion.y);
        }
      }
      let v_154 = v_117;
      var v_155 : vec4<f32>;
      var v_156 : f32;
      switch(0u) {
        default: {
          let v_157 = WaterFsUniforms.stormArea.z;
          var v_158 : bool;
          if (!((v_157 <= 0.0f))) {
            v_158 = (WaterFsUniforms.stormArea.w <= 0.0f);
          } else {
            v_158 = true;
          }
          if (v_158) {
            v_155 = vec4<f32>();
            v_156 = v_157;
            break;
          }
          let v_159 = (v_9 - WaterFsUniforms.stormArea.xy);
          let v_160 = (v_157 * v_157);
          let v_161 = (dot(v_159, v_159) / v_160);
          if ((v_161 >= 1.0f)) {
            v_155 = vec4<f32>();
            v_156 = v_157;
            break;
          }
          let v_162 = (1.0f - v_161);
          let v_163 = ((v_162 * v_162) * v_162);
          v_5 = array<vec2<f32>, 4u>(vec2<f32>(-0.27000001072883605957f, -0.31999999284744262695f), vec2<f32>(-0.37999999523162841797f, -0.25999999046325683594f), vec2<f32>(-0.15999999642372131348f, -0.30000001192092895508f), vec2<f32>(-0.46999999880790710449f, -0.18000000715255737305f));
          v_6 = array<f32, 4u>(0.80000001192092895508f, 0.40000000596046447754f, 0.21999999880790710449f, 0.11999999731779098511f);
          v_7 = array<f32, 4u>(0.0f, 1.10000002384185791016f, 2.70000004768371582031f, 4.19999980926513671875f);
          let v_164 = (dot(v_159, vec2<f32>(-0.01300000026822090149f, 0.01700000092387199402f)) - WaterFsUniforms.stormMotion.z);
          var v_165 : vec4<f32>;
          {
            var v_166 : vec4<f32>;
            v_166 = vec4<f32>();
            var v_167 : i32;
            v_167 = 0i;
            loop {
              let v_168 = v_167;
              let v_169 = v_166;
              if ((v_168 < 4i)) {
                continue;
              } else {
                v_165 = v_169;
                break;
              }

              continuing {
                let v_170 = &(v_7[v_168]);
                let v_171 = (v_164 + (*(v_170) * 0.73000001907348632812f));
                let v_172 = (0.85000002384185791016f * cos(v_171));
                let v_173 = &(v_5[v_168]);
                let v_174 = (((dot(v_159, *(v_173)) + (0.85000002384185791016f * sin(v_171))) + *(v_170)) - WaterFsUniforms.stormPhase[v_168]);
                let v_175 = (WaterFsUniforms.stormArea.w * v_6[v_168]);
                let v_176 = ((2.0f * v_174) + 0.40000000596046447754f);
                let v_177 = (v_175 * (sin(v_174) + (0.11999999731779098511f * sin(v_176))));
                let v_178 = (v_175 * (cos(v_174) + (0.23999999463558197021f * cos(v_176))));
                let v_179 = ((((v_159 * ((-6.0f * v_162) * v_162)) / vec2<f32>(v_160, v_160)) * v_177) + ((*(v_173) + (vec2<f32>(-0.01300000026822090149f, 0.01700000092387199402f) * v_172)) * (v_163 * v_178)));
                v_166 = (v_169 + vec4<f32>((v_163 * v_177), v_179.x, v_179.y, 0.0f));
                v_167 = (v_168 + 1i);
              }
            }
          }
          v_155 = v_165;
          v_156 = v_157;
        }
      }
      let v_180 = v_156;
      let v_181 = v_155;
      var v_182 : vec4<f32>;
      {
        var v_183 : vec4<f32>;
        v_183 = vec4<f32>();
        var v_184 : i32;
        v_184 = 0i;
        loop {
          var v_185 : vec4<f32>;
          let v_186 = v_184;
          let v_187 = v_183;
          if ((v_186 < 4i)) {
            let v_188 = WaterFsUniforms.radialOrigin[v_186];
            let v_189 = v_188.w;
            if ((v_189 <= 0.0f)) {
              v_185 = v_187;
              continue;
            }
            let v_190 = (v_9 - v_188.xy);
            let v_191 = length(v_190);
            let v_192 = v_188.z;
            let v_193 = (v_191 - v_192);
            let v_194 = (v_193 * 0.5f);
            if ((abs(v_194) >= 1.0f)) {
              v_185 = v_187;
              continue;
            }
            let v_195 = (1.0f - (0.25f * (v_193 * v_193)));
            let v_196 = (1.0f - (v_192 / WaterFsUniforms.radialMotion[v_186].y));
            var v_197 : vec2<f32>;
            if ((v_191 > 0.00000999999974737875f)) {
              v_197 = ((v_190 * (((((-2.0f * v_189) * v_196) * v_196) * v_194) * v_195)) / vec2<f32>(v_191, v_191));
            } else {
              v_197 = vec2<f32>();
            }
            let v_198 = v_197;
            v_185 = (v_187 + vec4<f32>(((((v_189 * v_196) * v_196) * v_195) * v_195), v_198.x, v_198.y, 0.0f));
            continue;
          } else {
            v_182 = v_187;
            break;
          }

          continuing {
            v_183 = v_185;
            v_184 = (v_186 + 1i);
          }
        }
      }
      let v_199 = v_182;
      let v_200 = v_154.x;
      let v_201 = v_116.x;
      let v_202 = (v_200 * v_201);
      let v_203 = v_116.yz;
      let v_204 = ((v_154.yz * v_201) + (v_203 * v_200));
      let v_205 = v_204.x;
      let v_206 = v_204.y;
      let v_207 = v_181.x;
      let v_208 = (v_207 * v_201);
      let v_209 = ((v_181.yz * v_201) + (v_203 * v_207));
      let v_210 = v_209.x;
      let v_211 = v_209.y;
      let v_212 = v_199.x;
      let v_213 = (v_212 * v_201);
      let v_214 = ((v_199.yz * v_201) + (v_203 * v_212));
      let v_215 = v_214.x;
      let v_216 = v_214.y;
      let v_217 = WaterFsUniforms.flagsA.z;
      let v_218 = (v_13 != 0i);
      var v_219 : vec3<f32>;
      var v_220 : vec3<f32>;
      var v_221 : f32;
      var v_222 : f32;
      var v_223 : vec3<f32>;
      if (v_218) {
        var v_224 : vec3<f32>;
        switch(0u) {
          default: {
            if (v_36) {
              var v_225 : vec2<f32>;
              var v_226 : vec2<f32>;
              var v_227 : vec2<f32>;
              if (v_16) {
                let v_228 = clamp(((v_9 - WaterFsUniforms.coastRect.xy) * v_15), vec2<f32>(), vec2<f32>(46.99900054931640625f));
                let v_229 = vec2<u32>(v_228);
                let v_230 = fract(v_228);
                let v_231 = ((v_229.y * 48u) + v_229.x);
                let v_232 = (WaterFsUniforms.coastNodes[(v_231 / 8u)][((v_231 / 2u) % 4u)] >> ((16u * (v_231 % 2u)) & 31u));
                let v_233 = (vec2<f32>(f32((v_232 & 255u)), f32(((v_232 >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                let v_234 = (v_229 + vec2<u32>(1u, 0u));
                let v_235 = ((v_234.y * 48u) + v_234.x);
                let v_236 = (WaterFsUniforms.coastNodes[(v_235 / 8u)][((v_235 / 2u) % 4u)] >> ((16u * (v_235 % 2u)) & 31u));
                let v_237 = (vec2<f32>(f32((v_236 & 255u)), f32(((v_236 >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                let v_238 = (v_229 + vec2<u32>(0u, 1u));
                let v_239 = ((v_238.y * 48u) + v_238.x);
                let v_240 = (WaterFsUniforms.coastNodes[(v_239 / 8u)][((v_239 / 2u) % 4u)] >> ((16u * (v_239 % 2u)) & 31u));
                let v_241 = (vec2<f32>(f32((v_240 & 255u)), f32(((v_240 >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                let v_242 = (v_229 + vec2<u32>(1u));
                let v_243 = ((v_242.y * 48u) + v_242.x);
                let v_244 = (WaterFsUniforms.coastNodes[(v_243 / 8u)][((v_243 / 2u) % 4u)] >> ((16u * (v_243 % 2u)) & 31u));
                let v_245 = (vec2<f32>(f32((v_244 & 255u)), f32(((v_244 >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                let v_246 = v_230.x;
                let v_247 = vec2<f32>(v_246, v_246);
                let v_248 = v_230.y;
                let v_249 = vec2<f32>(v_248, v_248);
                let v_250 = mix(mix(v_233, v_237, v_247), mix(v_241, v_245, v_247), v_249);
                let v_251 = (mix((v_237 - v_233), (v_245 - v_241), v_249) * v_15);
                v_225 = (mix((v_241 - v_233), (v_245 - v_237), v_247) * v_15);
                v_226 = v_251;
                v_227 = v_250;
              } else {
                v_225 = vec2<f32>();
                v_226 = vec2<f32>();
                v_227 = vec2<f32>(1.0f, 0.0f);
              }
              let v_252 = v_227;
              let v_253 = v_226;
              let v_254 = v_225;
              let v_255 = WaterFsUniforms.waveParameters[0i];
              let v_256 = normalize(v_255.xy);
              let v_257 = v_252.y;
              let v_258 = (v_9 + (v_256 * v_257));
              var v_259 : vec3<f32>;
              {
                var v_260 : vec3<f32>;
                v_260 = vec3<f32>();
                var v_261 : i32;
                v_261 = 0i;
                loop {
                  let v_262 = v_261;
                  let v_263 = v_260;
                  if ((v_262 < 10i)) {
                    continue;
                  } else {
                    v_259 = v_263;
                    break;
                  }

                  continuing {
                    let v_264 = WaterFsUniforms.waveParameters[v_262];
                    let v_265 = v_264.xy;
                    let v_266 = (dot(v_265, v_258) - v_264.w);
                    let v_267 = sin(v_266);
                    let v_268 = v_264.z;
                    let v_269 = (length(v_265) * v_268);
                    let v_270 = (v_265 * ((v_268 * cos(v_266)) * (1.0f + ((2.0f * v_269) * v_267))));
                    v_260 = (v_263 + vec3<f32>((v_268 * (v_267 + (v_269 * ((v_267 * v_267) - 0.5f)))), v_270.x, v_270.y));
                    v_261 = (v_262 + 1i);
                  }
                }
              }
              let v_271 = v_259;
              let v_272 = vec2<f32>(v_253.y, v_254.y);
              let v_273 = v_271.yz;
              let v_274 = v_252.x;
              let v_275 = vec2<f32>(v_253.x, v_254.x);
              let v_276 = v_271.x;
              let v_277 = (v_276 * v_274);
              var v_278 : vec3<f32> = vec3<f32>(v_271.x, (((((v_273 + (v_272 * dot(v_273, v_256)))).xy * v_274) + (v_275 * v_276))).xy);
              v_278.x = v_277;
              let v_279 = v_278;
              let v_280 = clamp(((v_274 - 0.20000000298023223877f) * 2.08333325386047363281f), 0.0f, 1.0f);
              let v_281 = ((v_280 * v_280) * (3.0f - (2.0f * v_280)));
              var v_282 : bool;
              if ((v_280 > 0.0f)) {
                v_282 = (v_280 < 1.0f);
              } else {
                v_282 = false;
              }
              var v_283 : f32;
              if (v_282) {
                v_283 = (((6.0f * v_280) * (1.0f - v_280)) * 2.08333325386047363281f);
              } else {
                v_283 = 0.0f;
              }
              let v_284 = v_283;
              let v_285 = clamp((v_257 * 0.40000000596046447754f), 0.0f, 1.0f);
              let v_286 = ((v_285 * v_285) * (3.0f - (2.0f * v_285)));
              var v_287 : bool;
              if ((v_285 > 0.0f)) {
                v_287 = (v_285 < 1.0f);
              } else {
                v_287 = false;
              }
              var v_288 : f32;
              if (v_287) {
                v_288 = (((6.0f * v_285) * (1.0f - v_285)) * 0.40000000596046447754f);
              } else {
                v_288 = 0.0f;
              }
              let v_289 = v_288;
              let v_290 = (v_281 * v_286);
              var v_291 : vec3<f32>;
              if ((v_290 > 0.0f)) {
                let v_292 = vec2<f32>((-1.0f * v_255.x), (-1.0f * v_255.y));
                let v_293 = (v_255.z * 0.18000000715255737305f);
                let v_294 = ((dot(v_292, v_258) - v_255.w) + 1.10000002384185791016f);
                let v_295 = (v_293 * sin(v_294));
                let v_296 = (v_292 * (v_293 * cos(v_294)));
                let v_297 = WaterFsUniforms.waveParameters[3i];
                let v_298 = v_297.x;
                let v_299 = v_297.y;
                let v_300 = vec2<f32>(((-0.92718398571014404297f * v_298) - (0.37460699677467346191f * v_299)), ((0.37460699677467346191f * v_298) + (-0.92718398571014404297f * v_299)));
                let v_301 = (v_297.z * 0.28000000119209289551f);
                let v_302 = ((dot(v_300, v_258) - v_297.w) + 2.5f);
                let v_303 = (v_301 * sin(v_302));
                let v_304 = (v_300 * (v_301 * cos(v_302)));
                let v_305 = WaterFsUniforms.waveParameters[5i];
                let v_306 = v_305.x;
                let v_307 = v_305.y;
                let v_308 = vec2<f32>(((-0.90630799531936645508f * v_306) - (-0.42261800169944763184f * v_307)), ((-0.42261800169944763184f * v_306) + (-0.90630799531936645508f * v_307)));
                let v_309 = (v_305.z * 0.37999999523162841797f);
                let v_310 = ((dot(v_308, v_258) - v_305.w) + 4.0f);
                let v_311 = (v_309 * sin(v_310));
                let v_312 = (v_308 * (v_309 * cos(v_310)));
                let v_313 = WaterFsUniforms.waveParameters[7i];
                let v_314 = v_313.x;
                let v_315 = v_313.y;
                let v_316 = vec2<f32>(((-0.97029602527618408203f * v_314) - (0.24192200601100921631f * v_315)), ((0.24192200601100921631f * v_314) + (-0.97029602527618408203f * v_315)));
                let v_317 = (v_313.z * 0.55000001192092895508f);
                let v_318 = ((dot(v_316, v_258) - v_313.w) + 0.69999998807907104492f);
                let v_319 = (v_317 * sin(v_318));
                let v_320 = (v_316 * (v_317 * cos(v_318)));
                let v_321 = (((vec3<f32>(v_295, v_296.x, v_296.y) + vec3<f32>(v_303, v_304.x, v_304.y)) + vec3<f32>(v_311, v_312.x, v_312.y)) + vec3<f32>(v_319, v_320.x, v_320.y));
                let v_322 = v_321.yz;
                let v_323 = (v_322 + (v_272 * dot(v_322, v_256)));
                let v_324 = v_321.x;
                var v_325 : vec3<f32> = v_279;
                v_325.x = (v_277 + (v_290 * v_324));
                let v_326 = v_325;
                v_291 = vec3<f32>(v_326.x, ((v_326.yz + ((v_323.xy * v_290) + (((v_275 * (v_284 * v_286)) + (v_272 * (v_281 * v_289))) * v_324)))).xy);
              } else {
                v_291 = v_279;
              }
              v_224 = v_291;
              break;
            }
            var v_327 : vec3<f32>;
            {
              var v_328 : vec3<f32>;
              v_328 = vec3<f32>();
              var v_329 : i32;
              v_329 = 0i;
              loop {
                var v_330 : vec3<f32>;
                let v_331 = v_329;
                let v_332 = v_328;
                if ((v_331 < 3i)) {
                  let v_333 = WaterFsUniforms.waveParameters[v_331];
                  var v_334 : f32;
                  if ((v_217 != 0i)) {
                    v_334 = (1.0f - smoothstep(0.64999997615814208984f, 2.5f, (length(v_333.xy) * v_10)));
                  } else {
                    v_334 = 1.0f;
                  }
                  let v_335 = v_334;
                  let v_336 = v_333.xy;
                  let v_337 = (dot(v_336, v_9) - v_333.w);
                  let v_338 = v_333.z;
                  let v_339 = (v_336 * ((v_338 * cos(v_337)) * v_335));
                  v_330 = (v_332 + vec3<f32>((v_338 * sin(v_337)), v_339.x, v_339.y));
                  continue;
                } else {
                  v_327 = v_332;
                  break;
                }

                continuing {
                  v_328 = v_330;
                  v_329 = (v_331 + 1i);
                }
              }
            }
            v_224 = v_327;
          }
        }
        let v_340 = v_224;
        var v_341 : f32;
        if (v_36) {
          var v_342 : f32;
          switch(0u) {
            default: {
              let v_343 = normalize(WaterFsUniforms.waveParameters[0i].xy);
              let v_344 = dot(v_340.yz, v_343);
              let v_345 = vec2<f32>(dot(v_9, v_343), dot(v_9, vec2<f32>(-(v_343.y), v_343.x)));
              let v_346 = (v_345 * vec2<f32>(0.69999998807907104492f, 0.37000000476837158203f));
              let v_347 = floor(v_346);
              let v_348 = fract(v_346);
              let v_349 = ((v_348 * v_348) * (vec2<f32>(3.0f) - (v_348 * 2.0f)));
              let v_350 = v_349.x;
              let v_351 = mix(mix(fract((sin(dot(v_347, vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_347 + vec2<f32>(1.0f, 0.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_350), mix(fract((sin(dot((v_347 + vec2<f32>(0.0f, 1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_347 + vec2<f32>(1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_350), v_349.y);
              let v_352 = (v_345 * vec2<f32>(3.09999990463256835938f, 1.79999995231628417969f));
              let v_353 = floor(v_352);
              let v_354 = fract(v_352);
              let v_355 = ((v_354 * v_354) * (vec2<f32>(3.0f) - (v_354 * 2.0f)));
              let v_356 = v_355.x;
              let v_357 = mix(mix(fract((sin(dot(v_353, vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_353 + vec2<f32>(1.0f, 0.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_356), mix(fract((sin(dot((v_353 + vec2<f32>(0.0f, 1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_353 + vec2<f32>(1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_356), v_355.y);
              let v_358 = smoothstep(0.17000000178813934326f, 0.38999998569488525391f, ((0.18000000715255737305f * (v_351 - 0.5f)) - v_344));
              let v_359 = smoothstep(0.30000001192092895508f, 0.77999997138977050781f, ((0.55000001192092895508f * v_351) + (0.44999998807907104492f * v_357)));
              let v_360 = ((smoothstep(0.60000002384185791016f, 1.70000004768371582031f, v_340.x) * v_358) * v_359);
              if (v_115) {
                v_342 = v_360;
                break;
              }
              var v_361 : vec2<f32>;
              if (v_16) {
                let v_362 = clamp(((v_9 - WaterFsUniforms.coastRect.xy) * v_15), vec2<f32>(), vec2<f32>(46.99900054931640625f));
                let v_363 = vec2<u32>(v_362);
                let v_364 = fract(v_362);
                let v_365 = ((v_363.y * 48u) + v_363.x);
                let v_366 = (vec2<f32>(0.0f, f32((((WaterFsUniforms.coastNodes[(v_365 / 8u)][((v_365 / 2u) % 4u)] >> ((16u * (v_365 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                let v_367 = (v_363 + vec2<u32>(1u, 0u));
                let v_368 = ((v_367.y * 48u) + v_367.x);
                let v_369 = (vec2<f32>(0.0f, f32((((WaterFsUniforms.coastNodes[(v_368 / 8u)][((v_368 / 2u) % 4u)] >> ((16u * (v_368 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                let v_370 = (v_363 + vec2<u32>(0u, 1u));
                let v_371 = ((v_370.y * 48u) + v_370.x);
                let v_372 = (vec2<f32>(0.0f, f32((((WaterFsUniforms.coastNodes[(v_371 / 8u)][((v_371 / 2u) % 4u)] >> ((16u * (v_371 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                let v_373 = (v_363 + vec2<u32>(1u));
                let v_374 = ((v_373.y * 48u) + v_373.x);
                let v_375 = (vec2<f32>(0.0f, f32((((WaterFsUniforms.coastNodes[(v_374 / 8u)][((v_374 / 2u) % 4u)] >> ((16u * (v_374 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                let v_376 = v_364.x;
                let v_377 = vec2<f32>(v_376, v_376);
                let v_378 = v_364.y;
                v_361 = mix(mix(v_366, v_369, v_377), mix(v_372, v_375, v_377), vec2<f32>(v_378, v_378));
              } else {
                v_361 = vec2<f32>(1.0f, 0.0f);
              }
              if ((v_361.y <= 0.25f)) {
                v_342 = v_360;
                break;
              }
              var v_379 : f32;
              switch(0u) {
                default: {
                  if (v_115) {
                    v_379 = 1.0f;
                    break;
                  }
                  var v_380 : vec2<f32>;
                  if (v_16) {
                    let v_381 = clamp(((v_9 - WaterFsUniforms.coastRect.xy) * v_15), vec2<f32>(), vec2<f32>(46.99900054931640625f));
                    let v_382 = vec2<u32>(v_381);
                    let v_383 = fract(v_381);
                    let v_384 = ((v_382.y * 48u) + v_382.x);
                    let v_385 = (vec2<f32>(f32(((WaterFsUniforms.coastNodes[(v_384 / 8u)][((v_384 / 2u) % 4u)] >> ((16u * (v_384 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                    let v_386 = (v_382 + vec2<u32>(1u, 0u));
                    let v_387 = ((v_386.y * 48u) + v_386.x);
                    let v_388 = (vec2<f32>(f32(((WaterFsUniforms.coastNodes[(v_387 / 8u)][((v_387 / 2u) % 4u)] >> ((16u * (v_387 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                    let v_389 = (v_382 + vec2<u32>(0u, 1u));
                    let v_390 = ((v_389.y * 48u) + v_389.x);
                    let v_391 = (vec2<f32>(f32(((WaterFsUniforms.coastNodes[(v_390 / 8u)][((v_390 / 2u) % 4u)] >> ((16u * (v_390 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                    let v_392 = (v_382 + vec2<u32>(1u));
                    let v_393 = ((v_392.y * 48u) + v_392.x);
                    let v_394 = (vec2<f32>(f32(((WaterFsUniforms.coastNodes[(v_393 / 8u)][((v_393 / 2u) % 4u)] >> ((16u * (v_393 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                    let v_395 = v_383.x;
                    let v_396 = vec2<f32>(v_395, v_395);
                    let v_397 = v_383.y;
                    v_380 = mix(mix(v_385, v_388, v_396), mix(v_391, v_394, v_396), vec2<f32>(v_397, v_397));
                  } else {
                    v_380 = vec2<f32>(1.0f, 0.0f);
                  }
                  let v_398 = v_380;
                  var v_399 : vec2<f32>;
                  if (v_16) {
                    let v_400 = clamp((((v_9 - (v_343 * 18.0f)) - WaterFsUniforms.coastRect.xy) * v_15), vec2<f32>(), vec2<f32>(46.99900054931640625f));
                    let v_401 = vec2<u32>(v_400);
                    let v_402 = fract(v_400);
                    let v_403 = ((v_401.y * 48u) + v_401.x);
                    let v_404 = (vec2<f32>(f32(((WaterFsUniforms.coastNodes[(v_403 / 8u)][((v_403 / 2u) % 4u)] >> ((16u * (v_403 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                    let v_405 = (v_401 + vec2<u32>(1u, 0u));
                    let v_406 = ((v_405.y * 48u) + v_405.x);
                    let v_407 = (vec2<f32>(f32(((WaterFsUniforms.coastNodes[(v_406 / 8u)][((v_406 / 2u) % 4u)] >> ((16u * (v_406 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                    let v_408 = (v_401 + vec2<u32>(0u, 1u));
                    let v_409 = ((v_408.y * 48u) + v_408.x);
                    let v_410 = (vec2<f32>(f32(((WaterFsUniforms.coastNodes[(v_409 / 8u)][((v_409 / 2u) % 4u)] >> ((16u * (v_409 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                    let v_411 = (v_401 + vec2<u32>(1u));
                    let v_412 = ((v_411.y * 48u) + v_411.x);
                    let v_413 = (vec2<f32>(f32(((WaterFsUniforms.coastNodes[(v_412 / 8u)][((v_412 / 2u) % 4u)] >> ((16u * (v_412 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                    let v_414 = v_402.x;
                    let v_415 = vec2<f32>(v_414, v_414);
                    let v_416 = v_402.y;
                    v_399 = mix(mix(v_404, v_407, v_415), mix(v_410, v_413, v_415), vec2<f32>(v_416, v_416));
                  } else {
                    v_399 = vec2<f32>(1.0f, 0.0f);
                  }
                  let v_417 = v_399;
                  var v_418 : vec2<f32>;
                  if (v_16) {
                    let v_419 = clamp((((v_9 - (v_343 * 30.0f)) - WaterFsUniforms.coastRect.xy) * v_15), vec2<f32>(), vec2<f32>(46.99900054931640625f));
                    let v_420 = vec2<u32>(v_419);
                    let v_421 = fract(v_419);
                    let v_422 = ((v_420.y * 48u) + v_420.x);
                    let v_423 = (vec2<f32>(f32(((WaterFsUniforms.coastNodes[(v_422 / 8u)][((v_422 / 2u) % 4u)] >> ((16u * (v_422 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                    let v_424 = (v_420 + vec2<u32>(1u, 0u));
                    let v_425 = ((v_424.y * 48u) + v_424.x);
                    let v_426 = (vec2<f32>(f32(((WaterFsUniforms.coastNodes[(v_425 / 8u)][((v_425 / 2u) % 4u)] >> ((16u * (v_425 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                    let v_427 = (v_420 + vec2<u32>(0u, 1u));
                    let v_428 = ((v_427.y * 48u) + v_427.x);
                    let v_429 = (vec2<f32>(f32(((WaterFsUniforms.coastNodes[(v_428 / 8u)][((v_428 / 2u) % 4u)] >> ((16u * (v_428 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                    let v_430 = (v_420 + vec2<u32>(1u));
                    let v_431 = ((v_430.y * 48u) + v_430.x);
                    let v_432 = (vec2<f32>(f32(((WaterFsUniforms.coastNodes[(v_431 / 8u)][((v_431 / 2u) % 4u)] >> ((16u * (v_431 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                    let v_433 = v_421.x;
                    let v_434 = vec2<f32>(v_433, v_433);
                    let v_435 = v_421.y;
                    v_418 = mix(mix(v_423, v_426, v_434), mix(v_429, v_432, v_434), vec2<f32>(v_435, v_435));
                  } else {
                    v_418 = vec2<f32>(1.0f, 0.0f);
                  }
                  let v_436 = v_418;
                  let v_437 = (smoothstep(0.10000000149011611938f, 0.41999998688697814941f, v_417.x) * smoothstep(0.34999999403953552246f, 0.80000001192092895508f, v_436.x));
                  v_379 = max(smoothstep(0.28000000119209289551f, 0.72000002861022949219f, v_398.x), v_437);
                }
              }
              let v_438 = v_379;
              if ((v_438 <= 0.00499999988824129105f)) {
                v_342 = v_360;
                break;
              }
              var v_439 : vec2<f32>;
              var v_440 : vec2<f32>;
              var v_441 : vec2<f32>;
              if (v_16) {
                let v_442 = clamp(((v_9 - WaterFsUniforms.coastRect.xy) * v_15), vec2<f32>(), vec2<f32>(46.99900054931640625f));
                let v_443 = vec2<u32>(v_442);
                let v_444 = fract(v_442);
                let v_445 = ((v_443.y * 48u) + v_443.x);
                let v_446 = (vec2<f32>(0.0f, f32((((WaterFsUniforms.coastNodes[(v_445 / 8u)][((v_445 / 2u) % 4u)] >> ((16u * (v_445 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                let v_447 = (v_443 + vec2<u32>(1u, 0u));
                let v_448 = ((v_447.y * 48u) + v_447.x);
                let v_449 = (vec2<f32>(0.0f, f32((((WaterFsUniforms.coastNodes[(v_448 / 8u)][((v_448 / 2u) % 4u)] >> ((16u * (v_448 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                let v_450 = (v_443 + vec2<u32>(0u, 1u));
                let v_451 = ((v_450.y * 48u) + v_450.x);
                let v_452 = (vec2<f32>(0.0f, f32((((WaterFsUniforms.coastNodes[(v_451 / 8u)][((v_451 / 2u) % 4u)] >> ((16u * (v_451 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                let v_453 = (v_443 + vec2<u32>(1u));
                let v_454 = ((v_453.y * 48u) + v_453.x);
                let v_455 = (vec2<f32>(0.0f, f32((((WaterFsUniforms.coastNodes[(v_454 / 8u)][((v_454 / 2u) % 4u)] >> ((16u * (v_454 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                let v_456 = v_444.x;
                let v_457 = vec2<f32>(v_456, v_456);
                let v_458 = v_444.y;
                let v_459 = vec2<f32>(v_458, v_458);
                let v_460 = mix(mix(v_446, v_449, v_457), mix(v_452, v_455, v_457), v_459);
                let v_461 = (mix((v_449 - v_446), (v_455 - v_452), v_459) * v_15);
                v_439 = (mix((v_452 - v_446), (v_455 - v_449), v_457) * v_15);
                v_440 = v_461;
                v_441 = v_460;
              } else {
                v_439 = vec2<f32>();
                v_440 = vec2<f32>();
                v_441 = vec2<f32>(1.0f, 0.0f);
              }
              let v_462 = v_441;
              let v_463 = v_440;
              let v_464 = v_439;
              let v_465 = v_462.y;
              var v_466 : vec3<f32>;
              {
                var v_467 : vec3<f32>;
                v_467 = vec3<f32>();
                var v_468 : i32;
                v_468 = 0i;
                loop {
                  let v_469 = v_468;
                  let v_470 = v_467;
                  if ((v_469 < 10i)) {
                    continue;
                  } else {
                    v_466 = v_470;
                    break;
                  }

                  continuing {
                    let v_471 = WaterFsUniforms.waveParameters[v_469];
                    let v_472 = v_471.xy;
                    let v_473 = (dot(v_472, (v_9 + (v_343 * v_465))) - v_471.w);
                    let v_474 = sin(v_473);
                    let v_475 = v_471.z;
                    let v_476 = (length(v_472) * v_475);
                    let v_477 = (v_472 * ((v_475 * cos(v_473)) * (1.0f + ((2.0f * v_476) * v_474))));
                    v_467 = (v_470 + vec3<f32>((v_475 * (v_474 + (v_476 * ((v_474 * v_474) - 0.5f)))), v_477.x, v_477.y));
                    v_468 = (v_469 + 1i);
                  }
                }
              }
              let v_478 = v_466;
              let v_479 = v_478.yz;
              let v_480 = dot(((v_479 + (vec2<f32>(v_463.y, v_464.y) * dot(v_479, v_343)))).xy, v_343);
              let v_481 = (v_345 * vec2<f32>(0.85000002384185791016f, 0.41999998688697814941f));
              let v_482 = floor(v_481);
              let v_483 = fract(v_481);
              let v_484 = ((v_483 * v_483) * (vec2<f32>(3.0f) - (v_483 * 2.0f)));
              let v_485 = v_484.x;
              let v_486 = mix(mix(fract((sin(dot(v_482, vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_482 + vec2<f32>(1.0f, 0.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_485), mix(fract((sin(dot((v_482 + vec2<f32>(0.0f, 1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_482 + vec2<f32>(1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_485), v_484.y);
              let v_487 = (v_345 * vec2<f32>(3.59999990463256835938f, 2.20000004768371582031f));
              let v_488 = floor(v_487);
              let v_489 = fract(v_487);
              let v_490 = ((v_489 * v_489) * (vec2<f32>(3.0f) - (v_489 * 2.0f)));
              let v_491 = v_490.x;
              let v_492 = smoothstep(0.23999999463558197021f, 0.74000000953674316406f, ((0.55000001192092895508f * v_486) + (0.44999998807907104492f * mix(mix(fract((sin(dot(v_488, vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_488 + vec2<f32>(1.0f, 0.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_491), mix(fract((sin(dot((v_488 + vec2<f32>(0.0f, 1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_488 + vec2<f32>(1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_491), v_490.y))));
              let v_493 = (smoothstep(0.34999999403953552246f, 4.19999980926513671875f, v_465) * v_438);
              let v_494 = (v_486 - 0.5f);
              let v_495 = smoothstep(0.09000000357627868652f, 0.30000001192092895508f, ((0.15999999642372131348f * v_494) - v_480));
              let v_496 = v_478.x;
              v_342 = max(v_360, max((((v_493 * v_495) * smoothstep(0.21999999880790710449f, 1.04999995231628417969f, v_496)) * v_492), ((((smoothstep(3.79999995231628417969f, 4.94999980926513671875f, v_465) * v_438) * smoothstep(-0.28000000119209289551f, 0.55000001192092895508f, (v_496 + (0.23999999463558197021f * v_494)))) * v_492) * 0.89999997615814208984f)));
            }
          }
          v_341 = (v_342 * (1.0f - smoothstep(WaterFsUniforms.wavePatch.z, WaterFsUniforms.wavePatch.w, v_12)));
        } else {
          v_341 = 0.0f;
        }
        let v_497 = v_341;
        let v_498 = WaterFsUniforms.cameraPosition_crossingTime.w;
        var v_499 : vec3<f32>;
        switch(0u) {
          default: {
            let v_500 = (v_9 - WaterFsUniforms.wakeOffset_presScale_histGain.xy);
            let v_501 = (24.0f - v_500.x);
            let v_502 = (v_501 * 0.25f);
            let v_503 = (v_498 - v_502);
            let v_504 = WaterFsUniforms.detailPhase_wakeAmp_surfScale.z;
            var v_505 : bool;
            if (!((v_504 == 0.0f))) {
              v_505 = (v_502 <= 0.0f);
            } else {
              v_505 = true;
            }
            var v_506 : bool;
            if (!(v_505)) {
              v_506 = (v_502 >= 12.0f);
            } else {
              v_506 = true;
            }
            var v_507 : bool;
            if (!(v_506)) {
              v_507 = (v_503 <= 0.0f);
            } else {
              v_507 = true;
            }
            var v_508 : bool;
            if (!(v_507)) {
              v_508 = (v_503 >= 12.0f);
            } else {
              v_508 = true;
            }
            if (v_508) {
              v_499 = vec3<f32>();
              break;
            }
            let v_509 = (v_500.y + 8.0f);
            let v_510 = sqrt(((v_509 * v_509) + 0.25f));
            let v_511 = (v_510 - (2.40000009536743164062f * v_503));
            if ((abs(v_511) >= 5.0f)) {
              v_499 = vec3<f32>();
              break;
            }
            let v_512 = (1.0f - ((v_511 * v_511) * 0.03999999910593032837f));
            let v_513 = (1.04719758033752441406f * v_511);
            let v_514 = sin(v_513);
            let v_515 = (((v_514 * v_512) * v_512) * v_512);
            let v_516 = (v_512 * (v_512 * (((1.04719758033752441406f * cos(v_513)) * v_512) - (((v_514 * 6.0f) * v_511) * 0.03999999910593032837f))));
            let v_517 = sin((v_501 * 0.06544984877109527588f));
            let v_518 = sin((v_503 * 0.26179939508438110352f));
            let v_519 = (v_517 * v_517);
            let v_520 = (v_518 * v_518);
            let v_521 = (0.26179939508438110352f * sin((v_501 * 0.13089969754219055176f)));
            let v_522 = (v_519 * v_520);
            let v_523 = (v_522 * v_516);
            v_499 = (vec3<f32>((v_522 * v_515), (((((v_521 * v_520) - (v_519 * (0.26179939508438110352f * sin((v_503 * 0.52359879016876220703f))))) * v_515) + (v_523 * 2.40000009536743164062f)) * -0.25f), ((v_523 * v_509) / v_510)) * v_504);
          }
        }
        let v_524 = v_499;
        var v_525 : f32;
        var v_526 : vec3<f32>;
        var v_527 : i32;
        switch(0u) {
          default: {
            let v_528 = WaterFsUniforms.flagsD.x;
            if ((v_528 != 0i)) {
              var v_529 : f32;
              var v_530 : vec3<f32>;
              switch(0u) {
                default: {
                  let v_531 = textureDimensions(objectWakeData, 0i);
                  let v_532 = vec2<f32>(f32(v_531.x), f32(v_531.y));
                  if ((WaterFsUniforms.flagsD.w != 0i)) {
                    let v_533 = ((v_9 - WaterFsUniforms.stampRect.xy) * WaterFsUniforms.stampRect.z);
                    let v_534 = v_533.x;
                    let v_535 = WaterFsUniforms.stampRect.w;
                    var v_536 : bool;
                    if ((v_534 >= v_535)) {
                      v_536 = (v_533.y >= v_535);
                    } else {
                      v_536 = false;
                    }
                    var v_537 : bool;
                    if (v_536) {
                      v_537 = (v_534 <= (1.0f - v_535));
                    } else {
                      v_537 = false;
                    }
                    var v_538 : bool;
                    if (v_537) {
                      v_538 = (v_533.y <= (1.0f - v_535));
                    } else {
                      v_538 = false;
                    }
                    if (v_538) {
                      let v_539 = textureSampleLevel(stampField, stampFieldSmp, v_533, 0.0f);
                      v_529 = v_539.w;
                      v_530 = v_539.xyz;
                      break;
                    }
                    let v_540 = WaterFsUniforms.flagsE.x;
                    var v_541 : f32;
                    var v_542 : vec3<f32>;
                    {
                      var v_543 : vec3<f32>;
                      v_543 = vec3<f32>();
                      var v_544 : f32;
                      v_544 = 0.0f;
                      var v_545 : i32;
                      v_545 = 0i;
                      loop {
                        var v_546 : vec3<f32>;
                        var v_547 : f32;
                        let v_548 = v_545;
                        let v_549 = v_544;
                        let v_550 = v_543;
                        if ((v_548 < 256i)) {
                          if ((v_548 >= v_540)) {
                            v_541 = v_549;
                            v_542 = v_550;
                            break;
                          }
                          let v_551 = i32((textureSampleLevel(objectWakeData, objectWakeSmp, ((vec2<f32>(f32(v_548), 2.0f) + vec2<f32>(0.5f)) / v_532), 0.0f).x + 0.5f));
                          let v_552 = f32(v_551);
                          let v_553 = textureSampleLevel(objectWakeData, objectWakeSmp, ((vec2<f32>(v_552, 0.0f) + vec2<f32>(0.5f)) / v_532), 0.0f);
                          let v_554 = textureSampleLevel(objectWakeData, objectWakeSmp, ((vec2<f32>(v_552, 1.0f) + vec2<f32>(0.5f)) / v_532), 0.0f);
                          var v_555 : bool;
                          if ((v_551 >= WaterFsUniforms.flagsD.z)) {
                            v_555 = (WaterFsUniforms.objectLives_reflTexel.y > 0.0f);
                          } else {
                            v_555 = false;
                          }
                          var v_556 : f32;
                          if (v_555) {
                            v_556 = WaterFsUniforms.objectLives_reflTexel.y;
                          } else {
                            v_556 = WaterFsUniforms.objectLives_reflTexel.x;
                          }
                          let v_557 = v_556;
                          var v_558 : f32;
                          var v_559 : vec3<f32>;
                          switch(0u) {
                            default: {
                              let v_560 = (v_9 - v_553.xy);
                              let v_561 = v_553.zw;
                              let v_562 = dot(v_560, v_561);
                              let v_563 = v_554.x;
                              if ((abs(v_562) >= v_563)) {
                                v_558 = v_549;
                                v_559 = vec3<f32>();
                                break;
                              }
                              let v_564 = vec2<f32>(-(v_553.w), v_553.z);
                              let v_565 = dot(v_560, v_564);
                              let v_566 = sqrt(((v_565 * v_565) + 0.25f));
                              let v_567 = v_554.y;
                              let v_568 = v_554.w;
                              let v_569 = (v_567 - (v_562 * v_568));
                              let v_570 = ((v_566 - 0.89999997615814208984f) - (2.40000009536743164062f * v_569));
                              var v_571 : bool;
                              if (!((v_570 <= -7.0f))) {
                                v_571 = (v_570 >= 2.0f);
                              } else {
                                v_571 = true;
                              }
                              if (v_571) {
                                v_558 = v_549;
                                v_559 = vec3<f32>();
                                break;
                              }
                              let v_572 = (0.25f + (0.25f * step(0.0f, v_570)));
                              let v_573 = (v_570 * v_570);
                              let v_574 = max(0.0f, (1.0f - ((v_573 * v_572) * v_572)));
                              let v_575 = (v_570 + 4.5f);
                              let v_576 = max(0.0f, (1.0f - ((v_575 * v_575) * 0.15999999642372131348f)));
                              let v_577 = (((v_574 * v_574) * v_574) - (((0.28000000119209289551f * v_576) * v_576) * v_576));
                              let v_578 = clamp((v_569 * 1.53846156597137451172f), 0.0f, 1.0f);
                              let v_579 = (0.25f * v_557);
                              let v_580 = clamp(((v_569 - ((0.75f * v_557) - (v_563 * v_568))) / v_579), 0.0f, 1.0f);
                              let v_581 = ((v_578 * v_578) * (3.0f - (2.0f * v_578)));
                              let v_582 = (1.0f - ((v_580 * v_580) * (3.0f - (2.0f * v_580))));
                              let v_583 = smoothstep(0.0f, 0.30000001192092895508f, v_567);
                              let v_584 = ((v_583 * v_581) * v_582);
                              let v_585 = (1.57079637050628662109f * (v_562 / v_563));
                              let v_586 = cos(v_585);
                              let v_587 = (v_586 * v_586);
                              let v_588 = ((((v_561 * ((((-3.14159274101257324219f / v_563) * v_586) * sin(v_585)) * v_577)) + (((v_564 * (v_565 / v_566)) + (v_561 * (2.40000009536743164062f * v_568))) * (v_587 * ((((((-6.0f * v_570) * v_572) * v_572) * v_574) * v_574) + (((v_575 * 0.26879999041557312012f) * v_576) * v_576))))) * v_584) - (v_561 * (((v_568 * v_587) * v_577) * (v_583 * (((((6.0f * v_578) * (1.0f - v_578)) * 1.53846156597137451172f) * v_582) - ((((v_581 * 6.0f) * v_580) * (1.0f - v_580)) / v_579))))));
                              let v_589 = max(0.0f, (1.0f - (v_573 * 4.93827152252197265625f)));
                              let v_590 = ((0.55000001192092895508f + (0.22499999403953552246f * sin(((2.29999995231628417969f * v_562) + (3.0f * v_569))))) + (0.22499999403953552246f * sin(((5.09999990463256835938f * v_562) - (4.19999980926513671875f * v_569)))));
                              let v_591 = v_554.z;
                              v_558 = (v_549 + ((((((clamp((v_591 * 0.55555558204650878906f), 0.0f, 1.0f) * v_587) * v_584) * v_589) * v_589) * v_589) * v_590));
                              v_559 = (vec3<f32>(((v_584 * v_587) * v_577), v_588.x, v_588.y) * v_591);
                            }
                          }
                          let v_592 = v_559;
                          let v_593 = v_558;
                          v_546 = (v_550 + v_592);
                          v_547 = v_593;
                          continue;
                        } else {
                          v_541 = v_549;
                          v_542 = v_550;
                          break;
                        }

                        continuing {
                          let v_594 = v_547;
                          v_543 = v_546;
                          v_544 = v_594;
                          v_545 = (v_548 + 1i);
                        }
                      }
                    }
                    let v_595 = v_542;
                    v_529 = v_541;
                    v_530 = v_595;
                    break;
                  }
                  let v_596 = WaterFsUniforms.flagsD.y;
                  var v_597 : f32;
                  var v_598 : vec3<f32>;
                  {
                    var v_599 : vec3<f32>;
                    v_599 = vec3<f32>();
                    var v_600 : f32;
                    v_600 = 0.0f;
                    var v_601 : i32;
                    v_601 = 0i;
                    loop {
                      var v_602 : vec3<f32>;
                      var v_603 : f32;
                      let v_604 = v_601;
                      let v_605 = v_600;
                      let v_606 = v_599;
                      if ((v_604 < 256i)) {
                        if ((v_604 >= v_596)) {
                          v_597 = v_605;
                          v_598 = v_606;
                          break;
                        }
                        let v_607 = f32(v_604);
                        let v_608 = textureSampleLevel(objectWakeData, objectWakeSmp, ((vec2<f32>(v_607, 0.0f) + vec2<f32>(0.5f)) / v_532), 0.0f);
                        let v_609 = textureSampleLevel(objectWakeData, objectWakeSmp, ((vec2<f32>(v_607, 1.0f) + vec2<f32>(0.5f)) / v_532), 0.0f);
                        var v_610 : bool;
                        if ((v_604 >= WaterFsUniforms.flagsD.z)) {
                          v_610 = (WaterFsUniforms.objectLives_reflTexel.y > 0.0f);
                        } else {
                          v_610 = false;
                        }
                        var v_611 : f32;
                        if (v_610) {
                          v_611 = WaterFsUniforms.objectLives_reflTexel.y;
                        } else {
                          v_611 = WaterFsUniforms.objectLives_reflTexel.x;
                        }
                        let v_612 = v_611;
                        var v_613 : f32;
                        var v_614 : vec3<f32>;
                        switch(0u) {
                          default: {
                            let v_615 = (v_9 - v_608.xy);
                            let v_616 = v_608.zw;
                            let v_617 = dot(v_615, v_616);
                            let v_618 = v_609.x;
                            if ((abs(v_617) >= v_618)) {
                              v_613 = v_605;
                              v_614 = vec3<f32>();
                              break;
                            }
                            let v_619 = vec2<f32>(-(v_608.w), v_608.z);
                            let v_620 = dot(v_615, v_619);
                            let v_621 = sqrt(((v_620 * v_620) + 0.25f));
                            let v_622 = v_609.y;
                            let v_623 = v_609.w;
                            let v_624 = (v_622 - (v_617 * v_623));
                            let v_625 = ((v_621 - 0.89999997615814208984f) - (2.40000009536743164062f * v_624));
                            var v_626 : bool;
                            if (!((v_625 <= -7.0f))) {
                              v_626 = (v_625 >= 2.0f);
                            } else {
                              v_626 = true;
                            }
                            if (v_626) {
                              v_613 = v_605;
                              v_614 = vec3<f32>();
                              break;
                            }
                            let v_627 = (0.25f + (0.25f * step(0.0f, v_625)));
                            let v_628 = (v_625 * v_625);
                            let v_629 = max(0.0f, (1.0f - ((v_628 * v_627) * v_627)));
                            let v_630 = (v_625 + 4.5f);
                            let v_631 = max(0.0f, (1.0f - ((v_630 * v_630) * 0.15999999642372131348f)));
                            let v_632 = (((v_629 * v_629) * v_629) - (((0.28000000119209289551f * v_631) * v_631) * v_631));
                            let v_633 = clamp((v_624 * 1.53846156597137451172f), 0.0f, 1.0f);
                            let v_634 = (0.25f * v_612);
                            let v_635 = clamp(((v_624 - ((0.75f * v_612) - (v_618 * v_623))) / v_634), 0.0f, 1.0f);
                            let v_636 = ((v_633 * v_633) * (3.0f - (2.0f * v_633)));
                            let v_637 = (1.0f - ((v_635 * v_635) * (3.0f - (2.0f * v_635))));
                            let v_638 = smoothstep(0.0f, 0.30000001192092895508f, v_622);
                            let v_639 = ((v_638 * v_636) * v_637);
                            let v_640 = (1.57079637050628662109f * (v_617 / v_618));
                            let v_641 = cos(v_640);
                            let v_642 = (v_641 * v_641);
                            let v_643 = ((((v_616 * ((((-3.14159274101257324219f / v_618) * v_641) * sin(v_640)) * v_632)) + (((v_619 * (v_620 / v_621)) + (v_616 * (2.40000009536743164062f * v_623))) * (v_642 * ((((((-6.0f * v_625) * v_627) * v_627) * v_629) * v_629) + (((v_630 * 0.26879999041557312012f) * v_631) * v_631))))) * v_639) - (v_616 * (((v_623 * v_642) * v_632) * (v_638 * (((((6.0f * v_633) * (1.0f - v_633)) * 1.53846156597137451172f) * v_637) - ((((v_636 * 6.0f) * v_635) * (1.0f - v_635)) / v_634))))));
                            let v_644 = max(0.0f, (1.0f - (v_628 * 4.93827152252197265625f)));
                            let v_645 = ((0.55000001192092895508f + (0.22499999403953552246f * sin(((2.29999995231628417969f * v_617) + (3.0f * v_624))))) + (0.22499999403953552246f * sin(((5.09999990463256835938f * v_617) - (4.19999980926513671875f * v_624)))));
                            let v_646 = v_609.z;
                            v_613 = (v_605 + ((((((clamp((v_646 * 0.55555558204650878906f), 0.0f, 1.0f) * v_642) * v_639) * v_644) * v_644) * v_644) * v_645));
                            v_614 = (vec3<f32>(((v_639 * v_642) * v_632), v_643.x, v_643.y) * v_646);
                          }
                        }
                        let v_647 = v_614;
                        let v_648 = v_613;
                        v_602 = (v_606 + v_647);
                        v_603 = v_648;
                        continue;
                      } else {
                        v_597 = v_605;
                        v_598 = v_606;
                        break;
                      }

                      continuing {
                        let v_649 = v_603;
                        v_599 = v_602;
                        v_600 = v_649;
                        v_601 = (v_604 + 1i);
                      }
                    }
                  }
                  let v_650 = v_598;
                  v_529 = v_597;
                  v_530 = v_650;
                }
              }
              let v_651 = v_530;
              v_525 = v_529;
              v_526 = v_651;
              v_527 = v_528;
              break;
            }
            let v_652 = min(WaterFsUniforms.flagsD.y, 64i);
            var v_653 : f32;
            var v_654 : f32;
            var v_655 : vec2<f32>;
            var v_656 : vec2<f32>;
            {
              var v_657 : f32;
              v_657 = 0.0f;
              var v_658 : vec2<f32>;
              v_658 = vec2<f32>();
              var v_659 : vec2<f32>;
              v_659 = vec2<f32>();
              var v_660 : f32;
              v_660 = 0.0f;
              var v_661 : i32;
              v_661 = 0i;
              loop {
                var v_662 : f32;
                var v_663 : vec2<f32>;
                var v_664 : vec2<f32>;
                var v_665 : f32;
                let v_666 = v_661;
                let v_667 = v_660;
                let v_668 = v_659;
                let v_669 = v_658;
                let v_670 = v_657;
                if ((v_666 < v_652)) {
                  let v_671 = WaterFsLegacyWakes.playerWakeOrigins[v_666];
                  let v_672 = WaterFsLegacyWakes.playerWakeParameters[v_666];
                  let v_673 = (v_9 - v_671.xy);
                  let v_674 = v_671.zw;
                  let v_675 = vec2<f32>(-(v_671.w), v_671.z);
                  let v_676 = dot(v_673, v_674);
                  let v_677 = v_672.x;
                  if ((abs(v_676) >= v_677)) {
                    v_662 = v_670;
                    v_663 = v_669;
                    v_664 = v_668;
                    v_665 = v_667;
                    continue;
                  }
                  let v_678 = v_672.w;
                  let v_679 = (v_672.y - (v_676 * v_678));
                  var v_680 : bool;
                  if (!((v_679 <= 0.40000000596046447754f))) {
                    v_680 = (v_679 >= 20.0f);
                  } else {
                    v_680 = true;
                  }
                  if (v_680) {
                    v_662 = v_670;
                    v_663 = v_669;
                    v_664 = v_668;
                    v_665 = v_667;
                    continue;
                  }
                  let v_681 = dot(v_673, v_675);
                  let v_682 = sqrt(((v_681 * v_681) + 0.25f));
                  let v_683 = ((v_682 - 0.89999997615814208984f) - (1.60000002384185791016f * v_679));
                  if ((abs(v_683) >= 4.5f)) {
                    v_662 = v_670;
                    v_663 = v_669;
                    v_664 = v_668;
                    v_665 = v_667;
                    continue;
                  }
                  let v_684 = (v_677 * v_677);
                  let v_685 = (1.0f - ((v_676 * v_676) / v_684));
                  let v_686 = (1.0f - ((v_683 * v_683) * 0.04938271641731262207f));
                  let v_687 = ((v_685 * v_685) * v_685);
                  let v_688 = ((v_686 * v_686) * v_686);
                  let v_689 = (-(v_674) * v_678);
                  let v_690 = ((v_675 * (v_681 / v_682)) - (v_689 * 1.60000002384185791016f));
                  let v_691 = (v_687 * v_688);
                  let v_692 = ((v_674 * (((((-6.0f * v_676) / v_684) * v_685) * v_685) * v_688)) + (v_690 * (v_687 * (((v_683 * -0.29629629850387573242f) * v_686) * v_686))));
                  let v_693 = clamp((v_679 - 0.40000000596046447754f), 0.0f, 1.0f);
                  let v_694 = clamp(((v_679 - 14.0f) * 0.16666667163372039795f), 0.0f, 1.0f);
                  let v_695 = ((v_693 * v_693) * (3.0f - (2.0f * v_693)));
                  let v_696 = (1.0f - ((v_694 * v_694) * (3.0f - (2.0f * v_694))));
                  let v_697 = (v_695 * v_696);
                  let v_698 = (1.04719758033752441406f * (v_683 - (1.39999997615814208984f * v_679)));
                  let v_699 = sin(v_698);
                  let v_700 = v_672.z;
                  let v_701 = ((v_700 * v_697) * v_699);
                  let v_702 = (v_668 + ((v_692 * v_701) + ((((v_689 * (((((6.0f * v_693) * (1.0f - v_693)) * v_696) - ((v_695 * v_694) * (1.0f - v_694))) * v_699)) + ((v_690 - (v_689 * 1.39999997615814208984f)) * (v_697 * (1.04719758033752441406f * cos(v_698))))) * v_700) * v_691)));
                  v_662 = (v_670 + (v_691 * v_701));
                  v_663 = (v_669 + v_692);
                  v_664 = v_702;
                  v_665 = (v_667 + v_691);
                  continue;
                } else {
                  v_653 = v_667;
                  v_654 = v_670;
                  v_655 = v_669;
                  v_656 = v_668;
                  break;
                }

                continuing {
                  let v_703 = v_665;
                  let v_704 = v_664;
                  let v_705 = v_663;
                  v_657 = v_662;
                  v_658 = v_705;
                  v_659 = v_704;
                  v_660 = v_703;
                  v_661 = (v_666 + 1i);
                }
              }
            }
            let v_706 = v_656;
            let v_707 = v_655;
            let v_708 = v_654;
            let v_709 = v_653;
            let v_710 = (1.0f + (v_709 * v_709));
            let v_711 = sqrt(v_710);
            let v_712 = (v_706 - (v_707 * ((v_708 * v_709) / v_710)));
            v_525 = 0.0f;
            v_526 = (vec3<f32>(v_708, v_712.x, v_712.y) / vec3<f32>(v_711, v_711, v_711));
            v_527 = v_528;
          }
        }
        let v_713 = v_527;
        let v_714 = v_526;
        let v_715 = (v_524 + v_714);
        let v_716 = v_715.x;
        let v_717 = ((v_715.yz * v_201) + (v_203 * v_716));
        let v_718 = (v_525 * v_201);
        let v_719 = (((vec3<f32>((v_716 * v_201), v_717.x, v_717.y) + vec3<f32>(v_202, v_205, v_206)) + vec3<f32>(v_208, v_210, v_211)) + vec3<f32>(v_213, v_215, v_216));
        let v_720 = (v_340.yz + v_719.yz);
        var v_721 : vec2<f32>;
        if ((v_14 != 0i)) {
          let v_722 = WaterFsUniforms.wavePatch.w;
          let v_723 = WaterFsUniforms.wavePatch.z;
          let v_724 = (v_722 - v_723);
          let v_725 = clamp(((v_12 - v_723) / v_724), 0.0f, 1.0f);
          let v_726 = max(v_12, 0.00100000004749745131f);
          v_721 = ((v_720 * (1.0f - ((v_725 * v_725) * (3.0f - (2.0f * v_725))))) + (((v_11 * (((-6.0f * v_725) * (1.0f - v_725)) / v_724)) / vec2<f32>(v_726, v_726)) * (v_340.x + v_719.x)));
        } else {
          v_721 = v_720;
        }
        let v_727 = v_721;
        var v_728 : bool;
        if ((v_217 != 0i)) {
          v_728 = (v_713 == 0i);
        } else {
          v_728 = false;
        }
        var v_729 : vec2<f32>;
        if (v_728) {
          v_729 = (v_727 * mix(0.55000001192092895508f, 1.0f, v_62));
        } else {
          v_729 = v_727;
        }
        let v_730 = v_729;
        let v_731 = normalize(vec3<f32>(-(v_730.x), 1.0f, -(v_730.y)));
        let v_732 = (v_44 * (vec3<f32>(0.77999997138977050781f, 0.93999999761581420898f, 1.0f) * (0.94999998807907104492f + (0.34999999403953552246f * dot(v_731.xz, vec2<f32>(0.69999998807907104492f))))));
        v_219 = v_719;
        v_220 = v_731;
        v_221 = v_497;
        v_222 = v_718;
        v_223 = v_732;
      } else {
        v_219 = vec3<f32>();
        v_220 = v_45;
        v_221 = 0.0f;
        v_222 = 0.0f;
        v_223 = (v_44 * vec3<f32>(0.72000002861022949219f, 0.89999997615814208984f, 1.0f));
      }
      let v_733 = v_223;
      let v_734 = v_222;
      let v_735 = v_221;
      let v_736 = v_220;
      let v_737 = v_219;
      let v_738 = (v_217 != 0i);
      var v_739 : vec3<f32>;
      var v_740 : vec3<f32>;
      if (v_738) {
        var v_741 : vec2<f32>;
        var v_742 : vec2<f32>;
        if (v_36) {
          let v_743 = normalize(WaterFsUniforms.waveParameters[0i].xy);
          let v_744 = normalize((v_743 + (vec2<f32>(v_743.y, -(v_743.x)) * 0.15999999642372131348f)));
          v_741 = v_743;
          v_742 = v_744;
        } else {
          v_741 = vec2<f32>(-0.60000002384185791016f, -0.80000001192092895508f);
          v_742 = vec2<f32>(0.80000001192092895508f, -0.60000002384185791016f);
        }
        let v_745 = v_742;
        let v_746 = v_741;
        let v_747 = ((dot(v_746, v_9) * 1.64999997615814208984f) - WaterFsUniforms.detailPhase_wakeAmp_surfScale.x);
        let v_748 = ((dot(v_745, v_9) * 3.70000004768371582031f) - WaterFsUniforms.detailPhase_wakeAmp_surfScale.y);
        let v_749 = (v_736.xz + (((((v_746 * cos(v_747)) * (1.0f - smoothstep(0.64999997615814208984f, 2.5f, (1.64999997615814208984f * v_10)))) + (((v_745 * cos(v_748)) * 0.44999998807907104492f) * (1.0f - smoothstep(0.64999997615814208984f, 2.5f, (3.70000004768371582031f * v_10))))) * mix(0.00400000018998980522f, 0.03500000014901161194f, v_62)) * (1.0f + (1.20000004768371582031f * v_81))));
        let v_750 = normalize(vec3<f32>(v_749.x, v_736.y, v_749.y));
        let v_751 = (v_733 * mix(vec3<f32>(0.97000002861022949219f, 1.00999999046325683594f, 1.0f), vec3<f32>(1.03999996185302734375f, 1.07000005245208740234f, 0.98000001907348632812f), vec3<f32>(v_62, v_62, v_62)));
        let v_752 = ((1.0f - smoothstep(0.80000001192092895508f, 2.0f, v_56.y)) * v_57);
        let v_753 = ((1.0f - smoothstep(0.5f, 4.0f, v_56.x)) * v_57);
        let v_754 = (0.34999999403953552246f * v_752);
        let v_755 = ((mix(v_751, ((v_751 * vec3<f32>(1.05999994277954101562f, 1.10000002384185791016f, 1.0f)) + vec3<f32>(0.01999999955296516418f, 0.02999999932944774628f, 0.00999999977648258209f)), vec3<f32>(v_754, v_754, v_754)) * (1.0f + (0.05999999865889549255f * v_753))) * (1.0f - (0.14000000059604644775f * v_81)));
        v_739 = v_750;
        v_740 = v_755;
      } else {
        v_739 = v_736;
        v_740 = v_733;
      }
      let v_756 = v_740;
      let v_757 = v_739;
      var v_758 : f32;
      var v_759 : vec2<f32>;
      var v_760 : i32;
      switch(0u) {
        default: {
          let v_761 = WaterFsUniforms.flagsE.y;
          if ((v_761 == 0i)) {
            v_758 = 0.0f;
            v_759 = vec2<f32>();
            v_760 = v_761;
            break;
          }
          let v_762 = (v_9 - WaterFsUniforms.historyRect.xy);
          let v_763 = WaterFsUniforms.historyRect.z;
          let v_764 = (v_762 * v_763);
          let v_765 = (min(v_764, (vec2<f32>(1.0f) - v_764)) * (1.0f / v_763));
          let v_766 = smoothstep(0.0f, WaterFsUniforms.historyRect.w, min(v_765.x, v_765.y));
          if ((v_766 <= 0.0f)) {
            v_758 = 0.0f;
            v_759 = vec2<f32>();
            v_760 = v_761;
            break;
          }
          let v_767 = max(f32(textureDimensions(historyField, 0i).x), 1.0f);
          let v_768 = (1.0f / v_767);
          let v_769 = textureSampleLevel(historyField, historyFieldSmp, v_764, 0.0f);
          let v_770 = vec2<f32>(v_768, 0.0f);
          let v_771 = textureSampleLevel(historyField, historyFieldSmp, (v_764 + v_770), 0.0f).y;
          let v_772 = WaterFsUniforms.historyDecode.x;
          let v_773 = WaterFsUniforms.historyDecode.y;
          let v_774 = (textureSampleLevel(historyField, historyFieldSmp, (v_764 - v_770), 0.0f).y - v_772);
          let v_775 = vec2<f32>(0.0f, v_768);
          let v_776 = (textureSampleLevel(historyField, historyFieldSmp, (v_764 + v_775), 0.0f).y - v_772);
          let v_777 = (textureSampleLevel(historyField, historyFieldSmp, (v_764 - v_775), 0.0f).y - v_772);
          let v_778 = dot(v_9, vec2<f32>(-0.60000002384185791016f, -0.80000001192092895508f));
          let v_779 = dot(v_9, vec2<f32>(0.80000001192092895508f, -0.60000002384185791016f));
          let v_780 = ((0.25f * sin((((v_779 * 3.40000009536743164062f) + (1.60000002384185791016f * sin((v_778 * 0.44999998807907104492f)))) + (0.80000001192092895508f * sin(((v_778 * 1.29999995231628417969f) + (v_779 * 0.69999998807907104492f))))))) * (0.60000002384185791016f + (0.40000000596046447754f * sin(((v_778 * 0.89999997615814208984f) + (2.0f * sin((v_779 * 1.10000002384185791016f))))))));
          let v_781 = (v_766 * smoothstep((v_780 + 0.30000001192092895508f), (v_780 + 0.64999997615814208984f), v_769.x));
          let v_782 = (1.0f - smoothstep(0.34999999403953552246f, 0.89999997615814208984f, v_10));
          let v_783 = (2.0f / (v_767 * v_763));
          let v_784 = ((((vec2<f32>((v_773 * ((v_771 - v_772) - v_774)), (v_773 * (v_776 - v_777))) / vec2<f32>(v_783, v_783)) * WaterFsUniforms.wakeOffset_presScale_histGain.w) * v_766) * v_782);
          v_758 = v_781;
          v_759 = v_784;
          v_760 = v_761;
        }
      }
      let v_785 = v_760;
      let v_786 = v_759;
      let v_787 = v_758;
      var v_788 : f32;
      if (v_738) {
        v_788 = mix(1.25f, 0.85000002384185791016f, v_62);
      } else {
        v_788 = 1.0f;
      }
      let v_789 = (v_786 * v_788);
      var v_790 : vec3<f32>;
      var v_791 : vec3<f32>;
      if ((v_785 != 0i)) {
        let v_792 = v_757.y;
        let v_793 = normalize(vec3<f32>((v_757.x - (v_789.x * v_792)), v_792, (v_757.z - (v_789.y * v_792))));
        let v_794 = (v_756 * (1.0f + (0.34999999403953552246f * dot(v_789, vec2<f32>(0.69999998807907104492f)))));
        v_790 = v_793;
        v_791 = v_794;
      } else {
        v_790 = v_757;
        v_791 = v_756;
      }
      let v_795 = v_791;
      let v_796 = v_790;
      let v_797 = (WaterFsUniforms.flagsC.y != 0i);
      var v_798 : vec3<f32>;
      var v_799 : vec3<f32>;
      if (v_797) {
        let v_800 = max(f32(textureDimensions(nordicTile, 0i).x), 1.0f);
        let v_801 = vec2<f32>(v_800, v_800);
        let v_802 = (((v_9 * vec2<f32>(0.28000000119209289551f, 0.18000000715255737305f)) - WaterFsUniforms.shoreFoam_gustOffset.zw) / v_801);
        let v_803 = smoothstep(0.20000000298023223877f, 0.69999998807907104492f, textureSampleLevel(nordicTile, nordicTileSmp, v_802, 0.0f).z);
        var v_804 : vec2<f32>;
        var v_805 : vec2<f32>;
        var v_806 : vec2<f32>;
        var v_807 : vec2<f32>;
        if (v_36) {
          let v_808 = normalize(WaterFsUniforms.waveParameters[0i].xy);
          let v_809 = vec2<f32>(-(v_808.y), v_808.x);
          let v_810 = normalize((v_808 + (v_809 * 0.14000000059604644775f)));
          let v_811 = normalize((v_808 - (v_809 * 0.18000000715255737305f)));
          v_804 = v_808;
          v_805 = v_808;
          v_806 = v_811;
          v_807 = v_810;
        } else {
          v_804 = vec2<f32>(0.28000000119209289551f, 0.95999997854232788086f);
          v_805 = vec2<f32>(0.05999999865889549255f, 0.99800002574920654297f);
          v_806 = vec2<f32>(0.70999997854232788086f, 0.70399999618530273438f);
          v_807 = vec2<f32>(-0.81999999284744262695f, 0.57200002670288085938f);
        }
        let v_812 = v_807;
        let v_813 = v_806;
        let v_814 = v_805;
        let v_815 = v_804;
        let v_816 = WaterFsUniforms.nordicPhase.x;
        let v_817 = vec2<f32>(v_815.y, -(v_815.x));
        let v_818 = ((vec2<f32>((0.63999998569488525391f * dot(v_9, v_817)), dot(v_9, v_815)) * 4.0f) - vec2<f32>(0.0f, v_816));
        let v_819 = log2(max(1.0f, (v_10 * 4.0f)));
        let v_820 = (textureSampleLevel(nordicTile, nordicTileSmp, (v_818 / v_801), v_819).xy - vec2<f32>(0.50196081399917602539f));
        let v_821 = WaterFsUniforms.nordicPhase.y;
        let v_822 = vec2<f32>(v_812.y, -(v_812.x));
        let v_823 = ((vec2<f32>((0.63999998569488525391f * dot(v_9, v_822)), dot(v_9, v_812)) * 10.0f) - vec2<f32>(0.0f, v_821));
        let v_824 = log2(max(1.0f, (v_10 * 10.0f)));
        let v_825 = (textureSampleLevel(nordicTile, nordicTileSmp, (v_823 / v_801), v_824).xy - vec2<f32>(0.50196081399917602539f));
        let v_826 = WaterFsUniforms.nordicPhase.z;
        let v_827 = vec2<f32>(v_813.y, -(v_813.x));
        let v_828 = ((vec2<f32>((0.63999998569488525391f * dot(v_9, v_827)), dot(v_9, v_813)) * 17.0f) - vec2<f32>(0.0f, v_826));
        let v_829 = log2(max(1.0f, (v_10 * 17.0f)));
        let v_830 = (textureSampleLevel(nordicTile, nordicTileSmp, (v_828 / v_801), v_829).xy - vec2<f32>(0.50196081399917602539f));
        let v_831 = WaterFsUniforms.nordicPhase.w;
        let v_832 = vec2<f32>(v_814.y, -(v_814.x));
        let v_833 = ((vec2<f32>((0.63999998569488525391f * dot(v_9, v_832)), dot(v_9, v_814)) * 32.0f) - vec2<f32>(0.0f, v_831));
        let v_834 = log2(max(1.0f, (v_10 * 32.0f)));
        let v_835 = (textureSampleLevel(nordicTile, nordicTileSmp, (v_833 / v_801), v_834).xy - vec2<f32>(0.50196081399917602539f));
        let v_836 = (((((v_817 * (0.63999998569488525391f * v_820.x)) + (v_815 * v_820.y)) + ((((v_822 * (0.63999998569488525391f * v_825.x)) + (v_812 * v_825.y)) + ((v_827 * (0.63999998569488525391f * v_830.x)) + (v_813 * v_830.y))) * 0.87000000476837158203f)) + (((v_832 * (0.63999998569488525391f * v_835.x)) + (v_814 * v_835.y)) * 0.55000001192092895508f)) * (0.31999999284744262695f + (0.75999999046325683594f * v_803)));
        let v_837 = WaterFsUniforms.nordicOptions.x;
        var v_838 : vec2<f32>;
        if ((v_837 == 1.0f)) {
          v_838 = (v_836 * 0.5f);
        } else {
          v_838 = v_836;
        }
        let v_839 = v_838;
        var v_840 : vec2<f32>;
        if ((v_837 == 2.0f)) {
          v_840 = (v_839 * 1.5f);
        } else {
          v_840 = v_839;
        }
        let v_841 = v_840;
        var v_842 : vec2<f32>;
        if (v_738) {
          v_842 = (v_841 * mix(0.44999998807907104492f, 1.0f, v_62));
        } else {
          v_842 = v_841;
        }
        let v_843 = v_842;
        let v_844 = normalize((v_796 - (vec3<f32>(v_843.x, 0.0f, v_843.y) * v_796.y)));
        let v_845 = WaterFsUniforms.nordicOptions.z;
        let v_846 = (v_845 == 1.0f);
        let v_847 = (v_845 == 2.0f);
        let v_848 = select(select(vec3<f32>(0.02500000037252902985f, 0.28999999165534973145f, 0.36000001430511474609f), vec3<f32>(0.04500000178813934326f, 0.25f, 0.43999999761581420898f), vec3<bool>(v_846, v_846, v_846)), vec3<f32>(0.05000000074505805969f, 0.33000001311302185059f, 0.28999999165534973145f), vec3<bool>(v_847, v_847, v_847));
        var v_849 : bool;
        if (v_738) {
          v_849 = (v_55 != 0i);
        } else {
          v_849 = false;
        }
        var v_850 : vec3<f32>;
        if (v_849) {
          v_850 = (v_848 + ((vec3<f32>(0.15999999642372131348f, 0.15000000596046447754f, 0.03999999910593032837f) * exp((vec3<f32>(-1.12999999523162841797f, -0.41999998688697814941f, -0.28999999165534973145f) * v_56.y))) * v_57));
        } else {
          v_850 = v_848;
        }
        let v_851 = ((v_850 * v_43) * (1.0f + clamp(dot(v_843, vec2<f32>(0.64999997615814208984f, 1.14999997615814208984f)), -0.36000001430511474609f, 0.43999999761581420898f)));
        v_798 = v_844;
        v_799 = v_851;
      } else {
        v_798 = v_796;
        v_799 = v_795;
      }
      let v_852 = v_799;
      let v_853 = v_798;
      let v_854 = (WaterFsUniforms.cameraPosition_crossingTime.xyz - v_3);
      let v_855 = normalize(v_854);
      var v_856 : vec3<f32>;
      var v_857 : f32;
      switch(0u) {
        default: {
          let v_858 = WaterFsUniforms.highlightTint_windowLight.w;
          let v_859 = WaterFsUniforms.flagsC.z;
          var v_860 : bool;
          if ((v_859 != 0i)) {
            v_860 = (v_858 <= 0.0f);
          } else {
            v_860 = true;
          }
          if (v_860) {
            v_856 = vec3<f32>();
            v_857 = v_858;
            break;
          }
          let v_861 = textureDimensions(lightClusters, 0i);
          let v_862 = vec2<f32>(f32(v_861.x), f32(v_861.y));
          var v_863 : vec2<i32>;
          var v_864 : bool;
          switch(0u) {
            default: {
              let v_865 = (v_859 == 2i);
              if (v_865) {
                v_863 = vec2<i32>(0i, WaterFsUniforms.flagsC.w);
                v_864 = v_865;
                break;
              }
              let v_866 = WaterFsUniforms.lightClusterLayout.x;
              let v_867 = floor((v_9 / vec2<f32>(v_866, v_866)));
              let v_868 = WaterFsUniforms.lightClusterLayout.y;
              let v_869 = vec2<f32>(v_868, v_868);
              let v_870 = (v_867 - (v_869 * floor((v_867 / v_869))));
              let v_871 = (i32(WaterFsUniforms.lightClusterLayout.z) + ((i32(v_870.y) * i32(v_868)) + i32(v_870.x)));
              let v_872 = textureSampleLevel(lightClusters, lightClustersSmp, ((vec2<f32>(vec2<i32>((v_871 % 256i), (v_871 / 256i))) + vec2<f32>(0.5f)) / v_862), 0.0f);
              v_863 = vec2<i32>(i32(v_872.x), i32(v_872.y));
              v_864 = v_865;
            }
          }
          let v_873 = v_864;
          let v_874 = v_863;
          let v_875 = reflect(-(v_855), v_853);
          var v_876 : vec3<f32>;
          {
            var v_877 : vec3<f32>;
            v_877 = vec3<f32>();
            var v_878 : i32;
            v_878 = 0i;
            loop {
              var v_879 : vec3<f32>;
              let v_880 = v_878;
              let v_881 = v_877;
              if ((v_880 < v_874.y)) {
                var v_882 : i32;
                switch(0u) {
                  default: {
                    if (v_873) {
                      v_882 = v_880;
                      break;
                    }
                    let v_883 = (v_874.x + v_880);
                    let v_884 = (i32(WaterFsUniforms.lightClusterLayout.w) + (v_883 / 4i));
                    let v_885 = textureSampleLevel(lightClusters, lightClustersSmp, ((vec2<f32>(vec2<i32>((v_884 % 256i), (v_884 / 256i))) + vec2<f32>(0.5f)) / v_862), 0.0f);
                    let v_886 = (v_883 % 4i);
                    if ((v_886 == 0i)) {
                      v_882 = i32(v_885.x);
                      break;
                    }
                    if ((v_886 == 1i)) {
                      v_882 = i32(v_885.y);
                      break;
                    }
                    if ((v_886 == 2i)) {
                      v_882 = i32(v_885.z);
                      break;
                    }
                    v_882 = i32(v_885.w);
                  }
                }
                let v_887 = (v_882 * 4i);
                let v_888 = textureSampleLevel(lightClusters, lightClustersSmp, ((vec2<f32>(vec2<i32>((v_887 % 256i), (v_887 / 256i))) + vec2<f32>(0.5f)) / v_862), 0.0f);
                let v_889 = (v_888.xyz - v_3);
                let v_890 = length(v_889);
                let v_891 = v_888.w;
                if ((v_890 >= v_891)) {
                  v_879 = v_881;
                  continue;
                }
                let v_892 = max(v_890, 0.00100000004749745131f);
                let v_893 = (v_889 / vec3<f32>(v_892, v_892, v_892));
                let v_894 = (v_887 + 1i);
                let v_895 = textureSampleLevel(lightClusters, lightClustersSmp, ((vec2<f32>(vec2<i32>((v_894 % 256i), (v_894 / 256i))) + vec2<f32>(0.5f)) / v_862), 0.0f);
                let v_896 = (v_887 + 3i);
                let v_897 = textureSampleLevel(lightClusters, lightClustersSmp, ((vec2<f32>(vec2<i32>((v_896 % 256i), (v_896 / 256i))) + vec2<f32>(0.5f)) / v_862), 0.0f);
                let v_898 = v_897.y;
                var v_899 : f32;
                if ((v_898 >= 0.0f)) {
                  let v_900 = (v_887 + 2i);
                  v_899 = smoothstep(v_898, v_897.x, dot(normalize(textureSampleLevel(lightClusters, lightClustersSmp, ((vec2<f32>(vec2<i32>((v_900 % 256i), (v_900 / 256i))) + vec2<f32>(0.5f)) / v_862), 0.0f).xyz), -(v_893)));
                } else {
                  v_899 = 1.0f;
                }
                let v_901 = v_899;
                let v_902 = (1.0f - (v_890 / v_891));
                let v_903 = pow(max(dot(v_875, v_893), 0.0f), 48.0f);
                v_879 = (v_881 + (v_895.xyz * ((((v_895.w * v_902) * v_902) * v_901) * ((0.15999999642372131348f * max(v_893.y, 0.0f)) + (1.20000004768371582031f * v_903)))));
                continue;
              } else {
                v_876 = v_881;
                break;
              }

              continuing {
                v_877 = v_879;
                v_878 = (v_880 + 1i);
              }
            }
          }
          v_856 = (v_876 * v_858);
          v_857 = v_858;
        }
      }
      let v_904 = v_857;
      let v_905 = v_856;
      if ((WaterFsUniforms.flagsA.w == 0i)) {
        let v_906 = (0.55000001192092895508f * v_787);
        let v_907 = mix(v_852, (vec3<f32>(0.64999997615814208984f, 0.77999997138977050781f, 0.80000001192092895508f) * v_43), vec3<f32>(v_906, v_906, v_906));
        var v_908 : vec3<f32>;
        switch(0u) {
          default: {
            var v_909 : f32;
            switch(0u) {
              default: {
                if ((WaterFsUniforms.flagsB.w == 0i)) {
                  v_909 = -1.0f;
                  break;
                }
                let v_910 = textureSampleLevel(sceneDepth, sceneDepthSmp, (v_1.xy * WaterFsUniforms.sceneDepthParams.zw), 0.0f).x;
                if ((v_910 >= 1.0f)) {
                  v_909 = -1.0f;
                  break;
                }
                let v_911 = WaterFsUniforms.sceneDepthParams.x;
                let v_912 = WaterFsUniforms.sceneDepthParams.y;
                let v_913 = (v_911 * v_912);
                let v_914 = (v_912 - v_911);
                let v_915 = ((v_913 / max((v_912 - (v_910 * v_914)), 0.00000099999999747524f)) - (v_913 / max((v_912 - (v_1.z * v_914)), 0.00000099999999747524f)));
                v_909 = select(v_915, -1.0f, (v_915 < 0.0f));
              }
            }
            let v_916 = v_909;
            if ((v_916 < 0.0f)) {
              v_908 = v_907;
              break;
            }
            let v_917 = length(v_854);
            let v_918 = ((1.0f - smoothstep(0.20000000298023223877f, (2.0f + (0.01499999966472387314f * v_917)), v_916)) * (1.0f - smoothstep(250.0f, 400.0f, v_917)));
            let v_919 = v_3.x;
            let v_920 = v_3.z;
            let v_921 = (v_918 * smoothstep(0.25f, 0.69999998807907104492f, (0.5f + (0.5f * sin(((((v_919 * 1.89999997615814208984f) + (v_920 * 1.29999995231628417969f)) + (1.5f * sin(((v_920 * 0.69999998807907104492f) - (v_919 * 0.40000000596046447754f))))) + WaterFsUniforms.detailPhase_wakeAmp_surfScale.x))))));
            var v_922 : f32;
            var v_923 : f32;
            if ((WaterFsUniforms.wakeOffset_presScale_histGain.z > 1.0f)) {
              let v_924 = (floor(((v_918 * 3.0f) + 0.5f)) * 0.3333333432674407959f);
              v_922 = (floor(((v_921 * 3.0f) + 0.5f)) * 0.3333333432674407959f);
              v_923 = v_924;
            } else {
              v_922 = v_921;
              v_923 = v_918;
            }
            let v_925 = v_923;
            let v_926 = (0.55000001192092895508f * v_922);
            v_908 = mix((v_907 * (1.0f + (0.10000000149011611938f * v_925))), (vec3<f32>(0.69999998807907104492f, 0.81999999284744262695f, 0.83999997377395629883f) * v_43), vec3<f32>(v_926, v_926, v_926));
          }
        }
        let v_927 = v_908;
        var v_928 : vec2<f32>;
        switch(0u) {
          default: {
            var v_929 : bool;
            if ((v_55 != 0i)) {
              v_929 = (WaterFsUniforms.shoreFoam_gustOffset.x <= 0.0f);
            } else {
              v_929 = true;
            }
            var v_930 : bool;
            if (!(v_929)) {
              v_930 = (v_57 <= 0.0f);
            } else {
              v_930 = true;
            }
            if (v_930) {
              v_928 = vec2<f32>();
              break;
            }
            let v_931 = max((v_56.x - WaterFsUniforms.shoreFoam_gustOffset.y), 0.0f);
            let v_932 = (1.0f - smoothstep(0.30000001192092895508f, 1.60000002384185791016f, v_931));
            let v_933 = (v_9 * 0.44999998807907104492f);
            let v_934 = floor(v_933);
            let v_935 = fract(v_933);
            let v_936 = ((v_935 * v_935) * (vec2<f32>(3.0f) - (v_935 * 2.0f)));
            let v_937 = v_936.x;
            let v_938 = (0.64999997615814208984f * mix(mix(fract((sin(dot(v_934, vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_934 + vec2<f32>(1.0f, 0.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_937), mix(fract((sin(dot((v_934 + vec2<f32>(0.0f, 1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_934 + vec2<f32>(1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_937), v_936.y));
            let v_939 = ((v_9 * 1.29999995231628417969f) + vec2<f32>(17.0f));
            let v_940 = floor(v_939);
            let v_941 = fract(v_939);
            let v_942 = ((v_941 * v_941) * (vec2<f32>(3.0f) - (v_941 * 2.0f)));
            let v_943 = v_942.x;
            let v_944 = (v_938 + (0.34999999403953552246f * mix(mix(fract((sin(dot(v_940, vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_940 + vec2<f32>(1.0f, 0.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_943), mix(fract((sin(dot((v_940 + vec2<f32>(0.0f, 1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_940 + vec2<f32>(1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_943), v_942.y)));
            v_928 = ((vec2<f32>(v_932, (((1.0f - smoothstep(0.05000000074505805969f, 0.40000000596046447754f, v_931)) * smoothstep(0.44999998807907104492f, 0.69999998807907104492f, v_944)) * (1.0f - smoothstep(150.0f, 350.0f, length(v_854))))) * v_57) * WaterFsUniforms.shoreFoam_gustOffset.x);
          }
        }
        let v_945 = v_928;
        let v_946 = (0.40000000596046447754f * v_945.y);
        let v_947 = mix((v_927 * (1.0f - (0.11999999731779098511f * v_945.x))), (vec3<f32>(0.66000002622604370117f, 0.80000001192092895508f, 0.81999999284744262695f) * v_43), vec3<f32>(v_946, v_946, v_946));
        var v_948 : f32;
        switch(0u) {
          default: {
            if ((WaterFsUniforms.flagsB.x == 0i)) {
              v_948 = 1.0f;
              break;
            }
            let v_949 = WaterFsUniforms.sunDirection_waterShadowFloor.w;
            var v_950 : f32;
            switch(0u) {
              default: {
                let v_951 = vec4<f32>(v_60, v_3.y, v_59, 1.0f);
                let v_952 = (v_951 * transpose(WaterFsUniforms.lightViewProjection));
                let v_953 = v_952.w;
                let v_954 = (v_952.xyz / vec3<f32>(v_953, v_953, v_953));
                let v_955 = v_954.x;
                let v_956 = ((v_955 * 0.5f) + 0.5f);
                let v_957 = v_954.y;
                let v_958 = (0.5f - (v_957 * 0.5f));
                let v_959 = v_954.z;
                let v_960 = max(abs(v_955), abs(v_957));
                var v_961 : bool;
                if ((v_956 > 0.0f)) {
                  v_961 = (v_956 < 1.0f);
                } else {
                  v_961 = false;
                }
                var v_962 : bool;
                if (v_961) {
                  v_962 = (v_958 > 0.0f);
                } else {
                  v_962 = false;
                }
                var v_963 : bool;
                if (v_962) {
                  v_963 = (v_958 < 1.0f);
                } else {
                  v_963 = false;
                }
                var v_964 : bool;
                if (v_963) {
                  v_964 = (v_959 > 0.0f);
                } else {
                  v_964 = false;
                }
                var v_965 : bool;
                if (v_964) {
                  v_965 = (v_959 < 1.0f);
                } else {
                  v_965 = false;
                }
                var v_966 : f32;
                if (v_965) {
                  v_966 = select(1.0f, 0.0f, ((v_959 - 0.00018000000272877514f) > textureSampleLevel(shadowMap, shadowSmp, vec2<f32>(v_956, v_958), 0.0f).x));
                } else {
                  v_966 = 1.0f;
                }
                let v_967 = v_966;
                if ((WaterFsUniforms.flagsB.y == 0i)) {
                  v_950 = v_967;
                  break;
                }
                let v_968 = (1.0f - smoothstep(0.69999998807907104492f, 0.94999998807907104492f, v_960));
                if ((v_968 >= 1.0f)) {
                  v_950 = v_967;
                  break;
                }
                let v_969 = (v_951 * transpose(WaterFsUniforms.farLightViewProjection));
                let v_970 = v_969.w;
                let v_971 = (v_969.xyz / vec3<f32>(v_970, v_970, v_970));
                let v_972 = v_971.x;
                let v_973 = ((v_972 * 0.5f) + 0.5f);
                let v_974 = v_971.y;
                let v_975 = (0.5f - (v_974 * 0.5f));
                let v_976 = v_971.z;
                var v_977 : bool;
                if ((v_973 > 0.0f)) {
                  v_977 = (v_973 < 1.0f);
                } else {
                  v_977 = false;
                }
                var v_978 : bool;
                if (v_977) {
                  v_978 = (v_975 > 0.0f);
                } else {
                  v_978 = false;
                }
                var v_979 : bool;
                if (v_978) {
                  v_979 = (v_975 < 1.0f);
                } else {
                  v_979 = false;
                }
                var v_980 : bool;
                if (v_979) {
                  v_980 = (v_976 > 0.0f);
                } else {
                  v_980 = false;
                }
                var v_981 : bool;
                if (v_980) {
                  v_981 = (v_976 < 1.0f);
                } else {
                  v_981 = false;
                }
                var v_982 : f32;
                if (v_981) {
                  v_982 = mix(select(1.0f, 0.0f, ((v_976 - 0.00011454545165179297f) > textureSampleLevel(farShadowMap, farShadowSmp, vec2<f32>(v_973, v_975), 0.0f).x)), 1.0f, smoothstep(0.80000001192092895508f, 0.98000001907348632812f, max(abs(v_972), abs(v_974))));
                } else {
                  v_982 = 1.0f;
                }
                v_950 = mix(v_982, v_967, v_968);
              }
            }
            v_948 = mix(v_949, 1.0f, v_950);
          }
        }
        let v_983 = ((v_947 * v_948) + v_905);
        v_8 = vec4<f32>(v_983.x, v_983.y, v_983.z, 1.0f);
        break;
      }
      let v_984 = vec4<f32>(v_60, v_3.y, v_59, 1.0f);
      let v_985 = (v_984 * transpose(WaterFsUniforms.reflectionViewProjection));
      let v_986 = v_985.w;
      let v_987 = max(v_986, 0.00009999999747378752f);
      let v_988 = (v_985.xy / vec2<f32>(v_987, v_987));
      let v_989 = v_3.x;
      let v_990 = v_3.z;
      let v_991 = (vec2<f32>((sin(((v_989 * 0.09000000357627868652f) + WaterFsUniforms.reflectionRipplePhase.x)) + sin(((v_990 * 0.05000000074505805969f) - WaterFsUniforms.reflectionRipplePhase.y))), (sin(((v_990 * 0.07999999821186065674f) + WaterFsUniforms.reflectionRipplePhase.z)) + sin(((v_989 * 0.03999999910593032837f) + WaterFsUniforms.reflectionRipplePhase.w)))) * 0.00249999994412064552f);
      var v_992 : vec2<f32>;
      if (v_218) {
        v_992 = (v_853.xz * 0.07999999821186065674f);
      } else {
        v_992 = v_991;
      }
      let v_993 = v_992;
      var v_994 : bool;
      if (v_738) {
        v_994 = (v_13 == 0i);
      } else {
        v_994 = false;
      }
      var v_995 : vec2<f32>;
      if (v_994) {
        v_995 = ((v_853.xz * 0.05999999865889549255f) + (v_993 * mix(0.25f, 0.75f, v_62)));
      } else {
        v_995 = v_993;
      }
      let v_996 = v_995;
      var v_997 : vec2<f32>;
      var v_998 : f32;
      if (v_797) {
        var v_999 : f32;
        if (v_738) {
          v_999 = (1.0f - smoothstep(0.10000000149011611938f, 0.30000001192092895508f, v_855.y));
        } else {
          v_999 = 0.0f;
        }
        let v_1000 = v_999;
        let v_1001 = v_853.xz;
        let v_1002 = (v_1001 * vec2<f32>(-0.09000000357627868652f, -0.23999999463558197021f));
        let v_1003 = (v_1001 * vec2<f32>(-28.8000011444091796875f, -48.0f));
        let v_1004 = vec2<f32>(v_1000, v_1000);
        let v_1005 = mix(((round((v_1003 * 0.5f)) * 2.0f) * vec2<f32>(0.00312500004656612873f, 0.00499999988824129105f)), v_1002, v_1004);
        let v_1006 = WaterFsUniforms.nordicOptions.w;
        var v_1007 : vec2<f32>;
        if ((v_1006 == 1.0f)) {
          v_1007 = mix((round(v_1003) * vec2<f32>(0.00312500004656612873f, 0.00499999988824129105f)), v_1002, v_1004);
        } else {
          v_1007 = v_1005;
        }
        let v_1008 = (v_1006 == 2.0f);
        v_997 = select(v_1007, v_1002, vec2<bool>(v_1008, v_1008));
        v_998 = v_1000;
      } else {
        v_997 = v_996;
        v_998 = 0.0f;
      }
      let v_1009 = v_998;
      let v_1010 = v_997;
      let v_1011 = (vec2<f32>(((v_988.x * 0.5f) + 0.5f), (0.5f - (v_988.y * 0.5f))) + vec2<f32>(v_1010.x, -(v_1010.y)));
      let v_1012 = min(v_1011, (vec2<f32>(1.0f) - v_1011));
      let v_1013 = select(smoothstep(0.0f, 0.02500000037252902985f, min(v_1012.x, v_1012.y)), 0.0f, (v_986 <= 0.0f));
      let v_1014 = clamp(v_1011, vec2<f32>(0.00400000018998980522f), vec2<f32>(0.99599999189376831055f));
      let v_1015 = textureSampleLevel(reflectionTexture, reflectionSmp, v_1014, 0.0f);
      let v_1016 = v_1015.xyz;
      let v_1017 = dot(v_853, v_855);
      let v_1018 = max(0.0f, v_1017);
      let v_1019 = (1.0f - v_1018);
      let v_1020 = (v_1019 * v_1019);
      let v_1021 = mix(0.10000000149011611938f, select(0.41999998688697814941f, 0.29999998211860656738f, v_218), v_1020);
      var v_1022 : f32;
      if (v_738) {
        v_1022 = mix(0.12999999523162841797f, mix(0.37999999523162841797f, 0.25f, v_62), v_1020);
      } else {
        v_1022 = v_1021;
      }
      let v_1023 = ((v_1022 * (1.0f - (0.5f * v_81))) * v_1013);
      let v_1024 = mix(v_852, (v_1016 * vec3<f32>(0.95999997854232788086f, 0.99000000953674316406f, 1.0f)), vec3<f32>(v_1023, v_1023, v_1023));
      let v_1025 = WaterFsUniforms.glintColor_glintSparkle.xyz;
      var v_1026 : f32;
      if (any((v_1025 > vec3<f32>()))) {
        var v_1027 : f32;
        switch(0u) {
          default: {
            var v_1028 : bool;
            if (v_80) {
              v_1028 = (v_217 == 0i);
            } else {
              v_1028 = true;
            }
            if (v_1028) {
              v_1027 = 0.0f;
              break;
            }
            let v_1029 = normalize(WaterFsUniforms.sunDirection_waterShadowFloor.xyz);
            let v_1030 = -(v_855);
            let v_1031 = smoothstep(0.89999997615814208984f, 0.98500001430511474609f, dot(reflect(v_1030, v_853), v_1029));
            if ((v_1031 <= 0.0f)) {
              v_1027 = 0.0f;
              break;
            }
            let v_1032 = (v_9 + (vec2<f32>(sin(((v_59 * 0.82999998331069946289f) + (2.0f * sin((v_60 * 0.31000000238418579102f))))), sin(((v_60 * 0.70999997854232788086f) + (2.0f * sin((v_59 * 0.37000000476837158203f)))))) * 0.89999997615814208984f));
            var v_1033 : vec2<f32>;
            {
              var v_1034 : vec2<f32>;
              v_1034 = vec2<f32>();
              var v_1035 : i32;
              v_1035 = 0i;
              loop {
                let v_1036 = v_1035;
                let v_1037 = v_1034;
                if ((v_1036 < 5i)) {
                  continue;
                } else {
                  v_1033 = v_1037;
                  break;
                }

                continuing {
                  let v_1038 = WaterFsUniforms.glitterWaves[v_1036].xy;
                  let v_1039 = length(v_1038);
                  v_1034 = (v_1037 + ((v_1038 / vec2<f32>(v_1039, v_1039)) * cos((dot(v_1038, v_1032) - WaterFsUniforms.glitterWaves[v_1036].z))));
                  v_1035 = (v_1036 + 1i);
                }
              }
            }
            let v_1040 = v_1033;
            let v_1041 = dot(reflect(v_1030, normalize(vec3<f32>((v_853.x - (0.10999999940395355225f * v_1040.x)), v_853.y, (v_853.z - (0.10999999940395355225f * v_1040.y))))), v_1029);
            let v_1042 = (1.0f - (0.00120000005699694157f * (1.0f + (3.0f * min(v_10, 4.0f)))));
            let v_1043 = length(v_854);
            let v_1044 = ((((v_1031 * step(v_1042, v_1041)) * mix(0.34999999403953552246f, 1.0f, v_62)) * smoothstep(10.0f, 35.0f, v_1043)) * (1.0f - (0.89999997615814208984f * WaterFsUniforms.squallWater.w)));
            let v_1045 = WaterFsUniforms.glintColor_glintSparkle.w;
            if ((v_1045 >= 1.0f)) {
              v_1027 = v_1044;
              break;
            }
            v_1027 = ((v_1044 * step(fract((dot(floor((v_1032 * 1.70000004768371582031f)), vec2<f32>(0.61799997091293334961f, 0.38190001249313354492f)) * 7.30999994277954101562f)), v_1045)) * (1.0f - smoothstep(1.5f, 4.5f, v_10)));
          }
        }
        let v_1046 = (0.75f * v_1027);
        var v_1047 : f32;
        switch(0u) {
          default: {
            let v_1048 = WaterFsUniforms.waterLight_glintSheen.w;
            var v_1049 : bool;
            if (!((v_1048 <= 0.0f))) {
              v_1049 = (v_79 == 0i);
            } else {
              v_1049 = true;
            }
            var v_1050 : bool;
            if (!(v_1049)) {
              v_1050 = (v_217 == 0i);
            } else {
              v_1050 = true;
            }
            if (v_1050) {
              v_1047 = 0.0f;
              break;
            }
            let v_1051 = normalize(WaterFsUniforms.sunDirection_waterShadowFloor.xyz);
            let v_1052 = reflect(-(v_855), normalize(mix(v_853, vec3<f32>(0.0f, 1.0f, 0.0f), vec3<f32>(0.34999999403953552246f))));
            let v_1053 = normalize(v_1052.xz);
            let v_1054 = normalize(v_1051.xz);
            let v_1055 = v_1054.y;
            let v_1056 = v_1054.x;
            let v_1057 = abs(atan2(((v_1053.x * v_1055) - (v_1053.y * v_1056)), dot(v_1053, v_1054)));
            let v_1058 = abs((asin(clamp(v_1052.y, -1.0f, 1.0f)) - asin(clamp(v_1051.y, -1.0f, 1.0f))));
            let v_1059 = ((1.0f - smoothstep(0.03500000014901161194f, 0.09000000357627868652f, v_1057)) * (1.0f - smoothstep(0.05999999865889549255f, 0.40000000596046447754f, v_1058)));
            let v_1060 = length(v_854);
            v_1047 = ((v_1048 * floor(((((v_1059 * mix(0.40000000596046447754f, 1.0f, step(-0.25f, sin((((dot(v_9, v_1054) * 1.29999995231628417969f) + (1.60000002384185791016f * sin((dot(v_9, vec2<f32>(-(v_1055), v_1056)) * 0.44999998807907104492f)))) + WaterFsUniforms.detailPhase_wakeAmp_surfScale.x))))) * ((mix(0.60000002384185791016f, 1.0f, v_62) * smoothstep(10.0f, 35.0f, v_1060)) * (1.0f - (0.89999997615814208984f * WaterFsUniforms.squallWater.w)))) * 3.0f) + 0.34999999403953552246f))) * 0.3333333432674407959f);
          }
        }
        v_1026 = max(v_1046, v_1047);
      } else {
        v_1026 = 0.0f;
      }
      let v_1061 = v_1026;
      var v_1062 : vec3<f32>;
      var v_1063 : vec3<f32>;
      var v_1064 : f32;
      if (v_797) {
        let v_1065 = (0.03999999910593032837f + (0.95999997854232788086f * pow((1.0f - clamp(v_1017, 0.0f, 1.0f)), 3.79999995231628417969f)));
        var v_1066 : vec3<f32> = v_1016;
        v_1066.y = max(v_1015.y, (0.83999997377395629883f * v_1015.z));
        let v_1067 = v_1066;
        let v_1068 = (v_1013 * v_1065);
        let v_1069 = sqrt(mix((v_852 * v_852), (v_1067 * v_1067), vec3<f32>(v_1068, v_1068, v_1068)));
        let v_1070 = dot(v_1069, vec3<f32>(0.23999999463558197021f, 0.66000002622604370117f, 0.10000000149011611938f));
        let v_1071 = mix((round((v_1070 * 13.0f)) * 0.07692307978868484497f), v_1070, v_1009);
        let v_1072 = WaterFsUniforms.nordicOptions.w;
        var v_1073 : f32;
        if ((v_1072 == 1.0f)) {
          v_1073 = mix((round((v_1070 * 26.0f)) * 0.03846153989434242249f), v_1070, v_1009);
        } else {
          v_1073 = v_1071;
        }
        let v_1074 = select(v_1073, v_1070, (v_1072 == 2.0f));
        let v_1075 = vec3<f32>(v_1074, v_1074, v_1074);
        let v_1076 = mix(((v_1069 + v_1075) - vec3<f32>(v_1070, v_1070, v_1070)), mix(vec3<f32>(0.01600000075995922089f, 0.09000000357627868652f, 0.18999999761581420898f), vec3<f32>(0.61000001430511474609f, 0.86000001430511474609f, 0.91000002622604370117f), v_1075), vec3<f32>(0.18000000715255737305f));
        let v_1077 = min(1.0f, (round((pow(max(0.0f, dot(v_853, normalize((v_855 + normalize(WaterFsUniforms.sunDirection_waterShadowFloor.xyz))))), 940.0f) * 4.0f)) * 0.375f));
        let v_1078 = WaterFsUniforms.nordicOptions.y;
        var v_1079 : f32;
        if ((v_1078 == 1.0f)) {
          v_1079 = (v_1077 * 0.40000000596046447754f);
        } else {
          v_1079 = v_1077;
        }
        let v_1080 = select(v_1079, 0.0f, (v_1078 == 2.0f));
        v_1062 = v_1076;
        v_1063 = vec3<f32>();
        v_1064 = v_1080;
      } else {
        var v_1081 : vec3<f32>;
        var v_1082 : f32;
        if (v_218) {
          let v_1083 = normalize((v_855 + normalize(WaterFsUniforms.sunDirection_waterShadowFloor.xyz)));
          var v_1084 : vec3<f32>;
          if (v_738) {
            v_1084 = (vec3<f32>(0.09000000357627868652f, 0.10000000149011611938f, 0.08500000089406967163f) * mix(0.25f, 1.0f, v_62));
          } else {
            v_1084 = vec3<f32>(0.28000000119209289551f, 0.25f, 0.17000000178813934326f);
          }
          let v_1085 = v_1084;
          let v_1086 = pow(max(dot(v_853, v_1083), 0.0f), 96.0f);
          v_1081 = v_1085;
          v_1082 = v_1086;
        } else {
          v_1081 = vec3<f32>();
          v_1082 = 0.0f;
        }
        let v_1087 = v_1082;
        let v_1088 = v_1081;
        v_1062 = v_1024;
        v_1063 = v_1088;
        v_1064 = v_1087;
      }
      let v_1089 = v_1064;
      let v_1090 = v_1063;
      let v_1091 = v_1062;
      let v_1092 = max(v_1061, v_1089);
      var v_1093 : f32;
      switch(0u) {
        default: {
          var v_1094 : bool;
          if (!((WaterFsUniforms.terrainRect.z == 0.0f))) {
            v_1094 = (v_1092 < 0.00100000004749745131f);
          } else {
            v_1094 = true;
          }
          if (v_1094) {
            v_1093 = 1.0f;
            break;
          }
          let v_1095 = WaterFsUniforms.sunDirection_waterShadowFloor;
          let v_1096 = WaterFsUniforms.terrainRect;
          let v_1097 = v_1096.zw;
          let v_1098 = (normalize(vec2<f32>(-(v_1095.x), v_1095.z)) * v_1097);
          let v_1099 = asin(v_1095.y);
          let v_1100 = tan((v_1099 - 0.04699999839067459106f));
          let v_1101 = tan((v_1099 + 0.04699999839067459106f));
          var v_1102 : f32;
          var v_1103 : f32;
          var v_1104 : bool;
          {
            var v_1105 : f32;
            v_1105 = v_1100;
            var v_1106 : f32;
            v_1106 = 32.0f;
            var v_1107 : i32;
            v_1107 = 0i;
            loop {
              var v_1108 : f32;
              var v_1109 : f32;
              let v_1110 = v_1107;
              let v_1111 = v_1106;
              let v_1112 = v_1105;
              if ((v_1110 < 48i)) {
                let v_1113 = v_3.y;
                if (((v_1111 * v_1112) > (655.3499755859375f - v_1113))) {
                  v_1102 = 0.0f;
                  v_1103 = v_1112;
                  v_1104 = false;
                  break;
                }
                let v_1114 = (((vec2<f32>(-(v_989), v_990) - v_1096.xy) * v_1097) + (v_1098 * v_1111));
                var v_1115 : bool;
                if (!(any((v_1114 < vec2<f32>())))) {
                  v_1115 = any((v_1114 > vec2<f32>(1.0f)));
                } else {
                  v_1115 = true;
                }
                if (v_1115) {
                  v_1102 = 0.0f;
                  v_1103 = v_1112;
                  v_1104 = false;
                  break;
                }
                let v_1116 = dot(textureSampleLevel(terrainHeights, terrainSmp, v_1114, 0.0f).xy, vec2<f32>(652.79998779296875f, 2.54999995231628417969f));
                var v_1117 : f32;
                if ((v_1116 > 0.0f)) {
                  let v_1118 = max(v_1112, ((v_1116 - v_1113) / v_1111));
                  if ((v_1118 >= v_1101)) {
                    v_1102 = 0.0f;
                    v_1103 = v_1118;
                    v_1104 = true;
                    break;
                  }
                  v_1117 = v_1118;
                } else {
                  v_1117 = v_1112;
                }
                let v_1119 = v_1117;
                let v_1120 = (v_1111 + max(32.0f, (v_1111 * 0.10999999940395355225f)));
                v_1108 = v_1119;
                v_1109 = v_1120;
                continue;
              } else {
                v_1102 = 0.0f;
                v_1103 = v_1112;
                v_1104 = false;
                break;
              }

              continuing {
                let v_1121 = v_1109;
                v_1105 = v_1108;
                v_1106 = v_1121;
                v_1107 = (v_1110 + 1i);
              }
            }
          }
          let v_1122 = v_1104;
          let v_1123 = v_1103;
          let v_1124 = v_1102;
          if (v_1122) {
            v_1093 = v_1124;
            break;
          }
          v_1093 = (1.0f - smoothstep(v_1100, v_1101, v_1123));
        }
      }
      let v_1125 = v_1093;
      let v_1126 = (WaterFsUniforms.highlightTint_windowLight.xyz * (v_1089 * v_1125));
      var v_1127 : vec3<f32>;
      if (v_797) {
        v_1127 = (mix(v_1091, vec3<f32>(0.94999998807907104492f, 0.99000000953674316406f, 1.0f), v_1126) + ((vec3<f32>(0.11999999731779098511f, 0.21999999880790710449f, 0.18000000715255737305f) * clamp(v_737.x, 0.0f, 1.0f)) * v_43));
      } else {
        v_1127 = (v_1091 + (v_1090 * v_1126));
      }
      let v_1128 = v_1127;
      var v_1129 : bool;
      if (!((WaterFsUniforms.detailPhase_wakeAmp_surfScale.z > 0.0f))) {
        v_1129 = (WaterFsUniforms.flagsD.y > 0i);
      } else {
        v_1129 = true;
      }
      var v_1130 : bool;
      if (!(v_1129)) {
        v_1130 = (WaterFsUniforms.vesselMotion.y > 0.0f);
      } else {
        v_1130 = true;
      }
      var v_1131 : bool;
      if (!(v_1130)) {
        v_1131 = (WaterFsUniforms.stormArea.w > 0.0f);
      } else {
        v_1131 = true;
      }
      var v_1132 : bool;
      if (!(v_1131)) {
        v_1132 = (v_213 > 0.0f);
      } else {
        v_1132 = true;
      }
      var v_1133 : vec3<f32>;
      if (v_1132) {
        let v_1134 = ((v_737.x - v_202) - v_208);
        var v_1135 : f32;
        if ((WaterFsUniforms.flagsD.x != 0i)) {
          v_1135 = (clamp(v_734, 0.0f, 1.0f) * clamp((v_1134 * 3.33333325386047363281f), 0.0f, 1.0f));
        } else {
          v_1135 = clamp((v_1134 * 2.63157892227172851562f), 0.0f, 1.0f);
        }
        let v_1136 = (v_1135 * 0.64999997615814208984f);
        let v_1137 = ((6.28318548202514648438f / max(WaterFsUniforms.vesselShape.y, 0.00100000004749745131f)) * v_202);
        let v_1138 = length(vec3<f32>(v_1137, v_205, v_206));
        let v_1139 = max(v_1136, (0.37999999523162841797f * (smoothstep(0.89999997615814208984f, 0.99000000953674316406f, (v_1137 / max(v_1138, 0.00009999999747378752f))) * smoothstep(0.11999999731779098511f, 0.5f, v_1138))));
        let v_1140 = (0.41999998688697814941f * v_208);
        let v_1141 = length(vec3<f32>(v_1140, v_210, v_211));
        let v_1142 = max(v_1139, (0.28000000119209289551f * (smoothstep(0.89999997615814208984f, 0.99000000953674316406f, (v_1140 / max(v_1141, 0.00009999999747378752f))) * smoothstep(0.11999999731779098511f, 0.5f, v_1141))));
        let v_1143 = (0.40000000596046447754f * v_213);
        let v_1144 = length(vec3<f32>(v_1143, v_215, v_216));
        let v_1145 = max(v_1142, (0.80000001192092895508f * (smoothstep(0.89999997615814208984f, 0.99000000953674316406f, (v_1143 / max(v_1144, 0.00009999999747378752f))) * smoothstep(0.11999999731779098511f, 0.5f, v_1144))));
        let v_1146 = (v_9 - WaterFsUniforms.stormArea.xy);
        let v_1147 = max(v_180, 1.0f);
        let v_1148 = (v_1146 / vec2<f32>(v_1147, v_1147));
        let v_1149 = max(0.0f, (1.0f - dot(v_1148, v_1148)));
        var v_1150 : vec3<f32>;
        if ((WaterFsUniforms.stormArea.w > 0.0f)) {
          v_1150 = (v_1128 * (1.0f - (0.31999999284744262695f * (v_1149 * v_1149))));
        } else {
          v_1150 = v_1128;
        }
        v_1133 = mix(v_1150, (vec3<f32>(0.64999997615814208984f, 0.77999997138977050781f, 0.80000001192092895508f) * v_43), vec3<f32>(v_1145, v_1145, v_1145));
      } else {
        v_1133 = v_1128;
      }
      let v_1151 = v_1133;
      var v_1152 : vec3<f32>;
      if (v_36) {
        let v_1153 = smoothstep(0.34999999403953552246f, 0.85000002384185791016f, v_787);
        v_1152 = mix(vec3<f32>(0.68000000715255737305f, 0.81999999284744262695f, 0.85000002384185791016f), vec3<f32>(0.89999997615814208984f, 0.98000001907348632812f, 1.0f), vec3<f32>(v_1153, v_1153, v_1153));
      } else {
        v_1152 = vec3<f32>(0.64999997615814208984f, 0.77999997138977050781f, 0.80000001192092895508f);
      }
      let v_1154 = v_1152;
      var v_1155 : f32;
      if (v_36) {
        v_1155 = mix(0.55000001192092895508f, 0.81999999284744262695f, v_787);
      } else {
        v_1155 = 0.55000001192092895508f;
      }
      let v_1156 = (v_1155 * v_787);
      let v_1157 = mix(v_1151, (v_1154 * v_43), vec3<f32>(v_1156, v_1156, v_1156));
      var v_1158 : vec3<f32>;
      if (v_36) {
        v_1158 = mix(v_1157, (vec3<f32>(0.89999997615814208984f, 0.98000001907348632812f, 1.0f) * v_43), vec3<f32>(v_735, v_735, v_735));
      } else {
        v_1158 = v_1157;
      }
      let v_1159 = v_1158;
      var v_1160 : vec3<f32>;
      switch(0u) {
        default: {
          var v_1161 : f32;
          switch(0u) {
            default: {
              if ((WaterFsUniforms.flagsB.w == 0i)) {
                v_1161 = -1.0f;
                break;
              }
              let v_1162 = textureSampleLevel(sceneDepth, sceneDepthSmp, (v_1.xy * WaterFsUniforms.sceneDepthParams.zw), 0.0f).x;
              if ((v_1162 >= 1.0f)) {
                v_1161 = -1.0f;
                break;
              }
              let v_1163 = WaterFsUniforms.sceneDepthParams.x;
              let v_1164 = WaterFsUniforms.sceneDepthParams.y;
              let v_1165 = (v_1163 * v_1164);
              let v_1166 = (v_1164 - v_1163);
              let v_1167 = ((v_1165 / max((v_1164 - (v_1162 * v_1166)), 0.00000099999999747524f)) - (v_1165 / max((v_1164 - (v_1.z * v_1166)), 0.00000099999999747524f)));
              v_1161 = select(v_1167, -1.0f, (v_1167 < 0.0f));
            }
          }
          let v_1168 = v_1161;
          if ((v_1168 < 0.0f)) {
            v_1160 = v_1159;
            break;
          }
          let v_1169 = length(v_854);
          let v_1170 = ((1.0f - smoothstep(0.20000000298023223877f, (2.0f + (0.01499999966472387314f * v_1169)), v_1168)) * (1.0f - smoothstep(250.0f, 400.0f, v_1169)));
          let v_1171 = (v_1170 * smoothstep(0.25f, 0.69999998807907104492f, (0.5f + (0.5f * sin(((((v_989 * 1.89999997615814208984f) + (v_990 * 1.29999995231628417969f)) + (1.5f * sin(((v_990 * 0.69999998807907104492f) - (v_989 * 0.40000000596046447754f))))) + WaterFsUniforms.detailPhase_wakeAmp_surfScale.x))))));
          var v_1172 : f32;
          var v_1173 : f32;
          if ((WaterFsUniforms.wakeOffset_presScale_histGain.z > 1.0f)) {
            let v_1174 = (floor(((v_1170 * 3.0f) + 0.5f)) * 0.3333333432674407959f);
            v_1172 = (floor(((v_1171 * 3.0f) + 0.5f)) * 0.3333333432674407959f);
            v_1173 = v_1174;
          } else {
            v_1172 = v_1171;
            v_1173 = v_1170;
          }
          let v_1175 = v_1173;
          let v_1176 = (0.55000001192092895508f * v_1172);
          v_1160 = mix((v_1159 * (1.0f + (0.10000000149011611938f * v_1175))), (vec3<f32>(0.69999998807907104492f, 0.81999999284744262695f, 0.83999997377395629883f) * v_43), vec3<f32>(v_1176, v_1176, v_1176));
        }
      }
      let v_1177 = v_1160;
      var v_1178 : vec2<f32>;
      switch(0u) {
        default: {
          var v_1179 : bool;
          if ((v_55 != 0i)) {
            v_1179 = (WaterFsUniforms.shoreFoam_gustOffset.x <= 0.0f);
          } else {
            v_1179 = true;
          }
          var v_1180 : bool;
          if (!(v_1179)) {
            v_1180 = (v_57 <= 0.0f);
          } else {
            v_1180 = true;
          }
          if (v_1180) {
            v_1178 = vec2<f32>();
            break;
          }
          let v_1181 = max((v_56.x - WaterFsUniforms.shoreFoam_gustOffset.y), 0.0f);
          let v_1182 = (1.0f - smoothstep(0.30000001192092895508f, 1.60000002384185791016f, v_1181));
          let v_1183 = (v_9 * 0.44999998807907104492f);
          let v_1184 = floor(v_1183);
          let v_1185 = fract(v_1183);
          let v_1186 = ((v_1185 * v_1185) * (vec2<f32>(3.0f) - (v_1185 * 2.0f)));
          let v_1187 = v_1186.x;
          let v_1188 = (0.64999997615814208984f * mix(mix(fract((sin(dot(v_1184, vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_1184 + vec2<f32>(1.0f, 0.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_1187), mix(fract((sin(dot((v_1184 + vec2<f32>(0.0f, 1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_1184 + vec2<f32>(1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_1187), v_1186.y));
          let v_1189 = ((v_9 * 1.29999995231628417969f) + vec2<f32>(17.0f));
          let v_1190 = floor(v_1189);
          let v_1191 = fract(v_1189);
          let v_1192 = ((v_1191 * v_1191) * (vec2<f32>(3.0f) - (v_1191 * 2.0f)));
          let v_1193 = v_1192.x;
          let v_1194 = (v_1188 + (0.34999999403953552246f * mix(mix(fract((sin(dot(v_1190, vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_1190 + vec2<f32>(1.0f, 0.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_1193), mix(fract((sin(dot((v_1190 + vec2<f32>(0.0f, 1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_1190 + vec2<f32>(1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_1193), v_1192.y)));
          v_1178 = ((vec2<f32>(v_1182, (((1.0f - smoothstep(0.05000000074505805969f, 0.40000000596046447754f, v_1181)) * smoothstep(0.44999998807907104492f, 0.69999998807907104492f, v_1194)) * (1.0f - smoothstep(150.0f, 350.0f, length(v_854))))) * v_57) * WaterFsUniforms.shoreFoam_gustOffset.x);
        }
      }
      let v_1195 = v_1178;
      let v_1196 = (0.40000000596046447754f * v_1195.y);
      let v_1197 = (v_1061 * v_1125);
      let v_1198 = mix(mix((v_1177 * (1.0f - (0.11999999731779098511f * v_1195.x))), (vec3<f32>(0.66000002622604370117f, 0.80000001192092895508f, 0.81999999284744262695f) * v_43), vec3<f32>(v_1196, v_1196, v_1196)), v_1025, vec3<f32>(v_1197, v_1197, v_1197));
      var v_1199 : vec4<f32>;
      switch(0u) {
        default: {
          let v_1200 = smoothstep(0.5f, 1.0f, v_904);
          if ((v_1200 <= 0.0f)) {
            v_1199 = vec4<f32>();
            break;
          }
          var v_1201 : f32;
          var v_1202 : vec3<f32>;
          {
            var v_1203 : vec3<f32>;
            v_1203 = vec3<f32>();
            var v_1204 : f32;
            v_1204 = 0.0f;
            var v_1205 : i32;
            v_1205 = -4i;
            loop {
              var v_1206 : vec3<f32>;
              var v_1207 : f32;
              let v_1208 = v_1205;
              let v_1209 = v_1204;
              let v_1210 = v_1203;
              if ((v_1208 <= 10i)) {
                let v_1211 = f32(v_1208);
                let v_1212 = (v_1014.y - ((v_1211 * 2.0f) * WaterFsUniforms.objectLives_reflTexel.w));
                var v_1213 : bool;
                if (!((v_1212 < 0.0f))) {
                  v_1213 = (v_1212 > 1.0f);
                } else {
                  v_1213 = true;
                }
                if (v_1213) {
                  v_1206 = v_1210;
                  v_1207 = v_1209;
                  continue;
                }
                let v_1214 = textureSampleLevel(reflectionTexture, reflectionSmp, vec2<f32>(v_1014.x, v_1212), 0.0f);
                let v_1215 = ((smoothstep(0.20000000298023223877f, 0.36000001430511474609f, (v_1214.x - v_1214.z)) * smoothstep(0.51999998092651367188f, 0.69999998807907104492f, v_1214.y)) * (1.0f - (abs(v_1211) / select(12.0f, 6.0f, (v_1208 < 0i)))));
                let v_1216 = (v_1215 > v_1209);
                let v_1217 = select(v_1210, v_1214.xyz, vec3<bool>(v_1216, v_1216, v_1216));
                let v_1218 = select(v_1209, v_1215, v_1216);
                v_1206 = v_1217;
                v_1207 = v_1218;
                continue;
              } else {
                v_1201 = v_1209;
                v_1202 = v_1210;
                break;
              }

              continuing {
                let v_1219 = v_1207;
                v_1203 = v_1206;
                v_1204 = v_1219;
                v_1205 = (v_1208 + 1i);
              }
            }
          }
          let v_1220 = v_1202;
          v_1199 = vec4<f32>(v_1220.x, v_1220.y, v_1220.z, ((floor((((v_1201 * (mix(0.25f, 1.0f, step(-0.34999999403953552246f, (sin((((v_59 * 1.89999997615814208984f) + (1.39999997615814208984f * sin((v_60 * 0.55000001192092895508f)))) + WaterFsUniforms.detailPhase_wakeAmp_surfScale.x)) + (0.60000002384185791016f * sin((((v_60 * 2.70000004768371582031f) - (v_59 * 0.80000001192092895508f)) + WaterFsUniforms.detailPhase_wakeAmp_surfScale.y)))))) * mix(1.0f, 0.75f, v_62))) * 3.0f) + 0.30000001192092895508f)) * 0.3333333432674407959f) * v_1200));
        }
      }
      let v_1221 = v_1199;
      let v_1222 = (v_1221.w * v_1013);
      let v_1223 = mix(v_1198, v_1221.xyz, vec3<f32>(v_1222, v_1222, v_1222));
      var v_1224 : f32;
      switch(0u) {
        default: {
          if ((WaterFsUniforms.flagsB.x == 0i)) {
            v_1224 = 1.0f;
            break;
          }
          let v_1225 = WaterFsUniforms.sunDirection_waterShadowFloor.w;
          var v_1226 : f32;
          switch(0u) {
            default: {
              let v_1227 = (v_984 * transpose(WaterFsUniforms.lightViewProjection));
              let v_1228 = v_1227.w;
              let v_1229 = (v_1227.xyz / vec3<f32>(v_1228, v_1228, v_1228));
              let v_1230 = v_1229.x;
              let v_1231 = ((v_1230 * 0.5f) + 0.5f);
              let v_1232 = v_1229.y;
              let v_1233 = (0.5f - (v_1232 * 0.5f));
              let v_1234 = v_1229.z;
              let v_1235 = max(abs(v_1230), abs(v_1232));
              var v_1236 : bool;
              if ((v_1231 > 0.0f)) {
                v_1236 = (v_1231 < 1.0f);
              } else {
                v_1236 = false;
              }
              var v_1237 : bool;
              if (v_1236) {
                v_1237 = (v_1233 > 0.0f);
              } else {
                v_1237 = false;
              }
              var v_1238 : bool;
              if (v_1237) {
                v_1238 = (v_1233 < 1.0f);
              } else {
                v_1238 = false;
              }
              var v_1239 : bool;
              if (v_1238) {
                v_1239 = (v_1234 > 0.0f);
              } else {
                v_1239 = false;
              }
              var v_1240 : bool;
              if (v_1239) {
                v_1240 = (v_1234 < 1.0f);
              } else {
                v_1240 = false;
              }
              var v_1241 : f32;
              if (v_1240) {
                v_1241 = select(1.0f, 0.0f, ((v_1234 - 0.00018000000272877514f) > textureSampleLevel(shadowMap, shadowSmp, vec2<f32>(v_1231, v_1233), 0.0f).x));
              } else {
                v_1241 = 1.0f;
              }
              let v_1242 = v_1241;
              if ((WaterFsUniforms.flagsB.y == 0i)) {
                v_1226 = v_1242;
                break;
              }
              let v_1243 = (1.0f - smoothstep(0.69999998807907104492f, 0.94999998807907104492f, v_1235));
              if ((v_1243 >= 1.0f)) {
                v_1226 = v_1242;
                break;
              }
              let v_1244 = (v_984 * transpose(WaterFsUniforms.farLightViewProjection));
              let v_1245 = v_1244.w;
              let v_1246 = (v_1244.xyz / vec3<f32>(v_1245, v_1245, v_1245));
              let v_1247 = v_1246.x;
              let v_1248 = ((v_1247 * 0.5f) + 0.5f);
              let v_1249 = v_1246.y;
              let v_1250 = (0.5f - (v_1249 * 0.5f));
              let v_1251 = v_1246.z;
              var v_1252 : bool;
              if ((v_1248 > 0.0f)) {
                v_1252 = (v_1248 < 1.0f);
              } else {
                v_1252 = false;
              }
              var v_1253 : bool;
              if (v_1252) {
                v_1253 = (v_1250 > 0.0f);
              } else {
                v_1253 = false;
              }
              var v_1254 : bool;
              if (v_1253) {
                v_1254 = (v_1250 < 1.0f);
              } else {
                v_1254 = false;
              }
              var v_1255 : bool;
              if (v_1254) {
                v_1255 = (v_1251 > 0.0f);
              } else {
                v_1255 = false;
              }
              var v_1256 : bool;
              if (v_1255) {
                v_1256 = (v_1251 < 1.0f);
              } else {
                v_1256 = false;
              }
              var v_1257 : f32;
              if (v_1256) {
                v_1257 = mix(select(1.0f, 0.0f, ((v_1251 - 0.00011454545165179297f) > textureSampleLevel(farShadowMap, farShadowSmp, vec2<f32>(v_1248, v_1250), 0.0f).x)), 1.0f, smoothstep(0.80000001192092895508f, 0.98000001907348632812f, max(abs(v_1247), abs(v_1249))));
              } else {
                v_1257 = 1.0f;
              }
              v_1226 = mix(v_1257, v_1242, v_1243);
            }
          }
          v_1224 = mix(v_1225, 1.0f, v_1226);
        }
      }
      let v_1258 = ((v_1223 * v_1224) + v_905);
      v_8 = vec4<f32>(v_1258.x, v_1258.y, v_1258.z, 1.0f);
    }
  }
  v = v_8;
}

@fragment
fn main(@builtin(position) v_1259 : vec4<f32>, @location(1u) v_1260 : vec4<f32>, @location(2u) v_1261 : vec3<f32>, @location(3u) v_1262 : vec3<f32>) -> @location(0u) vec4<f32> {
  main_inner(v_1259, v_1260, v_1261, v_1262);
  return v;
}
