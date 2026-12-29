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
              let v_255 = normalize(WaterFsUniforms.waveParameters[0i].xy);
              var v_256 : vec3<f32>;
              {
                var v_257 : vec3<f32>;
                v_257 = vec3<f32>();
                var v_258 : i32;
                v_258 = 0i;
                loop {
                  let v_259 = v_258;
                  let v_260 = v_257;
                  if ((v_259 < 10i)) {
                    continue;
                  } else {
                    v_256 = v_260;
                    break;
                  }

                  continuing {
                    let v_261 = WaterFsUniforms.waveParameters[v_259];
                    let v_262 = v_261.xy;
                    let v_263 = (dot(v_262, (v_9 + (v_255 * v_252.y))) - v_261.w);
                    let v_264 = sin(v_263);
                    let v_265 = v_261.z;
                    let v_266 = (length(v_262) * v_265);
                    let v_267 = (v_262 * ((v_265 * cos(v_263)) * (1.0f + ((2.0f * v_266) * v_264))));
                    v_257 = (v_260 + vec3<f32>((v_265 * (v_264 + (v_266 * ((v_264 * v_264) - 0.5f)))), v_267.x, v_267.y));
                    v_258 = (v_259 + 1i);
                  }
                }
              }
              let v_268 = v_256;
              let v_269 = v_268.yz;
              let v_270 = v_252.x;
              let v_271 = v_268.x;
              var v_272 : vec3<f32> = vec3<f32>(v_268.x, (((((v_269 + (vec2<f32>(v_253.y, v_254.y) * dot(v_269, v_255)))).xy * v_270) + (vec2<f32>(v_253.x, v_254.x) * v_271))).xy);
              v_272.x = (v_271 * v_270);
              v_224 = v_272;
              break;
            }
            var v_273 : vec3<f32>;
            {
              var v_274 : vec3<f32>;
              v_274 = vec3<f32>();
              var v_275 : i32;
              v_275 = 0i;
              loop {
                var v_276 : vec3<f32>;
                let v_277 = v_275;
                let v_278 = v_274;
                if ((v_277 < 3i)) {
                  let v_279 = WaterFsUniforms.waveParameters[v_277];
                  var v_280 : f32;
                  if ((v_217 != 0i)) {
                    v_280 = (1.0f - smoothstep(0.64999997615814208984f, 2.5f, (length(v_279.xy) * v_10)));
                  } else {
                    v_280 = 1.0f;
                  }
                  let v_281 = v_280;
                  let v_282 = v_279.xy;
                  let v_283 = (dot(v_282, v_9) - v_279.w);
                  let v_284 = v_279.z;
                  let v_285 = (v_282 * ((v_284 * cos(v_283)) * v_281));
                  v_276 = (v_278 + vec3<f32>((v_284 * sin(v_283)), v_285.x, v_285.y));
                  continue;
                } else {
                  v_273 = v_278;
                  break;
                }

                continuing {
                  v_274 = v_276;
                  v_275 = (v_277 + 1i);
                }
              }
            }
            v_224 = v_273;
          }
        }
        let v_286 = v_224;
        var v_287 : f32;
        if (v_36) {
          var v_288 : f32;
          switch(0u) {
            default: {
              let v_289 = normalize(WaterFsUniforms.waveParameters[0i].xy);
              let v_290 = dot(v_286.yz, v_289);
              let v_291 = vec2<f32>(dot(v_9, v_289), dot(v_9, vec2<f32>(-(v_289.y), v_289.x)));
              let v_292 = (v_291 * vec2<f32>(0.69999998807907104492f, 0.37000000476837158203f));
              let v_293 = floor(v_292);
              let v_294 = fract(v_292);
              let v_295 = ((v_294 * v_294) * (vec2<f32>(3.0f) - (v_294 * 2.0f)));
              let v_296 = v_295.x;
              let v_297 = mix(mix(fract((sin(dot(v_293, vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_293 + vec2<f32>(1.0f, 0.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_296), mix(fract((sin(dot((v_293 + vec2<f32>(0.0f, 1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_293 + vec2<f32>(1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_296), v_295.y);
              let v_298 = (v_291 * vec2<f32>(3.09999990463256835938f, 1.79999995231628417969f));
              let v_299 = floor(v_298);
              let v_300 = fract(v_298);
              let v_301 = ((v_300 * v_300) * (vec2<f32>(3.0f) - (v_300 * 2.0f)));
              let v_302 = v_301.x;
              let v_303 = mix(mix(fract((sin(dot(v_299, vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_299 + vec2<f32>(1.0f, 0.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_302), mix(fract((sin(dot((v_299 + vec2<f32>(0.0f, 1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_299 + vec2<f32>(1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_302), v_301.y);
              let v_304 = smoothstep(0.17000000178813934326f, 0.38999998569488525391f, ((0.18000000715255737305f * (v_297 - 0.5f)) - v_290));
              let v_305 = smoothstep(0.30000001192092895508f, 0.77999997138977050781f, ((0.55000001192092895508f * v_297) + (0.44999998807907104492f * v_303)));
              let v_306 = ((smoothstep(0.60000002384185791016f, 1.70000004768371582031f, v_286.x) * v_304) * v_305);
              if (v_115) {
                v_288 = v_306;
                break;
              }
              var v_307 : vec2<f32>;
              if (v_16) {
                let v_308 = clamp(((v_9 - WaterFsUniforms.coastRect.xy) * v_15), vec2<f32>(), vec2<f32>(46.99900054931640625f));
                let v_309 = vec2<u32>(v_308);
                let v_310 = fract(v_308);
                let v_311 = ((v_309.y * 48u) + v_309.x);
                let v_312 = (vec2<f32>(0.0f, f32((((WaterFsUniforms.coastNodes[(v_311 / 8u)][((v_311 / 2u) % 4u)] >> ((16u * (v_311 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                let v_313 = (v_309 + vec2<u32>(1u, 0u));
                let v_314 = ((v_313.y * 48u) + v_313.x);
                let v_315 = (vec2<f32>(0.0f, f32((((WaterFsUniforms.coastNodes[(v_314 / 8u)][((v_314 / 2u) % 4u)] >> ((16u * (v_314 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                let v_316 = (v_309 + vec2<u32>(0u, 1u));
                let v_317 = ((v_316.y * 48u) + v_316.x);
                let v_318 = (vec2<f32>(0.0f, f32((((WaterFsUniforms.coastNodes[(v_317 / 8u)][((v_317 / 2u) % 4u)] >> ((16u * (v_317 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                let v_319 = (v_309 + vec2<u32>(1u));
                let v_320 = ((v_319.y * 48u) + v_319.x);
                let v_321 = (vec2<f32>(0.0f, f32((((WaterFsUniforms.coastNodes[(v_320 / 8u)][((v_320 / 2u) % 4u)] >> ((16u * (v_320 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                let v_322 = v_310.x;
                let v_323 = vec2<f32>(v_322, v_322);
                let v_324 = v_310.y;
                v_307 = mix(mix(v_312, v_315, v_323), mix(v_318, v_321, v_323), vec2<f32>(v_324, v_324));
              } else {
                v_307 = vec2<f32>(1.0f, 0.0f);
              }
              if ((v_307.y <= 0.25f)) {
                v_288 = v_306;
                break;
              }
              var v_325 : f32;
              switch(0u) {
                default: {
                  if (v_115) {
                    v_325 = 1.0f;
                    break;
                  }
                  var v_326 : vec2<f32>;
                  if (v_16) {
                    let v_327 = clamp(((v_9 - WaterFsUniforms.coastRect.xy) * v_15), vec2<f32>(), vec2<f32>(46.99900054931640625f));
                    let v_328 = vec2<u32>(v_327);
                    let v_329 = fract(v_327);
                    let v_330 = ((v_328.y * 48u) + v_328.x);
                    let v_331 = (vec2<f32>(f32(((WaterFsUniforms.coastNodes[(v_330 / 8u)][((v_330 / 2u) % 4u)] >> ((16u * (v_330 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                    let v_332 = (v_328 + vec2<u32>(1u, 0u));
                    let v_333 = ((v_332.y * 48u) + v_332.x);
                    let v_334 = (vec2<f32>(f32(((WaterFsUniforms.coastNodes[(v_333 / 8u)][((v_333 / 2u) % 4u)] >> ((16u * (v_333 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                    let v_335 = (v_328 + vec2<u32>(0u, 1u));
                    let v_336 = ((v_335.y * 48u) + v_335.x);
                    let v_337 = (vec2<f32>(f32(((WaterFsUniforms.coastNodes[(v_336 / 8u)][((v_336 / 2u) % 4u)] >> ((16u * (v_336 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                    let v_338 = (v_328 + vec2<u32>(1u));
                    let v_339 = ((v_338.y * 48u) + v_338.x);
                    let v_340 = (vec2<f32>(f32(((WaterFsUniforms.coastNodes[(v_339 / 8u)][((v_339 / 2u) % 4u)] >> ((16u * (v_339 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                    let v_341 = v_329.x;
                    let v_342 = vec2<f32>(v_341, v_341);
                    let v_343 = v_329.y;
                    v_326 = mix(mix(v_331, v_334, v_342), mix(v_337, v_340, v_342), vec2<f32>(v_343, v_343));
                  } else {
                    v_326 = vec2<f32>(1.0f, 0.0f);
                  }
                  let v_344 = v_326;
                  var v_345 : vec2<f32>;
                  if (v_16) {
                    let v_346 = clamp((((v_9 - (v_289 * 18.0f)) - WaterFsUniforms.coastRect.xy) * v_15), vec2<f32>(), vec2<f32>(46.99900054931640625f));
                    let v_347 = vec2<u32>(v_346);
                    let v_348 = fract(v_346);
                    let v_349 = ((v_347.y * 48u) + v_347.x);
                    let v_350 = (vec2<f32>(f32(((WaterFsUniforms.coastNodes[(v_349 / 8u)][((v_349 / 2u) % 4u)] >> ((16u * (v_349 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                    let v_351 = (v_347 + vec2<u32>(1u, 0u));
                    let v_352 = ((v_351.y * 48u) + v_351.x);
                    let v_353 = (vec2<f32>(f32(((WaterFsUniforms.coastNodes[(v_352 / 8u)][((v_352 / 2u) % 4u)] >> ((16u * (v_352 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                    let v_354 = (v_347 + vec2<u32>(0u, 1u));
                    let v_355 = ((v_354.y * 48u) + v_354.x);
                    let v_356 = (vec2<f32>(f32(((WaterFsUniforms.coastNodes[(v_355 / 8u)][((v_355 / 2u) % 4u)] >> ((16u * (v_355 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                    let v_357 = (v_347 + vec2<u32>(1u));
                    let v_358 = ((v_357.y * 48u) + v_357.x);
                    let v_359 = (vec2<f32>(f32(((WaterFsUniforms.coastNodes[(v_358 / 8u)][((v_358 / 2u) % 4u)] >> ((16u * (v_358 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                    let v_360 = v_348.x;
                    let v_361 = vec2<f32>(v_360, v_360);
                    let v_362 = v_348.y;
                    v_345 = mix(mix(v_350, v_353, v_361), mix(v_356, v_359, v_361), vec2<f32>(v_362, v_362));
                  } else {
                    v_345 = vec2<f32>(1.0f, 0.0f);
                  }
                  let v_363 = v_345;
                  var v_364 : vec2<f32>;
                  if (v_16) {
                    let v_365 = clamp((((v_9 - (v_289 * 30.0f)) - WaterFsUniforms.coastRect.xy) * v_15), vec2<f32>(), vec2<f32>(46.99900054931640625f));
                    let v_366 = vec2<u32>(v_365);
                    let v_367 = fract(v_365);
                    let v_368 = ((v_366.y * 48u) + v_366.x);
                    let v_369 = (vec2<f32>(f32(((WaterFsUniforms.coastNodes[(v_368 / 8u)][((v_368 / 2u) % 4u)] >> ((16u * (v_368 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                    let v_370 = (v_366 + vec2<u32>(1u, 0u));
                    let v_371 = ((v_370.y * 48u) + v_370.x);
                    let v_372 = (vec2<f32>(f32(((WaterFsUniforms.coastNodes[(v_371 / 8u)][((v_371 / 2u) % 4u)] >> ((16u * (v_371 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                    let v_373 = (v_366 + vec2<u32>(0u, 1u));
                    let v_374 = ((v_373.y * 48u) + v_373.x);
                    let v_375 = (vec2<f32>(f32(((WaterFsUniforms.coastNodes[(v_374 / 8u)][((v_374 / 2u) % 4u)] >> ((16u * (v_374 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                    let v_376 = (v_366 + vec2<u32>(1u));
                    let v_377 = ((v_376.y * 48u) + v_376.x);
                    let v_378 = (vec2<f32>(f32(((WaterFsUniforms.coastNodes[(v_377 / 8u)][((v_377 / 2u) % 4u)] >> ((16u * (v_377 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                    let v_379 = v_367.x;
                    let v_380 = vec2<f32>(v_379, v_379);
                    let v_381 = v_367.y;
                    v_364 = mix(mix(v_369, v_372, v_380), mix(v_375, v_378, v_380), vec2<f32>(v_381, v_381));
                  } else {
                    v_364 = vec2<f32>(1.0f, 0.0f);
                  }
                  let v_382 = v_364;
                  let v_383 = (smoothstep(0.10000000149011611938f, 0.41999998688697814941f, v_363.x) * smoothstep(0.34999999403953552246f, 0.80000001192092895508f, v_382.x));
                  v_325 = max(smoothstep(0.28000000119209289551f, 0.72000002861022949219f, v_344.x), v_383);
                }
              }
              let v_384 = v_325;
              if ((v_384 <= 0.00499999988824129105f)) {
                v_288 = v_306;
                break;
              }
              var v_385 : vec2<f32>;
              var v_386 : vec2<f32>;
              var v_387 : vec2<f32>;
              if (v_16) {
                let v_388 = clamp(((v_9 - WaterFsUniforms.coastRect.xy) * v_15), vec2<f32>(), vec2<f32>(46.99900054931640625f));
                let v_389 = vec2<u32>(v_388);
                let v_390 = fract(v_388);
                let v_391 = ((v_389.y * 48u) + v_389.x);
                let v_392 = (vec2<f32>(0.0f, f32((((WaterFsUniforms.coastNodes[(v_391 / 8u)][((v_391 / 2u) % 4u)] >> ((16u * (v_391 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                let v_393 = (v_389 + vec2<u32>(1u, 0u));
                let v_394 = ((v_393.y * 48u) + v_393.x);
                let v_395 = (vec2<f32>(0.0f, f32((((WaterFsUniforms.coastNodes[(v_394 / 8u)][((v_394 / 2u) % 4u)] >> ((16u * (v_394 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                let v_396 = (v_389 + vec2<u32>(0u, 1u));
                let v_397 = ((v_396.y * 48u) + v_396.x);
                let v_398 = (vec2<f32>(0.0f, f32((((WaterFsUniforms.coastNodes[(v_397 / 8u)][((v_397 / 2u) % 4u)] >> ((16u * (v_397 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                let v_399 = (v_389 + vec2<u32>(1u));
                let v_400 = ((v_399.y * 48u) + v_399.x);
                let v_401 = (vec2<f32>(0.0f, f32((((WaterFsUniforms.coastNodes[(v_400 / 8u)][((v_400 / 2u) % 4u)] >> ((16u * (v_400 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                let v_402 = v_390.x;
                let v_403 = vec2<f32>(v_402, v_402);
                let v_404 = v_390.y;
                let v_405 = vec2<f32>(v_404, v_404);
                let v_406 = mix(mix(v_392, v_395, v_403), mix(v_398, v_401, v_403), v_405);
                let v_407 = (mix((v_395 - v_392), (v_401 - v_398), v_405) * v_15);
                v_385 = (mix((v_398 - v_392), (v_401 - v_395), v_403) * v_15);
                v_386 = v_407;
                v_387 = v_406;
              } else {
                v_385 = vec2<f32>();
                v_386 = vec2<f32>();
                v_387 = vec2<f32>(1.0f, 0.0f);
              }
              let v_408 = v_387;
              let v_409 = v_386;
              let v_410 = v_385;
              let v_411 = v_408.y;
              var v_412 : vec3<f32>;
              {
                var v_413 : vec3<f32>;
                v_413 = vec3<f32>();
                var v_414 : i32;
                v_414 = 0i;
                loop {
                  let v_415 = v_414;
                  let v_416 = v_413;
                  if ((v_415 < 10i)) {
                    continue;
                  } else {
                    v_412 = v_416;
                    break;
                  }

                  continuing {
                    let v_417 = WaterFsUniforms.waveParameters[v_415];
                    let v_418 = v_417.xy;
                    let v_419 = (dot(v_418, (v_9 + (v_289 * v_411))) - v_417.w);
                    let v_420 = sin(v_419);
                    let v_421 = v_417.z;
                    let v_422 = (length(v_418) * v_421);
                    let v_423 = (v_418 * ((v_421 * cos(v_419)) * (1.0f + ((2.0f * v_422) * v_420))));
                    v_413 = (v_416 + vec3<f32>((v_421 * (v_420 + (v_422 * ((v_420 * v_420) - 0.5f)))), v_423.x, v_423.y));
                    v_414 = (v_415 + 1i);
                  }
                }
              }
              let v_424 = v_412;
              let v_425 = v_424.yz;
              let v_426 = dot(((v_425 + (vec2<f32>(v_409.y, v_410.y) * dot(v_425, v_289)))).xy, v_289);
              let v_427 = (v_291 * vec2<f32>(0.85000002384185791016f, 0.41999998688697814941f));
              let v_428 = floor(v_427);
              let v_429 = fract(v_427);
              let v_430 = ((v_429 * v_429) * (vec2<f32>(3.0f) - (v_429 * 2.0f)));
              let v_431 = v_430.x;
              let v_432 = mix(mix(fract((sin(dot(v_428, vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_428 + vec2<f32>(1.0f, 0.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_431), mix(fract((sin(dot((v_428 + vec2<f32>(0.0f, 1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_428 + vec2<f32>(1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_431), v_430.y);
              let v_433 = (v_291 * vec2<f32>(3.59999990463256835938f, 2.20000004768371582031f));
              let v_434 = floor(v_433);
              let v_435 = fract(v_433);
              let v_436 = ((v_435 * v_435) * (vec2<f32>(3.0f) - (v_435 * 2.0f)));
              let v_437 = v_436.x;
              let v_438 = smoothstep(0.23999999463558197021f, 0.74000000953674316406f, ((0.55000001192092895508f * v_432) + (0.44999998807907104492f * mix(mix(fract((sin(dot(v_434, vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_434 + vec2<f32>(1.0f, 0.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_437), mix(fract((sin(dot((v_434 + vec2<f32>(0.0f, 1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_434 + vec2<f32>(1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_437), v_436.y))));
              let v_439 = (smoothstep(0.34999999403953552246f, 4.19999980926513671875f, v_411) * v_384);
              let v_440 = (v_432 - 0.5f);
              let v_441 = smoothstep(0.09000000357627868652f, 0.30000001192092895508f, ((0.15999999642372131348f * v_440) - v_426));
              let v_442 = v_424.x;
              v_288 = max(v_306, max((((v_439 * v_441) * smoothstep(0.21999999880790710449f, 1.04999995231628417969f, v_442)) * v_438), ((((smoothstep(3.79999995231628417969f, 4.94999980926513671875f, v_411) * v_384) * smoothstep(-0.28000000119209289551f, 0.55000001192092895508f, (v_442 + (0.23999999463558197021f * v_440)))) * v_438) * 0.89999997615814208984f)));
            }
          }
          v_287 = (v_288 * (1.0f - smoothstep(WaterFsUniforms.wavePatch.z, WaterFsUniforms.wavePatch.w, v_12)));
        } else {
          v_287 = 0.0f;
        }
        let v_443 = v_287;
        let v_444 = WaterFsUniforms.cameraPosition_crossingTime.w;
        var v_445 : vec3<f32>;
        switch(0u) {
          default: {
            let v_446 = (v_9 - WaterFsUniforms.wakeOffset_presScale_histGain.xy);
            let v_447 = (24.0f - v_446.x);
            let v_448 = (v_447 * 0.25f);
            let v_449 = (v_444 - v_448);
            let v_450 = WaterFsUniforms.detailPhase_wakeAmp_surfScale.z;
            var v_451 : bool;
            if (!((v_450 == 0.0f))) {
              v_451 = (v_448 <= 0.0f);
            } else {
              v_451 = true;
            }
            var v_452 : bool;
            if (!(v_451)) {
              v_452 = (v_448 >= 12.0f);
            } else {
              v_452 = true;
            }
            var v_453 : bool;
            if (!(v_452)) {
              v_453 = (v_449 <= 0.0f);
            } else {
              v_453 = true;
            }
            var v_454 : bool;
            if (!(v_453)) {
              v_454 = (v_449 >= 12.0f);
            } else {
              v_454 = true;
            }
            if (v_454) {
              v_445 = vec3<f32>();
              break;
            }
            let v_455 = (v_446.y + 8.0f);
            let v_456 = sqrt(((v_455 * v_455) + 0.25f));
            let v_457 = (v_456 - (2.40000009536743164062f * v_449));
            if ((abs(v_457) >= 5.0f)) {
              v_445 = vec3<f32>();
              break;
            }
            let v_458 = (1.0f - ((v_457 * v_457) * 0.03999999910593032837f));
            let v_459 = (1.04719758033752441406f * v_457);
            let v_460 = sin(v_459);
            let v_461 = (((v_460 * v_458) * v_458) * v_458);
            let v_462 = (v_458 * (v_458 * (((1.04719758033752441406f * cos(v_459)) * v_458) - (((v_460 * 6.0f) * v_457) * 0.03999999910593032837f))));
            let v_463 = sin((v_447 * 0.06544984877109527588f));
            let v_464 = sin((v_449 * 0.26179939508438110352f));
            let v_465 = (v_463 * v_463);
            let v_466 = (v_464 * v_464);
            let v_467 = (0.26179939508438110352f * sin((v_447 * 0.13089969754219055176f)));
            let v_468 = (v_465 * v_466);
            let v_469 = (v_468 * v_462);
            v_445 = (vec3<f32>((v_468 * v_461), (((((v_467 * v_466) - (v_465 * (0.26179939508438110352f * sin((v_449 * 0.52359879016876220703f))))) * v_461) + (v_469 * 2.40000009536743164062f)) * -0.25f), ((v_469 * v_455) / v_456)) * v_450);
          }
        }
        let v_470 = v_445;
        var v_471 : f32;
        var v_472 : vec3<f32>;
        var v_473 : i32;
        switch(0u) {
          default: {
            let v_474 = WaterFsUniforms.flagsD.x;
            if ((v_474 != 0i)) {
              var v_475 : f32;
              var v_476 : vec3<f32>;
              switch(0u) {
                default: {
                  let v_477 = textureDimensions(objectWakeData, 0i);
                  let v_478 = vec2<f32>(f32(v_477.x), f32(v_477.y));
                  if ((WaterFsUniforms.flagsD.w != 0i)) {
                    let v_479 = ((v_9 - WaterFsUniforms.stampRect.xy) * WaterFsUniforms.stampRect.z);
                    let v_480 = v_479.x;
                    let v_481 = WaterFsUniforms.stampRect.w;
                    var v_482 : bool;
                    if ((v_480 >= v_481)) {
                      v_482 = (v_479.y >= v_481);
                    } else {
                      v_482 = false;
                    }
                    var v_483 : bool;
                    if (v_482) {
                      v_483 = (v_480 <= (1.0f - v_481));
                    } else {
                      v_483 = false;
                    }
                    var v_484 : bool;
                    if (v_483) {
                      v_484 = (v_479.y <= (1.0f - v_481));
                    } else {
                      v_484 = false;
                    }
                    if (v_484) {
                      let v_485 = textureSampleLevel(stampField, stampFieldSmp, v_479, 0.0f);
                      v_475 = v_485.w;
                      v_476 = v_485.xyz;
                      break;
                    }
                    let v_486 = WaterFsUniforms.flagsE.x;
                    var v_487 : f32;
                    var v_488 : vec3<f32>;
                    {
                      var v_489 : vec3<f32>;
                      v_489 = vec3<f32>();
                      var v_490 : f32;
                      v_490 = 0.0f;
                      var v_491 : i32;
                      v_491 = 0i;
                      loop {
                        var v_492 : vec3<f32>;
                        var v_493 : f32;
                        let v_494 = v_491;
                        let v_495 = v_490;
                        let v_496 = v_489;
                        if ((v_494 < 256i)) {
                          if ((v_494 >= v_486)) {
                            v_487 = v_495;
                            v_488 = v_496;
                            break;
                          }
                          let v_497 = i32((textureSampleLevel(objectWakeData, objectWakeSmp, ((vec2<f32>(f32(v_494), 2.0f) + vec2<f32>(0.5f)) / v_478), 0.0f).x + 0.5f));
                          let v_498 = f32(v_497);
                          let v_499 = textureSampleLevel(objectWakeData, objectWakeSmp, ((vec2<f32>(v_498, 0.0f) + vec2<f32>(0.5f)) / v_478), 0.0f);
                          let v_500 = textureSampleLevel(objectWakeData, objectWakeSmp, ((vec2<f32>(v_498, 1.0f) + vec2<f32>(0.5f)) / v_478), 0.0f);
                          var v_501 : bool;
                          if ((v_497 >= WaterFsUniforms.flagsD.z)) {
                            v_501 = (WaterFsUniforms.objectLives_reflTexel.y > 0.0f);
                          } else {
                            v_501 = false;
                          }
                          var v_502 : f32;
                          if (v_501) {
                            v_502 = WaterFsUniforms.objectLives_reflTexel.y;
                          } else {
                            v_502 = WaterFsUniforms.objectLives_reflTexel.x;
                          }
                          let v_503 = v_502;
                          var v_504 : f32;
                          var v_505 : vec3<f32>;
                          switch(0u) {
                            default: {
                              let v_506 = (v_9 - v_499.xy);
                              let v_507 = v_499.zw;
                              let v_508 = dot(v_506, v_507);
                              let v_509 = v_500.x;
                              if ((abs(v_508) >= v_509)) {
                                v_504 = v_495;
                                v_505 = vec3<f32>();
                                break;
                              }
                              let v_510 = vec2<f32>(-(v_499.w), v_499.z);
                              let v_511 = dot(v_506, v_510);
                              let v_512 = sqrt(((v_511 * v_511) + 0.25f));
                              let v_513 = v_500.y;
                              let v_514 = v_500.w;
                              let v_515 = (v_513 - (v_508 * v_514));
                              let v_516 = ((v_512 - 0.89999997615814208984f) - (2.40000009536743164062f * v_515));
                              var v_517 : bool;
                              if (!((v_516 <= -7.0f))) {
                                v_517 = (v_516 >= 2.0f);
                              } else {
                                v_517 = true;
                              }
                              if (v_517) {
                                v_504 = v_495;
                                v_505 = vec3<f32>();
                                break;
                              }
                              let v_518 = (0.25f + (0.25f * step(0.0f, v_516)));
                              let v_519 = (v_516 * v_516);
                              let v_520 = max(0.0f, (1.0f - ((v_519 * v_518) * v_518)));
                              let v_521 = (v_516 + 4.5f);
                              let v_522 = max(0.0f, (1.0f - ((v_521 * v_521) * 0.15999999642372131348f)));
                              let v_523 = (((v_520 * v_520) * v_520) - (((0.28000000119209289551f * v_522) * v_522) * v_522));
                              let v_524 = clamp((v_515 * 1.53846156597137451172f), 0.0f, 1.0f);
                              let v_525 = (0.25f * v_503);
                              let v_526 = clamp(((v_515 - ((0.75f * v_503) - (v_509 * v_514))) / v_525), 0.0f, 1.0f);
                              let v_527 = ((v_524 * v_524) * (3.0f - (2.0f * v_524)));
                              let v_528 = (1.0f - ((v_526 * v_526) * (3.0f - (2.0f * v_526))));
                              let v_529 = smoothstep(0.0f, 0.30000001192092895508f, v_513);
                              let v_530 = ((v_529 * v_527) * v_528);
                              let v_531 = (1.57079637050628662109f * (v_508 / v_509));
                              let v_532 = cos(v_531);
                              let v_533 = (v_532 * v_532);
                              let v_534 = ((((v_507 * ((((-3.14159274101257324219f / v_509) * v_532) * sin(v_531)) * v_523)) + (((v_510 * (v_511 / v_512)) + (v_507 * (2.40000009536743164062f * v_514))) * (v_533 * ((((((-6.0f * v_516) * v_518) * v_518) * v_520) * v_520) + (((v_521 * 0.26879999041557312012f) * v_522) * v_522))))) * v_530) - (v_507 * (((v_514 * v_533) * v_523) * (v_529 * (((((6.0f * v_524) * (1.0f - v_524)) * 1.53846156597137451172f) * v_528) - ((((v_527 * 6.0f) * v_526) * (1.0f - v_526)) / v_525))))));
                              let v_535 = max(0.0f, (1.0f - (v_519 * 4.93827152252197265625f)));
                              let v_536 = ((0.55000001192092895508f + (0.22499999403953552246f * sin(((2.29999995231628417969f * v_508) + (3.0f * v_515))))) + (0.22499999403953552246f * sin(((5.09999990463256835938f * v_508) - (4.19999980926513671875f * v_515)))));
                              let v_537 = v_500.z;
                              v_504 = (v_495 + ((((((clamp((v_537 * 0.55555558204650878906f), 0.0f, 1.0f) * v_533) * v_530) * v_535) * v_535) * v_535) * v_536));
                              v_505 = (vec3<f32>(((v_530 * v_533) * v_523), v_534.x, v_534.y) * v_537);
                            }
                          }
                          let v_538 = v_505;
                          let v_539 = v_504;
                          v_492 = (v_496 + v_538);
                          v_493 = v_539;
                          continue;
                        } else {
                          v_487 = v_495;
                          v_488 = v_496;
                          break;
                        }

                        continuing {
                          let v_540 = v_493;
                          v_489 = v_492;
                          v_490 = v_540;
                          v_491 = (v_494 + 1i);
                        }
                      }
                    }
                    let v_541 = v_488;
                    v_475 = v_487;
                    v_476 = v_541;
                    break;
                  }
                  let v_542 = WaterFsUniforms.flagsD.y;
                  var v_543 : f32;
                  var v_544 : vec3<f32>;
                  {
                    var v_545 : vec3<f32>;
                    v_545 = vec3<f32>();
                    var v_546 : f32;
                    v_546 = 0.0f;
                    var v_547 : i32;
                    v_547 = 0i;
                    loop {
                      var v_548 : vec3<f32>;
                      var v_549 : f32;
                      let v_550 = v_547;
                      let v_551 = v_546;
                      let v_552 = v_545;
                      if ((v_550 < 256i)) {
                        if ((v_550 >= v_542)) {
                          v_543 = v_551;
                          v_544 = v_552;
                          break;
                        }
                        let v_553 = f32(v_550);
                        let v_554 = textureSampleLevel(objectWakeData, objectWakeSmp, ((vec2<f32>(v_553, 0.0f) + vec2<f32>(0.5f)) / v_478), 0.0f);
                        let v_555 = textureSampleLevel(objectWakeData, objectWakeSmp, ((vec2<f32>(v_553, 1.0f) + vec2<f32>(0.5f)) / v_478), 0.0f);
                        var v_556 : bool;
                        if ((v_550 >= WaterFsUniforms.flagsD.z)) {
                          v_556 = (WaterFsUniforms.objectLives_reflTexel.y > 0.0f);
                        } else {
                          v_556 = false;
                        }
                        var v_557 : f32;
                        if (v_556) {
                          v_557 = WaterFsUniforms.objectLives_reflTexel.y;
                        } else {
                          v_557 = WaterFsUniforms.objectLives_reflTexel.x;
                        }
                        let v_558 = v_557;
                        var v_559 : f32;
                        var v_560 : vec3<f32>;
                        switch(0u) {
                          default: {
                            let v_561 = (v_9 - v_554.xy);
                            let v_562 = v_554.zw;
                            let v_563 = dot(v_561, v_562);
                            let v_564 = v_555.x;
                            if ((abs(v_563) >= v_564)) {
                              v_559 = v_551;
                              v_560 = vec3<f32>();
                              break;
                            }
                            let v_565 = vec2<f32>(-(v_554.w), v_554.z);
                            let v_566 = dot(v_561, v_565);
                            let v_567 = sqrt(((v_566 * v_566) + 0.25f));
                            let v_568 = v_555.y;
                            let v_569 = v_555.w;
                            let v_570 = (v_568 - (v_563 * v_569));
                            let v_571 = ((v_567 - 0.89999997615814208984f) - (2.40000009536743164062f * v_570));
                            var v_572 : bool;
                            if (!((v_571 <= -7.0f))) {
                              v_572 = (v_571 >= 2.0f);
                            } else {
                              v_572 = true;
                            }
                            if (v_572) {
                              v_559 = v_551;
                              v_560 = vec3<f32>();
                              break;
                            }
                            let v_573 = (0.25f + (0.25f * step(0.0f, v_571)));
                            let v_574 = (v_571 * v_571);
                            let v_575 = max(0.0f, (1.0f - ((v_574 * v_573) * v_573)));
                            let v_576 = (v_571 + 4.5f);
                            let v_577 = max(0.0f, (1.0f - ((v_576 * v_576) * 0.15999999642372131348f)));
                            let v_578 = (((v_575 * v_575) * v_575) - (((0.28000000119209289551f * v_577) * v_577) * v_577));
                            let v_579 = clamp((v_570 * 1.53846156597137451172f), 0.0f, 1.0f);
                            let v_580 = (0.25f * v_558);
                            let v_581 = clamp(((v_570 - ((0.75f * v_558) - (v_564 * v_569))) / v_580), 0.0f, 1.0f);
                            let v_582 = ((v_579 * v_579) * (3.0f - (2.0f * v_579)));
                            let v_583 = (1.0f - ((v_581 * v_581) * (3.0f - (2.0f * v_581))));
                            let v_584 = smoothstep(0.0f, 0.30000001192092895508f, v_568);
                            let v_585 = ((v_584 * v_582) * v_583);
                            let v_586 = (1.57079637050628662109f * (v_563 / v_564));
                            let v_587 = cos(v_586);
                            let v_588 = (v_587 * v_587);
                            let v_589 = ((((v_562 * ((((-3.14159274101257324219f / v_564) * v_587) * sin(v_586)) * v_578)) + (((v_565 * (v_566 / v_567)) + (v_562 * (2.40000009536743164062f * v_569))) * (v_588 * ((((((-6.0f * v_571) * v_573) * v_573) * v_575) * v_575) + (((v_576 * 0.26879999041557312012f) * v_577) * v_577))))) * v_585) - (v_562 * (((v_569 * v_588) * v_578) * (v_584 * (((((6.0f * v_579) * (1.0f - v_579)) * 1.53846156597137451172f) * v_583) - ((((v_582 * 6.0f) * v_581) * (1.0f - v_581)) / v_580))))));
                            let v_590 = max(0.0f, (1.0f - (v_574 * 4.93827152252197265625f)));
                            let v_591 = ((0.55000001192092895508f + (0.22499999403953552246f * sin(((2.29999995231628417969f * v_563) + (3.0f * v_570))))) + (0.22499999403953552246f * sin(((5.09999990463256835938f * v_563) - (4.19999980926513671875f * v_570)))));
                            let v_592 = v_555.z;
                            v_559 = (v_551 + ((((((clamp((v_592 * 0.55555558204650878906f), 0.0f, 1.0f) * v_588) * v_585) * v_590) * v_590) * v_590) * v_591));
                            v_560 = (vec3<f32>(((v_585 * v_588) * v_578), v_589.x, v_589.y) * v_592);
                          }
                        }
                        let v_593 = v_560;
                        let v_594 = v_559;
                        v_548 = (v_552 + v_593);
                        v_549 = v_594;
                        continue;
                      } else {
                        v_543 = v_551;
                        v_544 = v_552;
                        break;
                      }

                      continuing {
                        let v_595 = v_549;
                        v_545 = v_548;
                        v_546 = v_595;
                        v_547 = (v_550 + 1i);
                      }
                    }
                  }
                  let v_596 = v_544;
                  v_475 = v_543;
                  v_476 = v_596;
                }
              }
              let v_597 = v_476;
              v_471 = v_475;
              v_472 = v_597;
              v_473 = v_474;
              break;
            }
            let v_598 = min(WaterFsUniforms.flagsD.y, 64i);
            var v_599 : f32;
            var v_600 : f32;
            var v_601 : vec2<f32>;
            var v_602 : vec2<f32>;
            {
              var v_603 : f32;
              v_603 = 0.0f;
              var v_604 : vec2<f32>;
              v_604 = vec2<f32>();
              var v_605 : vec2<f32>;
              v_605 = vec2<f32>();
              var v_606 : f32;
              v_606 = 0.0f;
              var v_607 : i32;
              v_607 = 0i;
              loop {
                var v_608 : f32;
                var v_609 : vec2<f32>;
                var v_610 : vec2<f32>;
                var v_611 : f32;
                let v_612 = v_607;
                let v_613 = v_606;
                let v_614 = v_605;
                let v_615 = v_604;
                let v_616 = v_603;
                if ((v_612 < v_598)) {
                  let v_617 = WaterFsLegacyWakes.playerWakeOrigins[v_612];
                  let v_618 = WaterFsLegacyWakes.playerWakeParameters[v_612];
                  let v_619 = (v_9 - v_617.xy);
                  let v_620 = v_617.zw;
                  let v_621 = vec2<f32>(-(v_617.w), v_617.z);
                  let v_622 = dot(v_619, v_620);
                  let v_623 = v_618.x;
                  if ((abs(v_622) >= v_623)) {
                    v_608 = v_616;
                    v_609 = v_615;
                    v_610 = v_614;
                    v_611 = v_613;
                    continue;
                  }
                  let v_624 = v_618.w;
                  let v_625 = (v_618.y - (v_622 * v_624));
                  var v_626 : bool;
                  if (!((v_625 <= 0.40000000596046447754f))) {
                    v_626 = (v_625 >= 20.0f);
                  } else {
                    v_626 = true;
                  }
                  if (v_626) {
                    v_608 = v_616;
                    v_609 = v_615;
                    v_610 = v_614;
                    v_611 = v_613;
                    continue;
                  }
                  let v_627 = dot(v_619, v_621);
                  let v_628 = sqrt(((v_627 * v_627) + 0.25f));
                  let v_629 = ((v_628 - 0.89999997615814208984f) - (1.60000002384185791016f * v_625));
                  if ((abs(v_629) >= 4.5f)) {
                    v_608 = v_616;
                    v_609 = v_615;
                    v_610 = v_614;
                    v_611 = v_613;
                    continue;
                  }
                  let v_630 = (v_623 * v_623);
                  let v_631 = (1.0f - ((v_622 * v_622) / v_630));
                  let v_632 = (1.0f - ((v_629 * v_629) * 0.04938271641731262207f));
                  let v_633 = ((v_631 * v_631) * v_631);
                  let v_634 = ((v_632 * v_632) * v_632);
                  let v_635 = (-(v_620) * v_624);
                  let v_636 = ((v_621 * (v_627 / v_628)) - (v_635 * 1.60000002384185791016f));
                  let v_637 = (v_633 * v_634);
                  let v_638 = ((v_620 * (((((-6.0f * v_622) / v_630) * v_631) * v_631) * v_634)) + (v_636 * (v_633 * (((v_629 * -0.29629629850387573242f) * v_632) * v_632))));
                  let v_639 = clamp((v_625 - 0.40000000596046447754f), 0.0f, 1.0f);
                  let v_640 = clamp(((v_625 - 14.0f) * 0.16666667163372039795f), 0.0f, 1.0f);
                  let v_641 = ((v_639 * v_639) * (3.0f - (2.0f * v_639)));
                  let v_642 = (1.0f - ((v_640 * v_640) * (3.0f - (2.0f * v_640))));
                  let v_643 = (v_641 * v_642);
                  let v_644 = (1.04719758033752441406f * (v_629 - (1.39999997615814208984f * v_625)));
                  let v_645 = sin(v_644);
                  let v_646 = v_618.z;
                  let v_647 = ((v_646 * v_643) * v_645);
                  let v_648 = (v_614 + ((v_638 * v_647) + ((((v_635 * (((((6.0f * v_639) * (1.0f - v_639)) * v_642) - ((v_641 * v_640) * (1.0f - v_640))) * v_645)) + ((v_636 - (v_635 * 1.39999997615814208984f)) * (v_643 * (1.04719758033752441406f * cos(v_644))))) * v_646) * v_637)));
                  v_608 = (v_616 + (v_637 * v_647));
                  v_609 = (v_615 + v_638);
                  v_610 = v_648;
                  v_611 = (v_613 + v_637);
                  continue;
                } else {
                  v_599 = v_613;
                  v_600 = v_616;
                  v_601 = v_615;
                  v_602 = v_614;
                  break;
                }

                continuing {
                  let v_649 = v_611;
                  let v_650 = v_610;
                  let v_651 = v_609;
                  v_603 = v_608;
                  v_604 = v_651;
                  v_605 = v_650;
                  v_606 = v_649;
                  v_607 = (v_612 + 1i);
                }
              }
            }
            let v_652 = v_602;
            let v_653 = v_601;
            let v_654 = v_600;
            let v_655 = v_599;
            let v_656 = (1.0f + (v_655 * v_655));
            let v_657 = sqrt(v_656);
            let v_658 = (v_652 - (v_653 * ((v_654 * v_655) / v_656)));
            v_471 = 0.0f;
            v_472 = (vec3<f32>(v_654, v_658.x, v_658.y) / vec3<f32>(v_657, v_657, v_657));
            v_473 = v_474;
          }
        }
        let v_659 = v_473;
        let v_660 = v_472;
        let v_661 = (v_470 + v_660);
        let v_662 = v_661.x;
        let v_663 = ((v_661.yz * v_201) + (v_203 * v_662));
        let v_664 = (v_471 * v_201);
        let v_665 = (((vec3<f32>((v_662 * v_201), v_663.x, v_663.y) + vec3<f32>(v_202, v_205, v_206)) + vec3<f32>(v_208, v_210, v_211)) + vec3<f32>(v_213, v_215, v_216));
        let v_666 = (v_286.yz + v_665.yz);
        var v_667 : vec2<f32>;
        if ((v_14 != 0i)) {
          let v_668 = WaterFsUniforms.wavePatch.w;
          let v_669 = WaterFsUniforms.wavePatch.z;
          let v_670 = (v_668 - v_669);
          let v_671 = clamp(((v_12 - v_669) / v_670), 0.0f, 1.0f);
          let v_672 = max(v_12, 0.00100000004749745131f);
          v_667 = ((v_666 * (1.0f - ((v_671 * v_671) * (3.0f - (2.0f * v_671))))) + (((v_11 * (((-6.0f * v_671) * (1.0f - v_671)) / v_670)) / vec2<f32>(v_672, v_672)) * (v_286.x + v_665.x)));
        } else {
          v_667 = v_666;
        }
        let v_673 = v_667;
        var v_674 : bool;
        if ((v_217 != 0i)) {
          v_674 = (v_659 == 0i);
        } else {
          v_674 = false;
        }
        var v_675 : vec2<f32>;
        if (v_674) {
          v_675 = (v_673 * mix(0.55000001192092895508f, 1.0f, v_62));
        } else {
          v_675 = v_673;
        }
        let v_676 = v_675;
        let v_677 = normalize(vec3<f32>(-(v_676.x), 1.0f, -(v_676.y)));
        let v_678 = (v_44 * (vec3<f32>(0.77999997138977050781f, 0.93999999761581420898f, 1.0f) * (0.94999998807907104492f + (0.34999999403953552246f * dot(v_677.xz, vec2<f32>(0.69999998807907104492f))))));
        v_219 = v_665;
        v_220 = v_677;
        v_221 = v_443;
        v_222 = v_664;
        v_223 = v_678;
      } else {
        v_219 = vec3<f32>();
        v_220 = v_45;
        v_221 = 0.0f;
        v_222 = 0.0f;
        v_223 = (v_44 * vec3<f32>(0.72000002861022949219f, 0.89999997615814208984f, 1.0f));
      }
      let v_679 = v_223;
      let v_680 = v_222;
      let v_681 = v_221;
      let v_682 = v_220;
      let v_683 = v_219;
      let v_684 = (v_217 != 0i);
      var v_685 : vec3<f32>;
      var v_686 : vec3<f32>;
      if (v_684) {
        var v_687 : vec2<f32>;
        var v_688 : vec2<f32>;
        if (v_36) {
          let v_689 = normalize(WaterFsUniforms.waveParameters[0i].xy);
          let v_690 = normalize((v_689 + (vec2<f32>(v_689.y, -(v_689.x)) * 0.15999999642372131348f)));
          v_687 = v_689;
          v_688 = v_690;
        } else {
          v_687 = vec2<f32>(-0.60000002384185791016f, -0.80000001192092895508f);
          v_688 = vec2<f32>(0.80000001192092895508f, -0.60000002384185791016f);
        }
        let v_691 = v_688;
        let v_692 = v_687;
        let v_693 = ((dot(v_692, v_9) * 1.64999997615814208984f) - WaterFsUniforms.detailPhase_wakeAmp_surfScale.x);
        let v_694 = ((dot(v_691, v_9) * 3.70000004768371582031f) - WaterFsUniforms.detailPhase_wakeAmp_surfScale.y);
        let v_695 = (v_682.xz + (((((v_692 * cos(v_693)) * (1.0f - smoothstep(0.64999997615814208984f, 2.5f, (1.64999997615814208984f * v_10)))) + (((v_691 * cos(v_694)) * 0.44999998807907104492f) * (1.0f - smoothstep(0.64999997615814208984f, 2.5f, (3.70000004768371582031f * v_10))))) * mix(0.00400000018998980522f, 0.03500000014901161194f, v_62)) * (1.0f + (1.20000004768371582031f * v_81))));
        let v_696 = normalize(vec3<f32>(v_695.x, v_682.y, v_695.y));
        let v_697 = (v_679 * mix(vec3<f32>(0.97000002861022949219f, 1.00999999046325683594f, 1.0f), vec3<f32>(1.03999996185302734375f, 1.07000005245208740234f, 0.98000001907348632812f), vec3<f32>(v_62, v_62, v_62)));
        let v_698 = ((1.0f - smoothstep(0.80000001192092895508f, 2.0f, v_56.y)) * v_57);
        let v_699 = ((1.0f - smoothstep(0.5f, 4.0f, v_56.x)) * v_57);
        let v_700 = (0.34999999403953552246f * v_698);
        let v_701 = ((mix(v_697, ((v_697 * vec3<f32>(1.05999994277954101562f, 1.10000002384185791016f, 1.0f)) + vec3<f32>(0.01999999955296516418f, 0.02999999932944774628f, 0.00999999977648258209f)), vec3<f32>(v_700, v_700, v_700)) * (1.0f + (0.05999999865889549255f * v_699))) * (1.0f - (0.14000000059604644775f * v_81)));
        v_685 = v_696;
        v_686 = v_701;
      } else {
        v_685 = v_682;
        v_686 = v_679;
      }
      let v_702 = v_686;
      let v_703 = v_685;
      var v_704 : f32;
      var v_705 : vec2<f32>;
      var v_706 : i32;
      switch(0u) {
        default: {
          let v_707 = WaterFsUniforms.flagsE.y;
          if ((v_707 == 0i)) {
            v_704 = 0.0f;
            v_705 = vec2<f32>();
            v_706 = v_707;
            break;
          }
          let v_708 = (v_9 - WaterFsUniforms.historyRect.xy);
          let v_709 = WaterFsUniforms.historyRect.z;
          let v_710 = (v_708 * v_709);
          let v_711 = (min(v_710, (vec2<f32>(1.0f) - v_710)) * (1.0f / v_709));
          let v_712 = smoothstep(0.0f, WaterFsUniforms.historyRect.w, min(v_711.x, v_711.y));
          if ((v_712 <= 0.0f)) {
            v_704 = 0.0f;
            v_705 = vec2<f32>();
            v_706 = v_707;
            break;
          }
          let v_713 = max(f32(textureDimensions(historyField, 0i).x), 1.0f);
          let v_714 = (1.0f / v_713);
          let v_715 = textureSampleLevel(historyField, historyFieldSmp, v_710, 0.0f);
          let v_716 = vec2<f32>(v_714, 0.0f);
          let v_717 = textureSampleLevel(historyField, historyFieldSmp, (v_710 + v_716), 0.0f).y;
          let v_718 = WaterFsUniforms.historyDecode.x;
          let v_719 = WaterFsUniforms.historyDecode.y;
          let v_720 = (textureSampleLevel(historyField, historyFieldSmp, (v_710 - v_716), 0.0f).y - v_718);
          let v_721 = vec2<f32>(0.0f, v_714);
          let v_722 = (textureSampleLevel(historyField, historyFieldSmp, (v_710 + v_721), 0.0f).y - v_718);
          let v_723 = (textureSampleLevel(historyField, historyFieldSmp, (v_710 - v_721), 0.0f).y - v_718);
          let v_724 = dot(v_9, vec2<f32>(-0.60000002384185791016f, -0.80000001192092895508f));
          let v_725 = dot(v_9, vec2<f32>(0.80000001192092895508f, -0.60000002384185791016f));
          let v_726 = ((0.25f * sin((((v_725 * 3.40000009536743164062f) + (1.60000002384185791016f * sin((v_724 * 0.44999998807907104492f)))) + (0.80000001192092895508f * sin(((v_724 * 1.29999995231628417969f) + (v_725 * 0.69999998807907104492f))))))) * (0.60000002384185791016f + (0.40000000596046447754f * sin(((v_724 * 0.89999997615814208984f) + (2.0f * sin((v_725 * 1.10000002384185791016f))))))));
          let v_727 = (v_712 * smoothstep((v_726 + 0.30000001192092895508f), (v_726 + 0.64999997615814208984f), v_715.x));
          let v_728 = (1.0f - smoothstep(0.34999999403953552246f, 0.89999997615814208984f, v_10));
          let v_729 = (2.0f / (v_713 * v_709));
          let v_730 = ((((vec2<f32>((v_719 * ((v_717 - v_718) - v_720)), (v_719 * (v_722 - v_723))) / vec2<f32>(v_729, v_729)) * WaterFsUniforms.wakeOffset_presScale_histGain.w) * v_712) * v_728);
          v_704 = v_727;
          v_705 = v_730;
          v_706 = v_707;
        }
      }
      let v_731 = v_706;
      let v_732 = v_705;
      let v_733 = v_704;
      var v_734 : f32;
      if (v_684) {
        v_734 = mix(1.25f, 0.85000002384185791016f, v_62);
      } else {
        v_734 = 1.0f;
      }
      let v_735 = (v_732 * v_734);
      var v_736 : vec3<f32>;
      var v_737 : vec3<f32>;
      if ((v_731 != 0i)) {
        let v_738 = v_703.y;
        let v_739 = normalize(vec3<f32>((v_703.x - (v_735.x * v_738)), v_738, (v_703.z - (v_735.y * v_738))));
        let v_740 = (v_702 * (1.0f + (0.34999999403953552246f * dot(v_735, vec2<f32>(0.69999998807907104492f)))));
        v_736 = v_739;
        v_737 = v_740;
      } else {
        v_736 = v_703;
        v_737 = v_702;
      }
      let v_741 = v_737;
      let v_742 = v_736;
      let v_743 = (WaterFsUniforms.flagsC.y != 0i);
      var v_744 : vec3<f32>;
      var v_745 : vec3<f32>;
      if (v_743) {
        let v_746 = max(f32(textureDimensions(nordicTile, 0i).x), 1.0f);
        let v_747 = vec2<f32>(v_746, v_746);
        let v_748 = (((v_9 * vec2<f32>(0.28000000119209289551f, 0.18000000715255737305f)) - WaterFsUniforms.shoreFoam_gustOffset.zw) / v_747);
        let v_749 = smoothstep(0.20000000298023223877f, 0.69999998807907104492f, textureSampleLevel(nordicTile, nordicTileSmp, v_748, 0.0f).z);
        var v_750 : vec2<f32>;
        var v_751 : vec2<f32>;
        var v_752 : vec2<f32>;
        var v_753 : vec2<f32>;
        if (v_36) {
          let v_754 = normalize(WaterFsUniforms.waveParameters[0i].xy);
          let v_755 = vec2<f32>(-(v_754.y), v_754.x);
          let v_756 = normalize((v_754 + (v_755 * 0.14000000059604644775f)));
          let v_757 = normalize((v_754 - (v_755 * 0.18000000715255737305f)));
          v_750 = v_754;
          v_751 = v_754;
          v_752 = v_757;
          v_753 = v_756;
        } else {
          v_750 = vec2<f32>(0.28000000119209289551f, 0.95999997854232788086f);
          v_751 = vec2<f32>(0.05999999865889549255f, 0.99800002574920654297f);
          v_752 = vec2<f32>(0.70999997854232788086f, 0.70399999618530273438f);
          v_753 = vec2<f32>(-0.81999999284744262695f, 0.57200002670288085938f);
        }
        let v_758 = v_753;
        let v_759 = v_752;
        let v_760 = v_751;
        let v_761 = v_750;
        let v_762 = WaterFsUniforms.nordicPhase.x;
        let v_763 = vec2<f32>(v_761.y, -(v_761.x));
        let v_764 = ((vec2<f32>((0.63999998569488525391f * dot(v_9, v_763)), dot(v_9, v_761)) * 4.0f) - vec2<f32>(0.0f, v_762));
        let v_765 = log2(max(1.0f, (v_10 * 4.0f)));
        let v_766 = (textureSampleLevel(nordicTile, nordicTileSmp, (v_764 / v_747), v_765).xy - vec2<f32>(0.50196081399917602539f));
        let v_767 = WaterFsUniforms.nordicPhase.y;
        let v_768 = vec2<f32>(v_758.y, -(v_758.x));
        let v_769 = ((vec2<f32>((0.63999998569488525391f * dot(v_9, v_768)), dot(v_9, v_758)) * 10.0f) - vec2<f32>(0.0f, v_767));
        let v_770 = log2(max(1.0f, (v_10 * 10.0f)));
        let v_771 = (textureSampleLevel(nordicTile, nordicTileSmp, (v_769 / v_747), v_770).xy - vec2<f32>(0.50196081399917602539f));
        let v_772 = WaterFsUniforms.nordicPhase.z;
        let v_773 = vec2<f32>(v_759.y, -(v_759.x));
        let v_774 = ((vec2<f32>((0.63999998569488525391f * dot(v_9, v_773)), dot(v_9, v_759)) * 17.0f) - vec2<f32>(0.0f, v_772));
        let v_775 = log2(max(1.0f, (v_10 * 17.0f)));
        let v_776 = (textureSampleLevel(nordicTile, nordicTileSmp, (v_774 / v_747), v_775).xy - vec2<f32>(0.50196081399917602539f));
        let v_777 = WaterFsUniforms.nordicPhase.w;
        let v_778 = vec2<f32>(v_760.y, -(v_760.x));
        let v_779 = ((vec2<f32>((0.63999998569488525391f * dot(v_9, v_778)), dot(v_9, v_760)) * 32.0f) - vec2<f32>(0.0f, v_777));
        let v_780 = log2(max(1.0f, (v_10 * 32.0f)));
        let v_781 = (textureSampleLevel(nordicTile, nordicTileSmp, (v_779 / v_747), v_780).xy - vec2<f32>(0.50196081399917602539f));
        let v_782 = (((((v_763 * (0.63999998569488525391f * v_766.x)) + (v_761 * v_766.y)) + ((((v_768 * (0.63999998569488525391f * v_771.x)) + (v_758 * v_771.y)) + ((v_773 * (0.63999998569488525391f * v_776.x)) + (v_759 * v_776.y))) * 0.87000000476837158203f)) + (((v_778 * (0.63999998569488525391f * v_781.x)) + (v_760 * v_781.y)) * 0.55000001192092895508f)) * (0.31999999284744262695f + (0.75999999046325683594f * v_749)));
        let v_783 = WaterFsUniforms.nordicOptions.x;
        var v_784 : vec2<f32>;
        if ((v_783 == 1.0f)) {
          v_784 = (v_782 * 0.5f);
        } else {
          v_784 = v_782;
        }
        let v_785 = v_784;
        var v_786 : vec2<f32>;
        if ((v_783 == 2.0f)) {
          v_786 = (v_785 * 1.5f);
        } else {
          v_786 = v_785;
        }
        let v_787 = v_786;
        var v_788 : vec2<f32>;
        if (v_684) {
          v_788 = (v_787 * mix(0.44999998807907104492f, 1.0f, v_62));
        } else {
          v_788 = v_787;
        }
        let v_789 = v_788;
        let v_790 = normalize((v_742 - (vec3<f32>(v_789.x, 0.0f, v_789.y) * v_742.y)));
        let v_791 = WaterFsUniforms.nordicOptions.z;
        let v_792 = (v_791 == 1.0f);
        let v_793 = (v_791 == 2.0f);
        let v_794 = select(select(vec3<f32>(0.02500000037252902985f, 0.28999999165534973145f, 0.36000001430511474609f), vec3<f32>(0.04500000178813934326f, 0.25f, 0.43999999761581420898f), vec3<bool>(v_792, v_792, v_792)), vec3<f32>(0.05000000074505805969f, 0.33000001311302185059f, 0.28999999165534973145f), vec3<bool>(v_793, v_793, v_793));
        var v_795 : bool;
        if (v_684) {
          v_795 = (v_55 != 0i);
        } else {
          v_795 = false;
        }
        var v_796 : vec3<f32>;
        if (v_795) {
          v_796 = (v_794 + ((vec3<f32>(0.15999999642372131348f, 0.15000000596046447754f, 0.03999999910593032837f) * exp((vec3<f32>(-1.12999999523162841797f, -0.41999998688697814941f, -0.28999999165534973145f) * v_56.y))) * v_57));
        } else {
          v_796 = v_794;
        }
        let v_797 = ((v_796 * v_43) * (1.0f + clamp(dot(v_789, vec2<f32>(0.64999997615814208984f, 1.14999997615814208984f)), -0.36000001430511474609f, 0.43999999761581420898f)));
        v_744 = v_790;
        v_745 = v_797;
      } else {
        v_744 = v_742;
        v_745 = v_741;
      }
      let v_798 = v_745;
      let v_799 = v_744;
      let v_800 = (WaterFsUniforms.cameraPosition_crossingTime.xyz - v_3);
      let v_801 = normalize(v_800);
      var v_802 : vec3<f32>;
      var v_803 : f32;
      switch(0u) {
        default: {
          let v_804 = WaterFsUniforms.highlightTint_windowLight.w;
          let v_805 = WaterFsUniforms.flagsC.z;
          var v_806 : bool;
          if ((v_805 != 0i)) {
            v_806 = (v_804 <= 0.0f);
          } else {
            v_806 = true;
          }
          if (v_806) {
            v_802 = vec3<f32>();
            v_803 = v_804;
            break;
          }
          let v_807 = textureDimensions(lightClusters, 0i);
          let v_808 = vec2<f32>(f32(v_807.x), f32(v_807.y));
          var v_809 : vec2<i32>;
          var v_810 : bool;
          switch(0u) {
            default: {
              let v_811 = (v_805 == 2i);
              if (v_811) {
                v_809 = vec2<i32>(0i, WaterFsUniforms.flagsC.w);
                v_810 = v_811;
                break;
              }
              let v_812 = WaterFsUniforms.lightClusterLayout.x;
              let v_813 = floor((v_9 / vec2<f32>(v_812, v_812)));
              let v_814 = WaterFsUniforms.lightClusterLayout.y;
              let v_815 = vec2<f32>(v_814, v_814);
              let v_816 = (v_813 - (v_815 * floor((v_813 / v_815))));
              let v_817 = (i32(WaterFsUniforms.lightClusterLayout.z) + ((i32(v_816.y) * i32(v_814)) + i32(v_816.x)));
              let v_818 = textureSampleLevel(lightClusters, lightClustersSmp, ((vec2<f32>(vec2<i32>((v_817 % 256i), (v_817 / 256i))) + vec2<f32>(0.5f)) / v_808), 0.0f);
              v_809 = vec2<i32>(i32(v_818.x), i32(v_818.y));
              v_810 = v_811;
            }
          }
          let v_819 = v_810;
          let v_820 = v_809;
          let v_821 = reflect(-(v_801), v_799);
          var v_822 : vec3<f32>;
          {
            var v_823 : vec3<f32>;
            v_823 = vec3<f32>();
            var v_824 : i32;
            v_824 = 0i;
            loop {
              var v_825 : vec3<f32>;
              let v_826 = v_824;
              let v_827 = v_823;
              if ((v_826 < v_820.y)) {
                var v_828 : i32;
                switch(0u) {
                  default: {
                    if (v_819) {
                      v_828 = v_826;
                      break;
                    }
                    let v_829 = (v_820.x + v_826);
                    let v_830 = (i32(WaterFsUniforms.lightClusterLayout.w) + (v_829 / 4i));
                    let v_831 = textureSampleLevel(lightClusters, lightClustersSmp, ((vec2<f32>(vec2<i32>((v_830 % 256i), (v_830 / 256i))) + vec2<f32>(0.5f)) / v_808), 0.0f);
                    let v_832 = (v_829 % 4i);
                    if ((v_832 == 0i)) {
                      v_828 = i32(v_831.x);
                      break;
                    }
                    if ((v_832 == 1i)) {
                      v_828 = i32(v_831.y);
                      break;
                    }
                    if ((v_832 == 2i)) {
                      v_828 = i32(v_831.z);
                      break;
                    }
                    v_828 = i32(v_831.w);
                  }
                }
                let v_833 = (v_828 * 4i);
                let v_834 = textureSampleLevel(lightClusters, lightClustersSmp, ((vec2<f32>(vec2<i32>((v_833 % 256i), (v_833 / 256i))) + vec2<f32>(0.5f)) / v_808), 0.0f);
                let v_835 = (v_834.xyz - v_3);
                let v_836 = length(v_835);
                let v_837 = v_834.w;
                if ((v_836 >= v_837)) {
                  v_825 = v_827;
                  continue;
                }
                let v_838 = max(v_836, 0.00100000004749745131f);
                let v_839 = (v_835 / vec3<f32>(v_838, v_838, v_838));
                let v_840 = (v_833 + 1i);
                let v_841 = textureSampleLevel(lightClusters, lightClustersSmp, ((vec2<f32>(vec2<i32>((v_840 % 256i), (v_840 / 256i))) + vec2<f32>(0.5f)) / v_808), 0.0f);
                let v_842 = (v_833 + 3i);
                let v_843 = textureSampleLevel(lightClusters, lightClustersSmp, ((vec2<f32>(vec2<i32>((v_842 % 256i), (v_842 / 256i))) + vec2<f32>(0.5f)) / v_808), 0.0f);
                let v_844 = v_843.y;
                var v_845 : f32;
                if ((v_844 >= 0.0f)) {
                  let v_846 = (v_833 + 2i);
                  v_845 = smoothstep(v_844, v_843.x, dot(normalize(textureSampleLevel(lightClusters, lightClustersSmp, ((vec2<f32>(vec2<i32>((v_846 % 256i), (v_846 / 256i))) + vec2<f32>(0.5f)) / v_808), 0.0f).xyz), -(v_839)));
                } else {
                  v_845 = 1.0f;
                }
                let v_847 = v_845;
                let v_848 = (1.0f - (v_836 / v_837));
                let v_849 = pow(max(dot(v_821, v_839), 0.0f), 48.0f);
                v_825 = (v_827 + (v_841.xyz * ((((v_841.w * v_848) * v_848) * v_847) * ((0.15999999642372131348f * max(v_839.y, 0.0f)) + (1.20000004768371582031f * v_849)))));
                continue;
              } else {
                v_822 = v_827;
                break;
              }

              continuing {
                v_823 = v_825;
                v_824 = (v_826 + 1i);
              }
            }
          }
          v_802 = (v_822 * v_804);
          v_803 = v_804;
        }
      }
      let v_850 = v_803;
      let v_851 = v_802;
      if ((WaterFsUniforms.flagsA.w == 0i)) {
        let v_852 = (0.55000001192092895508f * v_733);
        let v_853 = mix(v_798, (vec3<f32>(0.64999997615814208984f, 0.77999997138977050781f, 0.80000001192092895508f) * v_43), vec3<f32>(v_852, v_852, v_852));
        var v_854 : vec3<f32>;
        switch(0u) {
          default: {
            var v_855 : f32;
            switch(0u) {
              default: {
                if ((WaterFsUniforms.flagsB.w == 0i)) {
                  v_855 = -1.0f;
                  break;
                }
                let v_856 = textureSampleLevel(sceneDepth, sceneDepthSmp, (v_1.xy * WaterFsUniforms.sceneDepthParams.zw), 0.0f).x;
                if ((v_856 >= 1.0f)) {
                  v_855 = -1.0f;
                  break;
                }
                let v_857 = WaterFsUniforms.sceneDepthParams.x;
                let v_858 = WaterFsUniforms.sceneDepthParams.y;
                let v_859 = (v_857 * v_858);
                let v_860 = (v_858 - v_857);
                let v_861 = ((v_859 / max((v_858 - (v_856 * v_860)), 0.00000099999999747524f)) - (v_859 / max((v_858 - (v_1.z * v_860)), 0.00000099999999747524f)));
                v_855 = select(v_861, -1.0f, (v_861 < 0.0f));
              }
            }
            let v_862 = v_855;
            if ((v_862 < 0.0f)) {
              v_854 = v_853;
              break;
            }
            let v_863 = length(v_800);
            let v_864 = ((1.0f - smoothstep(0.20000000298023223877f, (2.0f + (0.01499999966472387314f * v_863)), v_862)) * (1.0f - smoothstep(250.0f, 400.0f, v_863)));
            let v_865 = v_3.x;
            let v_866 = v_3.z;
            let v_867 = (v_864 * smoothstep(0.25f, 0.69999998807907104492f, (0.5f + (0.5f * sin(((((v_865 * 1.89999997615814208984f) + (v_866 * 1.29999995231628417969f)) + (1.5f * sin(((v_866 * 0.69999998807907104492f) - (v_865 * 0.40000000596046447754f))))) + WaterFsUniforms.detailPhase_wakeAmp_surfScale.x))))));
            var v_868 : f32;
            var v_869 : f32;
            if ((WaterFsUniforms.wakeOffset_presScale_histGain.z > 1.0f)) {
              let v_870 = (floor(((v_864 * 3.0f) + 0.5f)) * 0.3333333432674407959f);
              v_868 = (floor(((v_867 * 3.0f) + 0.5f)) * 0.3333333432674407959f);
              v_869 = v_870;
            } else {
              v_868 = v_867;
              v_869 = v_864;
            }
            let v_871 = v_869;
            let v_872 = (0.55000001192092895508f * v_868);
            v_854 = mix((v_853 * (1.0f + (0.10000000149011611938f * v_871))), (vec3<f32>(0.69999998807907104492f, 0.81999999284744262695f, 0.83999997377395629883f) * v_43), vec3<f32>(v_872, v_872, v_872));
          }
        }
        let v_873 = v_854;
        var v_874 : vec2<f32>;
        switch(0u) {
          default: {
            var v_875 : bool;
            if ((v_55 != 0i)) {
              v_875 = (WaterFsUniforms.shoreFoam_gustOffset.x <= 0.0f);
            } else {
              v_875 = true;
            }
            var v_876 : bool;
            if (!(v_875)) {
              v_876 = (v_57 <= 0.0f);
            } else {
              v_876 = true;
            }
            if (v_876) {
              v_874 = vec2<f32>();
              break;
            }
            let v_877 = max((v_56.x - WaterFsUniforms.shoreFoam_gustOffset.y), 0.0f);
            let v_878 = (1.0f - smoothstep(0.30000001192092895508f, 1.60000002384185791016f, v_877));
            let v_879 = (v_9 * 0.44999998807907104492f);
            let v_880 = floor(v_879);
            let v_881 = fract(v_879);
            let v_882 = ((v_881 * v_881) * (vec2<f32>(3.0f) - (v_881 * 2.0f)));
            let v_883 = v_882.x;
            let v_884 = (0.64999997615814208984f * mix(mix(fract((sin(dot(v_880, vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_880 + vec2<f32>(1.0f, 0.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_883), mix(fract((sin(dot((v_880 + vec2<f32>(0.0f, 1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_880 + vec2<f32>(1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_883), v_882.y));
            let v_885 = ((v_9 * 1.29999995231628417969f) + vec2<f32>(17.0f));
            let v_886 = floor(v_885);
            let v_887 = fract(v_885);
            let v_888 = ((v_887 * v_887) * (vec2<f32>(3.0f) - (v_887 * 2.0f)));
            let v_889 = v_888.x;
            let v_890 = (v_884 + (0.34999999403953552246f * mix(mix(fract((sin(dot(v_886, vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_886 + vec2<f32>(1.0f, 0.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_889), mix(fract((sin(dot((v_886 + vec2<f32>(0.0f, 1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_886 + vec2<f32>(1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_889), v_888.y)));
            v_874 = ((vec2<f32>(v_878, (((1.0f - smoothstep(0.05000000074505805969f, 0.40000000596046447754f, v_877)) * smoothstep(0.44999998807907104492f, 0.69999998807907104492f, v_890)) * (1.0f - smoothstep(150.0f, 350.0f, length(v_800))))) * v_57) * WaterFsUniforms.shoreFoam_gustOffset.x);
          }
        }
        let v_891 = v_874;
        let v_892 = (0.40000000596046447754f * v_891.y);
        let v_893 = mix((v_873 * (1.0f - (0.11999999731779098511f * v_891.x))), (vec3<f32>(0.66000002622604370117f, 0.80000001192092895508f, 0.81999999284744262695f) * v_43), vec3<f32>(v_892, v_892, v_892));
        var v_894 : f32;
        switch(0u) {
          default: {
            if ((WaterFsUniforms.flagsB.x == 0i)) {
              v_894 = 1.0f;
              break;
            }
            let v_895 = WaterFsUniforms.sunDirection_waterShadowFloor.w;
            var v_896 : f32;
            switch(0u) {
              default: {
                let v_897 = vec4<f32>(v_60, v_3.y, v_59, 1.0f);
                let v_898 = (v_897 * transpose(WaterFsUniforms.lightViewProjection));
                let v_899 = v_898.w;
                let v_900 = (v_898.xyz / vec3<f32>(v_899, v_899, v_899));
                let v_901 = v_900.x;
                let v_902 = ((v_901 * 0.5f) + 0.5f);
                let v_903 = v_900.y;
                let v_904 = (0.5f - (v_903 * 0.5f));
                let v_905 = v_900.z;
                let v_906 = max(abs(v_901), abs(v_903));
                var v_907 : bool;
                if ((v_902 > 0.0f)) {
                  v_907 = (v_902 < 1.0f);
                } else {
                  v_907 = false;
                }
                var v_908 : bool;
                if (v_907) {
                  v_908 = (v_904 > 0.0f);
                } else {
                  v_908 = false;
                }
                var v_909 : bool;
                if (v_908) {
                  v_909 = (v_904 < 1.0f);
                } else {
                  v_909 = false;
                }
                var v_910 : bool;
                if (v_909) {
                  v_910 = (v_905 > 0.0f);
                } else {
                  v_910 = false;
                }
                var v_911 : bool;
                if (v_910) {
                  v_911 = (v_905 < 1.0f);
                } else {
                  v_911 = false;
                }
                var v_912 : f32;
                if (v_911) {
                  v_912 = select(1.0f, 0.0f, ((v_905 - 0.00018000000272877514f) > textureSampleLevel(shadowMap, shadowSmp, vec2<f32>(v_902, v_904), 0.0f).x));
                } else {
                  v_912 = 1.0f;
                }
                let v_913 = v_912;
                if ((WaterFsUniforms.flagsB.y == 0i)) {
                  v_896 = v_913;
                  break;
                }
                let v_914 = (1.0f - smoothstep(0.69999998807907104492f, 0.94999998807907104492f, v_906));
                if ((v_914 >= 1.0f)) {
                  v_896 = v_913;
                  break;
                }
                let v_915 = (v_897 * transpose(WaterFsUniforms.farLightViewProjection));
                let v_916 = v_915.w;
                let v_917 = (v_915.xyz / vec3<f32>(v_916, v_916, v_916));
                let v_918 = v_917.x;
                let v_919 = ((v_918 * 0.5f) + 0.5f);
                let v_920 = v_917.y;
                let v_921 = (0.5f - (v_920 * 0.5f));
                let v_922 = v_917.z;
                var v_923 : bool;
                if ((v_919 > 0.0f)) {
                  v_923 = (v_919 < 1.0f);
                } else {
                  v_923 = false;
                }
                var v_924 : bool;
                if (v_923) {
                  v_924 = (v_921 > 0.0f);
                } else {
                  v_924 = false;
                }
                var v_925 : bool;
                if (v_924) {
                  v_925 = (v_921 < 1.0f);
                } else {
                  v_925 = false;
                }
                var v_926 : bool;
                if (v_925) {
                  v_926 = (v_922 > 0.0f);
                } else {
                  v_926 = false;
                }
                var v_927 : bool;
                if (v_926) {
                  v_927 = (v_922 < 1.0f);
                } else {
                  v_927 = false;
                }
                var v_928 : f32;
                if (v_927) {
                  v_928 = mix(select(1.0f, 0.0f, ((v_922 - 0.00011454545165179297f) > textureSampleLevel(farShadowMap, farShadowSmp, vec2<f32>(v_919, v_921), 0.0f).x)), 1.0f, smoothstep(0.80000001192092895508f, 0.98000001907348632812f, max(abs(v_918), abs(v_920))));
                } else {
                  v_928 = 1.0f;
                }
                v_896 = mix(v_928, v_913, v_914);
              }
            }
            v_894 = mix(v_895, 1.0f, v_896);
          }
        }
        let v_929 = ((v_893 * v_894) + v_851);
        v_8 = vec4<f32>(v_929.x, v_929.y, v_929.z, 1.0f);
        break;
      }
      let v_930 = vec4<f32>(v_60, v_3.y, v_59, 1.0f);
      let v_931 = (v_930 * transpose(WaterFsUniforms.reflectionViewProjection));
      let v_932 = v_931.w;
      let v_933 = max(v_932, 0.00009999999747378752f);
      let v_934 = (v_931.xy / vec2<f32>(v_933, v_933));
      let v_935 = v_3.x;
      let v_936 = v_3.z;
      let v_937 = (vec2<f32>((sin(((v_935 * 0.09000000357627868652f) + WaterFsUniforms.reflectionRipplePhase.x)) + sin(((v_936 * 0.05000000074505805969f) - WaterFsUniforms.reflectionRipplePhase.y))), (sin(((v_936 * 0.07999999821186065674f) + WaterFsUniforms.reflectionRipplePhase.z)) + sin(((v_935 * 0.03999999910593032837f) + WaterFsUniforms.reflectionRipplePhase.w)))) * 0.00249999994412064552f);
      var v_938 : vec2<f32>;
      if (v_218) {
        v_938 = (v_799.xz * 0.07999999821186065674f);
      } else {
        v_938 = v_937;
      }
      let v_939 = v_938;
      var v_940 : bool;
      if (v_684) {
        v_940 = (v_13 == 0i);
      } else {
        v_940 = false;
      }
      var v_941 : vec2<f32>;
      if (v_940) {
        v_941 = ((v_799.xz * 0.05999999865889549255f) + (v_939 * mix(0.25f, 0.75f, v_62)));
      } else {
        v_941 = v_939;
      }
      let v_942 = v_941;
      var v_943 : vec2<f32>;
      var v_944 : f32;
      if (v_743) {
        var v_945 : f32;
        if (v_684) {
          v_945 = (1.0f - smoothstep(0.10000000149011611938f, 0.30000001192092895508f, v_801.y));
        } else {
          v_945 = 0.0f;
        }
        let v_946 = v_945;
        let v_947 = v_799.xz;
        let v_948 = (v_947 * vec2<f32>(-0.09000000357627868652f, -0.23999999463558197021f));
        let v_949 = (v_947 * vec2<f32>(-28.8000011444091796875f, -48.0f));
        let v_950 = vec2<f32>(v_946, v_946);
        let v_951 = mix(((round((v_949 * 0.5f)) * 2.0f) * vec2<f32>(0.00312500004656612873f, 0.00499999988824129105f)), v_948, v_950);
        let v_952 = WaterFsUniforms.nordicOptions.w;
        var v_953 : vec2<f32>;
        if ((v_952 == 1.0f)) {
          v_953 = mix((round(v_949) * vec2<f32>(0.00312500004656612873f, 0.00499999988824129105f)), v_948, v_950);
        } else {
          v_953 = v_951;
        }
        let v_954 = (v_952 == 2.0f);
        v_943 = select(v_953, v_948, vec2<bool>(v_954, v_954));
        v_944 = v_946;
      } else {
        v_943 = v_942;
        v_944 = 0.0f;
      }
      let v_955 = v_944;
      let v_956 = v_943;
      let v_957 = (vec2<f32>(((v_934.x * 0.5f) + 0.5f), (0.5f - (v_934.y * 0.5f))) + vec2<f32>(v_956.x, -(v_956.y)));
      let v_958 = min(v_957, (vec2<f32>(1.0f) - v_957));
      let v_959 = select(smoothstep(0.0f, 0.02500000037252902985f, min(v_958.x, v_958.y)), 0.0f, (v_932 <= 0.0f));
      let v_960 = clamp(v_957, vec2<f32>(0.00400000018998980522f), vec2<f32>(0.99599999189376831055f));
      let v_961 = textureSampleLevel(reflectionTexture, reflectionSmp, v_960, 0.0f);
      let v_962 = v_961.xyz;
      let v_963 = dot(v_799, v_801);
      let v_964 = max(0.0f, v_963);
      let v_965 = (1.0f - v_964);
      let v_966 = (v_965 * v_965);
      let v_967 = mix(0.10000000149011611938f, select(0.41999998688697814941f, 0.29999998211860656738f, v_218), v_966);
      var v_968 : f32;
      if (v_684) {
        v_968 = mix(0.12999999523162841797f, mix(0.37999999523162841797f, 0.25f, v_62), v_966);
      } else {
        v_968 = v_967;
      }
      let v_969 = ((v_968 * (1.0f - (0.5f * v_81))) * v_959);
      let v_970 = mix(v_798, (v_962 * vec3<f32>(0.95999997854232788086f, 0.99000000953674316406f, 1.0f)), vec3<f32>(v_969, v_969, v_969));
      let v_971 = WaterFsUniforms.glintColor_glintSparkle.xyz;
      var v_972 : f32;
      if (any((v_971 > vec3<f32>()))) {
        var v_973 : f32;
        switch(0u) {
          default: {
            var v_974 : bool;
            if (v_80) {
              v_974 = (v_217 == 0i);
            } else {
              v_974 = true;
            }
            if (v_974) {
              v_973 = 0.0f;
              break;
            }
            let v_975 = normalize(WaterFsUniforms.sunDirection_waterShadowFloor.xyz);
            let v_976 = -(v_801);
            let v_977 = smoothstep(0.89999997615814208984f, 0.98500001430511474609f, dot(reflect(v_976, v_799), v_975));
            if ((v_977 <= 0.0f)) {
              v_973 = 0.0f;
              break;
            }
            let v_978 = (v_9 + (vec2<f32>(sin(((v_59 * 0.82999998331069946289f) + (2.0f * sin((v_60 * 0.31000000238418579102f))))), sin(((v_60 * 0.70999997854232788086f) + (2.0f * sin((v_59 * 0.37000000476837158203f)))))) * 0.89999997615814208984f));
            var v_979 : vec2<f32>;
            {
              var v_980 : vec2<f32>;
              v_980 = vec2<f32>();
              var v_981 : i32;
              v_981 = 0i;
              loop {
                let v_982 = v_981;
                let v_983 = v_980;
                if ((v_982 < 5i)) {
                  continue;
                } else {
                  v_979 = v_983;
                  break;
                }

                continuing {
                  let v_984 = WaterFsUniforms.glitterWaves[v_982].xy;
                  let v_985 = length(v_984);
                  v_980 = (v_983 + ((v_984 / vec2<f32>(v_985, v_985)) * cos((dot(v_984, v_978) - WaterFsUniforms.glitterWaves[v_982].z))));
                  v_981 = (v_982 + 1i);
                }
              }
            }
            let v_986 = v_979;
            let v_987 = dot(reflect(v_976, normalize(vec3<f32>((v_799.x - (0.10999999940395355225f * v_986.x)), v_799.y, (v_799.z - (0.10999999940395355225f * v_986.y))))), v_975);
            let v_988 = (1.0f - (0.00120000005699694157f * (1.0f + (3.0f * min(v_10, 4.0f)))));
            let v_989 = length(v_800);
            let v_990 = ((((v_977 * step(v_988, v_987)) * mix(0.34999999403953552246f, 1.0f, v_62)) * smoothstep(10.0f, 35.0f, v_989)) * (1.0f - (0.89999997615814208984f * WaterFsUniforms.squallWater.w)));
            let v_991 = WaterFsUniforms.glintColor_glintSparkle.w;
            if ((v_991 >= 1.0f)) {
              v_973 = v_990;
              break;
            }
            v_973 = ((v_990 * step(fract((dot(floor((v_978 * 1.70000004768371582031f)), vec2<f32>(0.61799997091293334961f, 0.38190001249313354492f)) * 7.30999994277954101562f)), v_991)) * (1.0f - smoothstep(1.5f, 4.5f, v_10)));
          }
        }
        let v_992 = (0.75f * v_973);
        var v_993 : f32;
        switch(0u) {
          default: {
            let v_994 = WaterFsUniforms.waterLight_glintSheen.w;
            var v_995 : bool;
            if (!((v_994 <= 0.0f))) {
              v_995 = (v_79 == 0i);
            } else {
              v_995 = true;
            }
            var v_996 : bool;
            if (!(v_995)) {
              v_996 = (v_217 == 0i);
            } else {
              v_996 = true;
            }
            if (v_996) {
              v_993 = 0.0f;
              break;
            }
            let v_997 = normalize(WaterFsUniforms.sunDirection_waterShadowFloor.xyz);
            let v_998 = reflect(-(v_801), normalize(mix(v_799, vec3<f32>(0.0f, 1.0f, 0.0f), vec3<f32>(0.34999999403953552246f))));
            let v_999 = normalize(v_998.xz);
            let v_1000 = normalize(v_997.xz);
            let v_1001 = v_1000.y;
            let v_1002 = v_1000.x;
            let v_1003 = abs(atan2(((v_999.x * v_1001) - (v_999.y * v_1002)), dot(v_999, v_1000)));
            let v_1004 = abs((asin(clamp(v_998.y, -1.0f, 1.0f)) - asin(clamp(v_997.y, -1.0f, 1.0f))));
            let v_1005 = ((1.0f - smoothstep(0.03500000014901161194f, 0.09000000357627868652f, v_1003)) * (1.0f - smoothstep(0.05999999865889549255f, 0.40000000596046447754f, v_1004)));
            let v_1006 = length(v_800);
            v_993 = ((v_994 * floor(((((v_1005 * mix(0.40000000596046447754f, 1.0f, step(-0.25f, sin((((dot(v_9, v_1000) * 1.29999995231628417969f) + (1.60000002384185791016f * sin((dot(v_9, vec2<f32>(-(v_1001), v_1002)) * 0.44999998807907104492f)))) + WaterFsUniforms.detailPhase_wakeAmp_surfScale.x))))) * ((mix(0.60000002384185791016f, 1.0f, v_62) * smoothstep(10.0f, 35.0f, v_1006)) * (1.0f - (0.89999997615814208984f * WaterFsUniforms.squallWater.w)))) * 3.0f) + 0.34999999403953552246f))) * 0.3333333432674407959f);
          }
        }
        v_972 = max(v_992, v_993);
      } else {
        v_972 = 0.0f;
      }
      let v_1007 = v_972;
      var v_1008 : vec3<f32>;
      var v_1009 : vec3<f32>;
      var v_1010 : f32;
      if (v_743) {
        let v_1011 = (0.03999999910593032837f + (0.95999997854232788086f * pow((1.0f - clamp(v_963, 0.0f, 1.0f)), 3.79999995231628417969f)));
        var v_1012 : vec3<f32> = v_962;
        v_1012.y = max(v_961.y, (0.83999997377395629883f * v_961.z));
        let v_1013 = v_1012;
        let v_1014 = (v_959 * v_1011);
        let v_1015 = sqrt(mix((v_798 * v_798), (v_1013 * v_1013), vec3<f32>(v_1014, v_1014, v_1014)));
        let v_1016 = dot(v_1015, vec3<f32>(0.23999999463558197021f, 0.66000002622604370117f, 0.10000000149011611938f));
        let v_1017 = mix((round((v_1016 * 13.0f)) * 0.07692307978868484497f), v_1016, v_955);
        let v_1018 = WaterFsUniforms.nordicOptions.w;
        var v_1019 : f32;
        if ((v_1018 == 1.0f)) {
          v_1019 = mix((round((v_1016 * 26.0f)) * 0.03846153989434242249f), v_1016, v_955);
        } else {
          v_1019 = v_1017;
        }
        let v_1020 = select(v_1019, v_1016, (v_1018 == 2.0f));
        let v_1021 = vec3<f32>(v_1020, v_1020, v_1020);
        let v_1022 = mix(((v_1015 + v_1021) - vec3<f32>(v_1016, v_1016, v_1016)), mix(vec3<f32>(0.01600000075995922089f, 0.09000000357627868652f, 0.18999999761581420898f), vec3<f32>(0.61000001430511474609f, 0.86000001430511474609f, 0.91000002622604370117f), v_1021), vec3<f32>(0.18000000715255737305f));
        let v_1023 = min(1.0f, (round((pow(max(0.0f, dot(v_799, normalize((v_801 + normalize(WaterFsUniforms.sunDirection_waterShadowFloor.xyz))))), 940.0f) * 4.0f)) * 0.375f));
        let v_1024 = WaterFsUniforms.nordicOptions.y;
        var v_1025 : f32;
        if ((v_1024 == 1.0f)) {
          v_1025 = (v_1023 * 0.40000000596046447754f);
        } else {
          v_1025 = v_1023;
        }
        let v_1026 = select(v_1025, 0.0f, (v_1024 == 2.0f));
        v_1008 = v_1022;
        v_1009 = vec3<f32>();
        v_1010 = v_1026;
      } else {
        var v_1027 : vec3<f32>;
        var v_1028 : f32;
        if (v_218) {
          let v_1029 = normalize((v_801 + normalize(WaterFsUniforms.sunDirection_waterShadowFloor.xyz)));
          var v_1030 : vec3<f32>;
          if (v_684) {
            v_1030 = (vec3<f32>(0.09000000357627868652f, 0.10000000149011611938f, 0.08500000089406967163f) * mix(0.25f, 1.0f, v_62));
          } else {
            v_1030 = vec3<f32>(0.28000000119209289551f, 0.25f, 0.17000000178813934326f);
          }
          let v_1031 = v_1030;
          let v_1032 = pow(max(dot(v_799, v_1029), 0.0f), 96.0f);
          v_1027 = v_1031;
          v_1028 = v_1032;
        } else {
          v_1027 = vec3<f32>();
          v_1028 = 0.0f;
        }
        let v_1033 = v_1028;
        let v_1034 = v_1027;
        v_1008 = v_970;
        v_1009 = v_1034;
        v_1010 = v_1033;
      }
      let v_1035 = v_1010;
      let v_1036 = v_1009;
      let v_1037 = v_1008;
      let v_1038 = max(v_1007, v_1035);
      var v_1039 : f32;
      switch(0u) {
        default: {
          var v_1040 : bool;
          if (!((WaterFsUniforms.terrainRect.z == 0.0f))) {
            v_1040 = (v_1038 < 0.00100000004749745131f);
          } else {
            v_1040 = true;
          }
          if (v_1040) {
            v_1039 = 1.0f;
            break;
          }
          let v_1041 = WaterFsUniforms.sunDirection_waterShadowFloor;
          let v_1042 = WaterFsUniforms.terrainRect;
          let v_1043 = v_1042.zw;
          let v_1044 = (normalize(vec2<f32>(-(v_1041.x), v_1041.z)) * v_1043);
          let v_1045 = asin(v_1041.y);
          let v_1046 = tan((v_1045 - 0.04699999839067459106f));
          let v_1047 = tan((v_1045 + 0.04699999839067459106f));
          var v_1048 : f32;
          var v_1049 : f32;
          var v_1050 : bool;
          {
            var v_1051 : f32;
            v_1051 = v_1046;
            var v_1052 : f32;
            v_1052 = 32.0f;
            var v_1053 : i32;
            v_1053 = 0i;
            loop {
              var v_1054 : f32;
              var v_1055 : f32;
              let v_1056 = v_1053;
              let v_1057 = v_1052;
              let v_1058 = v_1051;
              if ((v_1056 < 48i)) {
                let v_1059 = v_3.y;
                if (((v_1057 * v_1058) > (655.3499755859375f - v_1059))) {
                  v_1048 = 0.0f;
                  v_1049 = v_1058;
                  v_1050 = false;
                  break;
                }
                let v_1060 = (((vec2<f32>(-(v_935), v_936) - v_1042.xy) * v_1043) + (v_1044 * v_1057));
                var v_1061 : bool;
                if (!(any((v_1060 < vec2<f32>())))) {
                  v_1061 = any((v_1060 > vec2<f32>(1.0f)));
                } else {
                  v_1061 = true;
                }
                if (v_1061) {
                  v_1048 = 0.0f;
                  v_1049 = v_1058;
                  v_1050 = false;
                  break;
                }
                let v_1062 = dot(textureSampleLevel(terrainHeights, terrainSmp, v_1060, 0.0f).xy, vec2<f32>(652.79998779296875f, 2.54999995231628417969f));
                var v_1063 : f32;
                if ((v_1062 > 0.0f)) {
                  let v_1064 = max(v_1058, ((v_1062 - v_1059) / v_1057));
                  if ((v_1064 >= v_1047)) {
                    v_1048 = 0.0f;
                    v_1049 = v_1064;
                    v_1050 = true;
                    break;
                  }
                  v_1063 = v_1064;
                } else {
                  v_1063 = v_1058;
                }
                let v_1065 = v_1063;
                let v_1066 = (v_1057 + max(32.0f, (v_1057 * 0.10999999940395355225f)));
                v_1054 = v_1065;
                v_1055 = v_1066;
                continue;
              } else {
                v_1048 = 0.0f;
                v_1049 = v_1058;
                v_1050 = false;
                break;
              }

              continuing {
                let v_1067 = v_1055;
                v_1051 = v_1054;
                v_1052 = v_1067;
                v_1053 = (v_1056 + 1i);
              }
            }
          }
          let v_1068 = v_1050;
          let v_1069 = v_1049;
          let v_1070 = v_1048;
          if (v_1068) {
            v_1039 = v_1070;
            break;
          }
          v_1039 = (1.0f - smoothstep(v_1046, v_1047, v_1069));
        }
      }
      let v_1071 = v_1039;
      let v_1072 = (WaterFsUniforms.highlightTint_windowLight.xyz * (v_1035 * v_1071));
      var v_1073 : vec3<f32>;
      if (v_743) {
        v_1073 = (mix(v_1037, vec3<f32>(0.94999998807907104492f, 0.99000000953674316406f, 1.0f), v_1072) + ((vec3<f32>(0.11999999731779098511f, 0.21999999880790710449f, 0.18000000715255737305f) * clamp(v_683.x, 0.0f, 1.0f)) * v_43));
      } else {
        v_1073 = (v_1037 + (v_1036 * v_1072));
      }
      let v_1074 = v_1073;
      var v_1075 : bool;
      if (!((WaterFsUniforms.detailPhase_wakeAmp_surfScale.z > 0.0f))) {
        v_1075 = (WaterFsUniforms.flagsD.y > 0i);
      } else {
        v_1075 = true;
      }
      var v_1076 : bool;
      if (!(v_1075)) {
        v_1076 = (WaterFsUniforms.vesselMotion.y > 0.0f);
      } else {
        v_1076 = true;
      }
      var v_1077 : bool;
      if (!(v_1076)) {
        v_1077 = (WaterFsUniforms.stormArea.w > 0.0f);
      } else {
        v_1077 = true;
      }
      var v_1078 : bool;
      if (!(v_1077)) {
        v_1078 = (v_213 > 0.0f);
      } else {
        v_1078 = true;
      }
      var v_1079 : vec3<f32>;
      if (v_1078) {
        let v_1080 = ((v_683.x - v_202) - v_208);
        var v_1081 : f32;
        if ((WaterFsUniforms.flagsD.x != 0i)) {
          v_1081 = (clamp(v_680, 0.0f, 1.0f) * clamp((v_1080 * 3.33333325386047363281f), 0.0f, 1.0f));
        } else {
          v_1081 = clamp((v_1080 * 2.63157892227172851562f), 0.0f, 1.0f);
        }
        let v_1082 = (v_1081 * 0.64999997615814208984f);
        let v_1083 = ((6.28318548202514648438f / max(WaterFsUniforms.vesselShape.y, 0.00100000004749745131f)) * v_202);
        let v_1084 = length(vec3<f32>(v_1083, v_205, v_206));
        let v_1085 = max(v_1082, (0.37999999523162841797f * (smoothstep(0.89999997615814208984f, 0.99000000953674316406f, (v_1083 / max(v_1084, 0.00009999999747378752f))) * smoothstep(0.11999999731779098511f, 0.5f, v_1084))));
        let v_1086 = (0.41999998688697814941f * v_208);
        let v_1087 = length(vec3<f32>(v_1086, v_210, v_211));
        let v_1088 = max(v_1085, (0.28000000119209289551f * (smoothstep(0.89999997615814208984f, 0.99000000953674316406f, (v_1086 / max(v_1087, 0.00009999999747378752f))) * smoothstep(0.11999999731779098511f, 0.5f, v_1087))));
        let v_1089 = (0.40000000596046447754f * v_213);
        let v_1090 = length(vec3<f32>(v_1089, v_215, v_216));
        let v_1091 = max(v_1088, (0.80000001192092895508f * (smoothstep(0.89999997615814208984f, 0.99000000953674316406f, (v_1089 / max(v_1090, 0.00009999999747378752f))) * smoothstep(0.11999999731779098511f, 0.5f, v_1090))));
        let v_1092 = (v_9 - WaterFsUniforms.stormArea.xy);
        let v_1093 = max(v_180, 1.0f);
        let v_1094 = (v_1092 / vec2<f32>(v_1093, v_1093));
        let v_1095 = max(0.0f, (1.0f - dot(v_1094, v_1094)));
        var v_1096 : vec3<f32>;
        if ((WaterFsUniforms.stormArea.w > 0.0f)) {
          v_1096 = (v_1074 * (1.0f - (0.31999999284744262695f * (v_1095 * v_1095))));
        } else {
          v_1096 = v_1074;
        }
        v_1079 = mix(v_1096, (vec3<f32>(0.64999997615814208984f, 0.77999997138977050781f, 0.80000001192092895508f) * v_43), vec3<f32>(v_1091, v_1091, v_1091));
      } else {
        v_1079 = v_1074;
      }
      let v_1097 = v_1079;
      var v_1098 : vec3<f32>;
      if (v_36) {
        let v_1099 = smoothstep(0.34999999403953552246f, 0.85000002384185791016f, v_733);
        v_1098 = mix(vec3<f32>(0.68000000715255737305f, 0.81999999284744262695f, 0.85000002384185791016f), vec3<f32>(0.89999997615814208984f, 0.98000001907348632812f, 1.0f), vec3<f32>(v_1099, v_1099, v_1099));
      } else {
        v_1098 = vec3<f32>(0.64999997615814208984f, 0.77999997138977050781f, 0.80000001192092895508f);
      }
      let v_1100 = v_1098;
      var v_1101 : f32;
      if (v_36) {
        v_1101 = mix(0.55000001192092895508f, 0.81999999284744262695f, v_733);
      } else {
        v_1101 = 0.55000001192092895508f;
      }
      let v_1102 = (v_1101 * v_733);
      let v_1103 = mix(v_1097, (v_1100 * v_43), vec3<f32>(v_1102, v_1102, v_1102));
      var v_1104 : vec3<f32>;
      if (v_36) {
        v_1104 = mix(v_1103, (vec3<f32>(0.89999997615814208984f, 0.98000001907348632812f, 1.0f) * v_43), vec3<f32>(v_681, v_681, v_681));
      } else {
        v_1104 = v_1103;
      }
      let v_1105 = v_1104;
      var v_1106 : vec3<f32>;
      switch(0u) {
        default: {
          var v_1107 : f32;
          switch(0u) {
            default: {
              if ((WaterFsUniforms.flagsB.w == 0i)) {
                v_1107 = -1.0f;
                break;
              }
              let v_1108 = textureSampleLevel(sceneDepth, sceneDepthSmp, (v_1.xy * WaterFsUniforms.sceneDepthParams.zw), 0.0f).x;
              if ((v_1108 >= 1.0f)) {
                v_1107 = -1.0f;
                break;
              }
              let v_1109 = WaterFsUniforms.sceneDepthParams.x;
              let v_1110 = WaterFsUniforms.sceneDepthParams.y;
              let v_1111 = (v_1109 * v_1110);
              let v_1112 = (v_1110 - v_1109);
              let v_1113 = ((v_1111 / max((v_1110 - (v_1108 * v_1112)), 0.00000099999999747524f)) - (v_1111 / max((v_1110 - (v_1.z * v_1112)), 0.00000099999999747524f)));
              v_1107 = select(v_1113, -1.0f, (v_1113 < 0.0f));
            }
          }
          let v_1114 = v_1107;
          if ((v_1114 < 0.0f)) {
            v_1106 = v_1105;
            break;
          }
          let v_1115 = length(v_800);
          let v_1116 = ((1.0f - smoothstep(0.20000000298023223877f, (2.0f + (0.01499999966472387314f * v_1115)), v_1114)) * (1.0f - smoothstep(250.0f, 400.0f, v_1115)));
          let v_1117 = (v_1116 * smoothstep(0.25f, 0.69999998807907104492f, (0.5f + (0.5f * sin(((((v_935 * 1.89999997615814208984f) + (v_936 * 1.29999995231628417969f)) + (1.5f * sin(((v_936 * 0.69999998807907104492f) - (v_935 * 0.40000000596046447754f))))) + WaterFsUniforms.detailPhase_wakeAmp_surfScale.x))))));
          var v_1118 : f32;
          var v_1119 : f32;
          if ((WaterFsUniforms.wakeOffset_presScale_histGain.z > 1.0f)) {
            let v_1120 = (floor(((v_1116 * 3.0f) + 0.5f)) * 0.3333333432674407959f);
            v_1118 = (floor(((v_1117 * 3.0f) + 0.5f)) * 0.3333333432674407959f);
            v_1119 = v_1120;
          } else {
            v_1118 = v_1117;
            v_1119 = v_1116;
          }
          let v_1121 = v_1119;
          let v_1122 = (0.55000001192092895508f * v_1118);
          v_1106 = mix((v_1105 * (1.0f + (0.10000000149011611938f * v_1121))), (vec3<f32>(0.69999998807907104492f, 0.81999999284744262695f, 0.83999997377395629883f) * v_43), vec3<f32>(v_1122, v_1122, v_1122));
        }
      }
      let v_1123 = v_1106;
      var v_1124 : vec2<f32>;
      switch(0u) {
        default: {
          var v_1125 : bool;
          if ((v_55 != 0i)) {
            v_1125 = (WaterFsUniforms.shoreFoam_gustOffset.x <= 0.0f);
          } else {
            v_1125 = true;
          }
          var v_1126 : bool;
          if (!(v_1125)) {
            v_1126 = (v_57 <= 0.0f);
          } else {
            v_1126 = true;
          }
          if (v_1126) {
            v_1124 = vec2<f32>();
            break;
          }
          let v_1127 = max((v_56.x - WaterFsUniforms.shoreFoam_gustOffset.y), 0.0f);
          let v_1128 = (1.0f - smoothstep(0.30000001192092895508f, 1.60000002384185791016f, v_1127));
          let v_1129 = (v_9 * 0.44999998807907104492f);
          let v_1130 = floor(v_1129);
          let v_1131 = fract(v_1129);
          let v_1132 = ((v_1131 * v_1131) * (vec2<f32>(3.0f) - (v_1131 * 2.0f)));
          let v_1133 = v_1132.x;
          let v_1134 = (0.64999997615814208984f * mix(mix(fract((sin(dot(v_1130, vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_1130 + vec2<f32>(1.0f, 0.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_1133), mix(fract((sin(dot((v_1130 + vec2<f32>(0.0f, 1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_1130 + vec2<f32>(1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_1133), v_1132.y));
          let v_1135 = ((v_9 * 1.29999995231628417969f) + vec2<f32>(17.0f));
          let v_1136 = floor(v_1135);
          let v_1137 = fract(v_1135);
          let v_1138 = ((v_1137 * v_1137) * (vec2<f32>(3.0f) - (v_1137 * 2.0f)));
          let v_1139 = v_1138.x;
          let v_1140 = (v_1134 + (0.34999999403953552246f * mix(mix(fract((sin(dot(v_1136, vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_1136 + vec2<f32>(1.0f, 0.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_1139), mix(fract((sin(dot((v_1136 + vec2<f32>(0.0f, 1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_1136 + vec2<f32>(1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_1139), v_1138.y)));
          v_1124 = ((vec2<f32>(v_1128, (((1.0f - smoothstep(0.05000000074505805969f, 0.40000000596046447754f, v_1127)) * smoothstep(0.44999998807907104492f, 0.69999998807907104492f, v_1140)) * (1.0f - smoothstep(150.0f, 350.0f, length(v_800))))) * v_57) * WaterFsUniforms.shoreFoam_gustOffset.x);
        }
      }
      let v_1141 = v_1124;
      let v_1142 = (0.40000000596046447754f * v_1141.y);
      let v_1143 = (v_1007 * v_1071);
      let v_1144 = mix(mix((v_1123 * (1.0f - (0.11999999731779098511f * v_1141.x))), (vec3<f32>(0.66000002622604370117f, 0.80000001192092895508f, 0.81999999284744262695f) * v_43), vec3<f32>(v_1142, v_1142, v_1142)), v_971, vec3<f32>(v_1143, v_1143, v_1143));
      var v_1145 : vec4<f32>;
      switch(0u) {
        default: {
          let v_1146 = smoothstep(0.5f, 1.0f, v_850);
          if ((v_1146 <= 0.0f)) {
            v_1145 = vec4<f32>();
            break;
          }
          var v_1147 : f32;
          var v_1148 : vec3<f32>;
          {
            var v_1149 : vec3<f32>;
            v_1149 = vec3<f32>();
            var v_1150 : f32;
            v_1150 = 0.0f;
            var v_1151 : i32;
            v_1151 = -4i;
            loop {
              var v_1152 : vec3<f32>;
              var v_1153 : f32;
              let v_1154 = v_1151;
              let v_1155 = v_1150;
              let v_1156 = v_1149;
              if ((v_1154 <= 10i)) {
                let v_1157 = f32(v_1154);
                let v_1158 = (v_960.y - ((v_1157 * 2.0f) * WaterFsUniforms.objectLives_reflTexel.w));
                var v_1159 : bool;
                if (!((v_1158 < 0.0f))) {
                  v_1159 = (v_1158 > 1.0f);
                } else {
                  v_1159 = true;
                }
                if (v_1159) {
                  v_1152 = v_1156;
                  v_1153 = v_1155;
                  continue;
                }
                let v_1160 = textureSampleLevel(reflectionTexture, reflectionSmp, vec2<f32>(v_960.x, v_1158), 0.0f);
                let v_1161 = ((smoothstep(0.20000000298023223877f, 0.36000001430511474609f, (v_1160.x - v_1160.z)) * smoothstep(0.51999998092651367188f, 0.69999998807907104492f, v_1160.y)) * (1.0f - (abs(v_1157) / select(12.0f, 6.0f, (v_1154 < 0i)))));
                let v_1162 = (v_1161 > v_1155);
                let v_1163 = select(v_1156, v_1160.xyz, vec3<bool>(v_1162, v_1162, v_1162));
                let v_1164 = select(v_1155, v_1161, v_1162);
                v_1152 = v_1163;
                v_1153 = v_1164;
                continue;
              } else {
                v_1147 = v_1155;
                v_1148 = v_1156;
                break;
              }

              continuing {
                let v_1165 = v_1153;
                v_1149 = v_1152;
                v_1150 = v_1165;
                v_1151 = (v_1154 + 1i);
              }
            }
          }
          let v_1166 = v_1148;
          v_1145 = vec4<f32>(v_1166.x, v_1166.y, v_1166.z, ((floor((((v_1147 * (mix(0.25f, 1.0f, step(-0.34999999403953552246f, (sin((((v_59 * 1.89999997615814208984f) + (1.39999997615814208984f * sin((v_60 * 0.55000001192092895508f)))) + WaterFsUniforms.detailPhase_wakeAmp_surfScale.x)) + (0.60000002384185791016f * sin((((v_60 * 2.70000004768371582031f) - (v_59 * 0.80000001192092895508f)) + WaterFsUniforms.detailPhase_wakeAmp_surfScale.y)))))) * mix(1.0f, 0.75f, v_62))) * 3.0f) + 0.30000001192092895508f)) * 0.3333333432674407959f) * v_1146));
        }
      }
      let v_1167 = v_1145;
      let v_1168 = (v_1167.w * v_959);
      let v_1169 = mix(v_1144, v_1167.xyz, vec3<f32>(v_1168, v_1168, v_1168));
      var v_1170 : f32;
      switch(0u) {
        default: {
          if ((WaterFsUniforms.flagsB.x == 0i)) {
            v_1170 = 1.0f;
            break;
          }
          let v_1171 = WaterFsUniforms.sunDirection_waterShadowFloor.w;
          var v_1172 : f32;
          switch(0u) {
            default: {
              let v_1173 = (v_930 * transpose(WaterFsUniforms.lightViewProjection));
              let v_1174 = v_1173.w;
              let v_1175 = (v_1173.xyz / vec3<f32>(v_1174, v_1174, v_1174));
              let v_1176 = v_1175.x;
              let v_1177 = ((v_1176 * 0.5f) + 0.5f);
              let v_1178 = v_1175.y;
              let v_1179 = (0.5f - (v_1178 * 0.5f));
              let v_1180 = v_1175.z;
              let v_1181 = max(abs(v_1176), abs(v_1178));
              var v_1182 : bool;
              if ((v_1177 > 0.0f)) {
                v_1182 = (v_1177 < 1.0f);
              } else {
                v_1182 = false;
              }
              var v_1183 : bool;
              if (v_1182) {
                v_1183 = (v_1179 > 0.0f);
              } else {
                v_1183 = false;
              }
              var v_1184 : bool;
              if (v_1183) {
                v_1184 = (v_1179 < 1.0f);
              } else {
                v_1184 = false;
              }
              var v_1185 : bool;
              if (v_1184) {
                v_1185 = (v_1180 > 0.0f);
              } else {
                v_1185 = false;
              }
              var v_1186 : bool;
              if (v_1185) {
                v_1186 = (v_1180 < 1.0f);
              } else {
                v_1186 = false;
              }
              var v_1187 : f32;
              if (v_1186) {
                v_1187 = select(1.0f, 0.0f, ((v_1180 - 0.00018000000272877514f) > textureSampleLevel(shadowMap, shadowSmp, vec2<f32>(v_1177, v_1179), 0.0f).x));
              } else {
                v_1187 = 1.0f;
              }
              let v_1188 = v_1187;
              if ((WaterFsUniforms.flagsB.y == 0i)) {
                v_1172 = v_1188;
                break;
              }
              let v_1189 = (1.0f - smoothstep(0.69999998807907104492f, 0.94999998807907104492f, v_1181));
              if ((v_1189 >= 1.0f)) {
                v_1172 = v_1188;
                break;
              }
              let v_1190 = (v_930 * transpose(WaterFsUniforms.farLightViewProjection));
              let v_1191 = v_1190.w;
              let v_1192 = (v_1190.xyz / vec3<f32>(v_1191, v_1191, v_1191));
              let v_1193 = v_1192.x;
              let v_1194 = ((v_1193 * 0.5f) + 0.5f);
              let v_1195 = v_1192.y;
              let v_1196 = (0.5f - (v_1195 * 0.5f));
              let v_1197 = v_1192.z;
              var v_1198 : bool;
              if ((v_1194 > 0.0f)) {
                v_1198 = (v_1194 < 1.0f);
              } else {
                v_1198 = false;
              }
              var v_1199 : bool;
              if (v_1198) {
                v_1199 = (v_1196 > 0.0f);
              } else {
                v_1199 = false;
              }
              var v_1200 : bool;
              if (v_1199) {
                v_1200 = (v_1196 < 1.0f);
              } else {
                v_1200 = false;
              }
              var v_1201 : bool;
              if (v_1200) {
                v_1201 = (v_1197 > 0.0f);
              } else {
                v_1201 = false;
              }
              var v_1202 : bool;
              if (v_1201) {
                v_1202 = (v_1197 < 1.0f);
              } else {
                v_1202 = false;
              }
              var v_1203 : f32;
              if (v_1202) {
                v_1203 = mix(select(1.0f, 0.0f, ((v_1197 - 0.00011454545165179297f) > textureSampleLevel(farShadowMap, farShadowSmp, vec2<f32>(v_1194, v_1196), 0.0f).x)), 1.0f, smoothstep(0.80000001192092895508f, 0.98000001907348632812f, max(abs(v_1193), abs(v_1195))));
              } else {
                v_1203 = 1.0f;
              }
              v_1172 = mix(v_1203, v_1188, v_1189);
            }
          }
          v_1170 = mix(v_1171, 1.0f, v_1172);
        }
      }
      let v_1204 = ((v_1169 * v_1170) + v_851);
      v_8 = vec4<f32>(v_1204.x, v_1204.y, v_1204.z, 1.0f);
    }
  }
  v = v_8;
}

@fragment
fn main(@builtin(position) v_1205 : vec4<f32>, @location(1u) v_1206 : vec4<f32>, @location(2u) v_1207 : vec3<f32>, @location(3u) v_1208 : vec3<f32>) -> @location(0u) vec4<f32> {
  main_inner(v_1205, v_1206, v_1207, v_1208);
  return v;
}
