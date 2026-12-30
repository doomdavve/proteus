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
              let v_255 = WaterFsUniforms.coastRect.w;
              let v_256 = vec2<f32>(cos(v_255), sin(v_255));
              let v_257 = v_252.y;
              let v_258 = (v_9 + (v_256 * v_257));
              var v_259 : vec3<f32>;
              {
                var v_260 : vec3<f32>;
                v_260 = vec3<f32>();
                var v_261 : i32;
                v_261 = 0i;
                loop {
                  var v_262 : vec3<f32>;
                  let v_263 = v_261;
                  let v_264 = v_260;
                  if ((v_263 < 10i)) {
                    let v_265 = WaterFsUniforms.waveParameters[v_263];
                    let v_266 = v_265.z;
                    if ((v_266 == 0.0f)) {
                      v_262 = v_264;
                      continue;
                    }
                    let v_267 = v_265.xy;
                    let v_268 = (dot(v_267, v_258) - v_265.w);
                    let v_269 = sin(v_268);
                    let v_270 = (length(v_267) * v_266);
                    let v_271 = (v_267 * ((v_266 * cos(v_268)) * (1.0f + ((2.0f * v_270) * v_269))));
                    v_262 = (v_264 + vec3<f32>((v_266 * (v_269 + (v_270 * ((v_269 * v_269) - 0.5f)))), v_271.x, v_271.y));
                    continue;
                  } else {
                    v_259 = v_264;
                    break;
                  }

                  continuing {
                    v_260 = v_262;
                    v_261 = (v_263 + 1i);
                  }
                }
              }
              let v_272 = v_259;
              let v_273 = vec2<f32>(v_253.y, v_254.y);
              let v_274 = v_272.yz;
              let v_275 = v_252.x;
              let v_276 = vec2<f32>(v_253.x, v_254.x);
              let v_277 = v_272.x;
              let v_278 = (v_277 * v_275);
              var v_279 : vec3<f32> = vec3<f32>(v_272.x, (((((v_274 + (v_273 * dot(v_274, v_256)))).xy * v_275) + (v_276 * v_277))).xy);
              v_279.x = v_278;
              let v_280 = v_279;
              let v_281 = clamp(((v_275 - 0.20000000298023223877f) * 2.08333325386047363281f), 0.0f, 1.0f);
              let v_282 = ((v_281 * v_281) * (3.0f - (2.0f * v_281)));
              var v_283 : bool;
              if ((v_281 > 0.0f)) {
                v_283 = (v_281 < 1.0f);
              } else {
                v_283 = false;
              }
              var v_284 : f32;
              if (v_283) {
                v_284 = (((6.0f * v_281) * (1.0f - v_281)) * 2.08333325386047363281f);
              } else {
                v_284 = 0.0f;
              }
              let v_285 = v_284;
              let v_286 = clamp((v_257 * 0.40000000596046447754f), 0.0f, 1.0f);
              let v_287 = ((v_286 * v_286) * (3.0f - (2.0f * v_286)));
              var v_288 : bool;
              if ((v_286 > 0.0f)) {
                v_288 = (v_286 < 1.0f);
              } else {
                v_288 = false;
              }
              var v_289 : f32;
              if (v_288) {
                v_289 = (((6.0f * v_286) * (1.0f - v_286)) * 0.40000000596046447754f);
              } else {
                v_289 = 0.0f;
              }
              let v_290 = v_289;
              let v_291 = (v_282 * v_287);
              var v_292 : vec3<f32>;
              if ((v_291 > 0.0f)) {
                let v_293 = WaterFsUniforms.waveParameters[0i];
                let v_294 = vec2<f32>((-1.0f * v_293.x), (-1.0f * v_293.y));
                let v_295 = (v_293.z * 0.18000000715255737305f);
                let v_296 = ((dot(v_294, v_258) - v_293.w) + 1.10000002384185791016f);
                let v_297 = (v_295 * sin(v_296));
                let v_298 = (v_294 * (v_295 * cos(v_296)));
                let v_299 = WaterFsUniforms.waveParameters[3i];
                let v_300 = v_299.x;
                let v_301 = v_299.y;
                let v_302 = vec2<f32>(((-0.92718398571014404297f * v_300) - (0.37460699677467346191f * v_301)), ((0.37460699677467346191f * v_300) + (-0.92718398571014404297f * v_301)));
                let v_303 = (v_299.z * 0.28000000119209289551f);
                let v_304 = ((dot(v_302, v_258) - v_299.w) + 2.5f);
                let v_305 = (v_303 * sin(v_304));
                let v_306 = (v_302 * (v_303 * cos(v_304)));
                let v_307 = WaterFsUniforms.waveParameters[5i];
                let v_308 = v_307.x;
                let v_309 = v_307.y;
                let v_310 = vec2<f32>(((-0.90630799531936645508f * v_308) - (-0.42261800169944763184f * v_309)), ((-0.42261800169944763184f * v_308) + (-0.90630799531936645508f * v_309)));
                let v_311 = (v_307.z * 0.37999999523162841797f);
                let v_312 = ((dot(v_310, v_258) - v_307.w) + 4.0f);
                let v_313 = (v_311 * sin(v_312));
                let v_314 = (v_310 * (v_311 * cos(v_312)));
                let v_315 = WaterFsUniforms.waveParameters[7i];
                let v_316 = v_315.x;
                let v_317 = v_315.y;
                let v_318 = vec2<f32>(((-0.97029602527618408203f * v_316) - (0.24192200601100921631f * v_317)), ((0.24192200601100921631f * v_316) + (-0.97029602527618408203f * v_317)));
                let v_319 = (v_315.z * 0.55000001192092895508f);
                let v_320 = ((dot(v_318, v_258) - v_315.w) + 0.69999998807907104492f);
                let v_321 = (v_319 * sin(v_320));
                let v_322 = (v_318 * (v_319 * cos(v_320)));
                let v_323 = (((vec3<f32>(v_297, v_298.x, v_298.y) + vec3<f32>(v_305, v_306.x, v_306.y)) + vec3<f32>(v_313, v_314.x, v_314.y)) + vec3<f32>(v_321, v_322.x, v_322.y));
                let v_324 = v_323.yz;
                let v_325 = (v_324 + (v_273 * dot(v_324, v_256)));
                let v_326 = v_323.x;
                var v_327 : vec3<f32> = v_280;
                v_327.x = (v_278 + (v_291 * v_326));
                let v_328 = v_327;
                v_292 = vec3<f32>(v_328.x, ((v_328.yz + ((v_325.xy * v_291) + (((v_276 * (v_285 * v_287)) + (v_273 * (v_282 * v_290))) * v_326)))).xy);
              } else {
                v_292 = v_280;
              }
              v_224 = v_292;
              break;
            }
            var v_329 : vec3<f32>;
            {
              var v_330 : vec3<f32>;
              v_330 = vec3<f32>();
              var v_331 : i32;
              v_331 = 0i;
              loop {
                var v_332 : vec3<f32>;
                let v_333 = v_331;
                let v_334 = v_330;
                if ((v_333 < 3i)) {
                  let v_335 = WaterFsUniforms.waveParameters[v_333];
                  var v_336 : f32;
                  if ((v_217 != 0i)) {
                    v_336 = (1.0f - smoothstep(0.64999997615814208984f, 2.5f, (length(v_335.xy) * v_10)));
                  } else {
                    v_336 = 1.0f;
                  }
                  let v_337 = v_336;
                  let v_338 = v_335.xy;
                  let v_339 = (dot(v_338, v_9) - v_335.w);
                  let v_340 = v_335.z;
                  let v_341 = (v_338 * ((v_340 * cos(v_339)) * v_337));
                  v_332 = (v_334 + vec3<f32>((v_340 * sin(v_339)), v_341.x, v_341.y));
                  continue;
                } else {
                  v_329 = v_334;
                  break;
                }

                continuing {
                  v_330 = v_332;
                  v_331 = (v_333 + 1i);
                }
              }
            }
            v_224 = v_329;
          }
        }
        let v_342 = v_224;
        var v_343 : f32;
        if (v_36) {
          let v_344 = WaterFsUniforms.historyDecode;
          var v_345 : f32;
          switch(0u) {
            default: {
              let v_346 = WaterFsUniforms.coastRect.w;
              let v_347 = vec2<f32>(cos(v_346), sin(v_346));
              let v_348 = dot(v_342.yz, v_347);
              let v_349 = v_344.z;
              let v_350 = v_344.w;
              let v_351 = cos(v_349);
              let v_352 = sin(v_349);
              let v_353 = vec2<f32>(dot(v_9, vec2<f32>(v_351, v_352)), dot(v_9, vec2<f32>(-(v_352), v_351)));
              let v_354 = (v_353 * vec2<f32>(0.69999998807907104492f, 0.37000000476837158203f));
              let v_355 = floor(v_354);
              let v_356 = fract(v_354);
              let v_357 = ((v_356 * v_356) * (vec2<f32>(3.0f) - (v_356 * 2.0f)));
              let v_358 = v_357.x;
              let v_359 = mix(mix(fract((sin(dot(v_355, vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_355 + vec2<f32>(1.0f, 0.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_358), mix(fract((sin(dot((v_355 + vec2<f32>(0.0f, 1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_355 + vec2<f32>(1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_358), v_357.y);
              let v_360 = (v_353 * vec2<f32>(3.09999990463256835938f, 1.79999995231628417969f));
              let v_361 = floor(v_360);
              let v_362 = fract(v_360);
              let v_363 = ((v_362 * v_362) * (vec2<f32>(3.0f) - (v_362 * 2.0f)));
              let v_364 = v_363.x;
              let v_365 = mix(mix(fract((sin(dot(v_361, vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_361 + vec2<f32>(1.0f, 0.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_364), mix(fract((sin(dot((v_361 + vec2<f32>(0.0f, 1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_361 + vec2<f32>(1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_364), v_363.y);
              let v_366 = (v_350 - v_349);
              let v_367 = (abs(v_366) > 0.00009999999747378752f);
              var v_368 : f32;
              var v_369 : f32;
              if (v_367) {
                let v_370 = clamp(((v_346 - v_349) / v_366), 0.0f, 1.0f);
                let v_371 = cos(v_350);
                let v_372 = sin(v_350);
                let v_373 = vec2<f32>(dot(v_9, vec2<f32>(v_371, v_372)), dot(v_9, vec2<f32>(-(v_372), v_371)));
                let v_374 = (v_373 * vec2<f32>(0.69999998807907104492f, 0.37000000476837158203f));
                let v_375 = floor(v_374);
                let v_376 = fract(v_374);
                let v_377 = ((v_376 * v_376) * (vec2<f32>(3.0f) - (v_376 * 2.0f)));
                let v_378 = v_377.x;
                let v_379 = mix(v_359, mix(mix(fract((sin(dot(v_375, vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_375 + vec2<f32>(1.0f, 0.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_378), mix(fract((sin(dot((v_375 + vec2<f32>(0.0f, 1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_375 + vec2<f32>(1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_378), v_377.y), v_370);
                let v_380 = (v_373 * vec2<f32>(3.09999990463256835938f, 1.79999995231628417969f));
                let v_381 = floor(v_380);
                let v_382 = fract(v_380);
                let v_383 = ((v_382 * v_382) * (vec2<f32>(3.0f) - (v_382 * 2.0f)));
                let v_384 = v_383.x;
                v_368 = mix(v_365, mix(mix(fract((sin(dot(v_381, vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_381 + vec2<f32>(1.0f, 0.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_384), mix(fract((sin(dot((v_381 + vec2<f32>(0.0f, 1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_381 + vec2<f32>(1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_384), v_383.y), v_370);
                v_369 = v_379;
              } else {
                v_368 = v_365;
                v_369 = v_359;
              }
              let v_385 = v_369;
              let v_386 = v_368;
              let v_387 = smoothstep(0.17000000178813934326f, 0.38999998569488525391f, ((0.18000000715255737305f * (v_385 - 0.5f)) - v_348));
              let v_388 = smoothstep(0.30000001192092895508f, 0.77999997138977050781f, ((0.55000001192092895508f * v_385) + (0.44999998807907104492f * v_386)));
              let v_389 = v_342.x;
              let v_390 = max(smoothstep(0.0f, 0.15000000596046447754f, (smoothstep(1.45000004768371582031f, 2.25f, v_389) * smoothstep(0.05999999865889549255f, 0.21999999880790710449f, -(v_348)))), ((smoothstep(0.60000002384185791016f, 1.70000004768371582031f, v_389) * v_387) * v_388));
              if (v_115) {
                v_345 = v_390;
                break;
              }
              var v_391 : vec2<f32>;
              if (v_16) {
                let v_392 = clamp(((v_9 - WaterFsUniforms.coastRect.xy) * v_15), vec2<f32>(), vec2<f32>(46.99900054931640625f));
                let v_393 = vec2<u32>(v_392);
                let v_394 = fract(v_392);
                let v_395 = ((v_393.y * 48u) + v_393.x);
                let v_396 = (vec2<f32>(0.0f, f32((((WaterFsUniforms.coastNodes[(v_395 / 8u)][((v_395 / 2u) % 4u)] >> ((16u * (v_395 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                let v_397 = (v_393 + vec2<u32>(1u, 0u));
                let v_398 = ((v_397.y * 48u) + v_397.x);
                let v_399 = (vec2<f32>(0.0f, f32((((WaterFsUniforms.coastNodes[(v_398 / 8u)][((v_398 / 2u) % 4u)] >> ((16u * (v_398 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                let v_400 = (v_393 + vec2<u32>(0u, 1u));
                let v_401 = ((v_400.y * 48u) + v_400.x);
                let v_402 = (vec2<f32>(0.0f, f32((((WaterFsUniforms.coastNodes[(v_401 / 8u)][((v_401 / 2u) % 4u)] >> ((16u * (v_401 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                let v_403 = (v_393 + vec2<u32>(1u));
                let v_404 = ((v_403.y * 48u) + v_403.x);
                let v_405 = (vec2<f32>(0.0f, f32((((WaterFsUniforms.coastNodes[(v_404 / 8u)][((v_404 / 2u) % 4u)] >> ((16u * (v_404 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                let v_406 = v_394.x;
                let v_407 = vec2<f32>(v_406, v_406);
                let v_408 = v_394.y;
                v_391 = mix(mix(v_396, v_399, v_407), mix(v_402, v_405, v_407), vec2<f32>(v_408, v_408));
              } else {
                v_391 = vec2<f32>(1.0f, 0.0f);
              }
              if ((v_391.y <= 0.25f)) {
                v_345 = v_390;
                break;
              }
              var v_409 : f32;
              switch(0u) {
                default: {
                  if (v_115) {
                    v_409 = 1.0f;
                    break;
                  }
                  var v_410 : vec2<f32>;
                  if (v_16) {
                    let v_411 = clamp(((v_9 - WaterFsUniforms.coastRect.xy) * v_15), vec2<f32>(), vec2<f32>(46.99900054931640625f));
                    let v_412 = vec2<u32>(v_411);
                    let v_413 = fract(v_411);
                    let v_414 = ((v_412.y * 48u) + v_412.x);
                    let v_415 = (vec2<f32>(f32(((WaterFsUniforms.coastNodes[(v_414 / 8u)][((v_414 / 2u) % 4u)] >> ((16u * (v_414 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                    let v_416 = (v_412 + vec2<u32>(1u, 0u));
                    let v_417 = ((v_416.y * 48u) + v_416.x);
                    let v_418 = (vec2<f32>(f32(((WaterFsUniforms.coastNodes[(v_417 / 8u)][((v_417 / 2u) % 4u)] >> ((16u * (v_417 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                    let v_419 = (v_412 + vec2<u32>(0u, 1u));
                    let v_420 = ((v_419.y * 48u) + v_419.x);
                    let v_421 = (vec2<f32>(f32(((WaterFsUniforms.coastNodes[(v_420 / 8u)][((v_420 / 2u) % 4u)] >> ((16u * (v_420 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                    let v_422 = (v_412 + vec2<u32>(1u));
                    let v_423 = ((v_422.y * 48u) + v_422.x);
                    let v_424 = (vec2<f32>(f32(((WaterFsUniforms.coastNodes[(v_423 / 8u)][((v_423 / 2u) % 4u)] >> ((16u * (v_423 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                    let v_425 = v_413.x;
                    let v_426 = vec2<f32>(v_425, v_425);
                    let v_427 = v_413.y;
                    v_410 = mix(mix(v_415, v_418, v_426), mix(v_421, v_424, v_426), vec2<f32>(v_427, v_427));
                  } else {
                    v_410 = vec2<f32>(1.0f, 0.0f);
                  }
                  let v_428 = v_410;
                  var v_429 : vec2<f32>;
                  if (v_16) {
                    let v_430 = clamp((((v_9 - (v_347 * 18.0f)) - WaterFsUniforms.coastRect.xy) * v_15), vec2<f32>(), vec2<f32>(46.99900054931640625f));
                    let v_431 = vec2<u32>(v_430);
                    let v_432 = fract(v_430);
                    let v_433 = ((v_431.y * 48u) + v_431.x);
                    let v_434 = (vec2<f32>(f32(((WaterFsUniforms.coastNodes[(v_433 / 8u)][((v_433 / 2u) % 4u)] >> ((16u * (v_433 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                    let v_435 = (v_431 + vec2<u32>(1u, 0u));
                    let v_436 = ((v_435.y * 48u) + v_435.x);
                    let v_437 = (vec2<f32>(f32(((WaterFsUniforms.coastNodes[(v_436 / 8u)][((v_436 / 2u) % 4u)] >> ((16u * (v_436 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                    let v_438 = (v_431 + vec2<u32>(0u, 1u));
                    let v_439 = ((v_438.y * 48u) + v_438.x);
                    let v_440 = (vec2<f32>(f32(((WaterFsUniforms.coastNodes[(v_439 / 8u)][((v_439 / 2u) % 4u)] >> ((16u * (v_439 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                    let v_441 = (v_431 + vec2<u32>(1u));
                    let v_442 = ((v_441.y * 48u) + v_441.x);
                    let v_443 = (vec2<f32>(f32(((WaterFsUniforms.coastNodes[(v_442 / 8u)][((v_442 / 2u) % 4u)] >> ((16u * (v_442 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                    let v_444 = v_432.x;
                    let v_445 = vec2<f32>(v_444, v_444);
                    let v_446 = v_432.y;
                    v_429 = mix(mix(v_434, v_437, v_445), mix(v_440, v_443, v_445), vec2<f32>(v_446, v_446));
                  } else {
                    v_429 = vec2<f32>(1.0f, 0.0f);
                  }
                  let v_447 = v_429;
                  var v_448 : vec2<f32>;
                  if (v_16) {
                    let v_449 = clamp((((v_9 - (v_347 * 30.0f)) - WaterFsUniforms.coastRect.xy) * v_15), vec2<f32>(), vec2<f32>(46.99900054931640625f));
                    let v_450 = vec2<u32>(v_449);
                    let v_451 = fract(v_449);
                    let v_452 = ((v_450.y * 48u) + v_450.x);
                    let v_453 = (vec2<f32>(f32(((WaterFsUniforms.coastNodes[(v_452 / 8u)][((v_452 / 2u) % 4u)] >> ((16u * (v_452 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                    let v_454 = (v_450 + vec2<u32>(1u, 0u));
                    let v_455 = ((v_454.y * 48u) + v_454.x);
                    let v_456 = (vec2<f32>(f32(((WaterFsUniforms.coastNodes[(v_455 / 8u)][((v_455 / 2u) % 4u)] >> ((16u * (v_455 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                    let v_457 = (v_450 + vec2<u32>(0u, 1u));
                    let v_458 = ((v_457.y * 48u) + v_457.x);
                    let v_459 = (vec2<f32>(f32(((WaterFsUniforms.coastNodes[(v_458 / 8u)][((v_458 / 2u) % 4u)] >> ((16u * (v_458 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                    let v_460 = (v_450 + vec2<u32>(1u));
                    let v_461 = ((v_460.y * 48u) + v_460.x);
                    let v_462 = (vec2<f32>(f32(((WaterFsUniforms.coastNodes[(v_461 / 8u)][((v_461 / 2u) % 4u)] >> ((16u * (v_461 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                    let v_463 = v_451.x;
                    let v_464 = vec2<f32>(v_463, v_463);
                    let v_465 = v_451.y;
                    v_448 = mix(mix(v_453, v_456, v_464), mix(v_459, v_462, v_464), vec2<f32>(v_465, v_465));
                  } else {
                    v_448 = vec2<f32>(1.0f, 0.0f);
                  }
                  let v_466 = v_448;
                  let v_467 = (smoothstep(0.10000000149011611938f, 0.41999998688697814941f, v_447.x) * smoothstep(0.34999999403953552246f, 0.80000001192092895508f, v_466.x));
                  v_409 = max(smoothstep(0.28000000119209289551f, 0.72000002861022949219f, v_428.x), v_467);
                }
              }
              let v_468 = v_409;
              if ((v_468 <= 0.00499999988824129105f)) {
                v_345 = v_390;
                break;
              }
              var v_469 : vec2<f32>;
              var v_470 : vec2<f32>;
              var v_471 : vec2<f32>;
              if (v_16) {
                let v_472 = clamp(((v_9 - WaterFsUniforms.coastRect.xy) * v_15), vec2<f32>(), vec2<f32>(46.99900054931640625f));
                let v_473 = vec2<u32>(v_472);
                let v_474 = fract(v_472);
                let v_475 = ((v_473.y * 48u) + v_473.x);
                let v_476 = (vec2<f32>(0.0f, f32((((WaterFsUniforms.coastNodes[(v_475 / 8u)][((v_475 / 2u) % 4u)] >> ((16u * (v_475 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                let v_477 = (v_473 + vec2<u32>(1u, 0u));
                let v_478 = ((v_477.y * 48u) + v_477.x);
                let v_479 = (vec2<f32>(0.0f, f32((((WaterFsUniforms.coastNodes[(v_478 / 8u)][((v_478 / 2u) % 4u)] >> ((16u * (v_478 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                let v_480 = (v_473 + vec2<u32>(0u, 1u));
                let v_481 = ((v_480.y * 48u) + v_480.x);
                let v_482 = (vec2<f32>(0.0f, f32((((WaterFsUniforms.coastNodes[(v_481 / 8u)][((v_481 / 2u) % 4u)] >> ((16u * (v_481 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                let v_483 = (v_473 + vec2<u32>(1u));
                let v_484 = ((v_483.y * 48u) + v_483.x);
                let v_485 = (vec2<f32>(0.0f, f32((((WaterFsUniforms.coastNodes[(v_484 / 8u)][((v_484 / 2u) % 4u)] >> ((16u * (v_484 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                let v_486 = v_474.x;
                let v_487 = vec2<f32>(v_486, v_486);
                let v_488 = v_474.y;
                let v_489 = vec2<f32>(v_488, v_488);
                let v_490 = mix(mix(v_476, v_479, v_487), mix(v_482, v_485, v_487), v_489);
                let v_491 = (mix((v_479 - v_476), (v_485 - v_482), v_489) * v_15);
                v_469 = (mix((v_482 - v_476), (v_485 - v_479), v_487) * v_15);
                v_470 = v_491;
                v_471 = v_490;
              } else {
                v_469 = vec2<f32>();
                v_470 = vec2<f32>();
                v_471 = vec2<f32>(1.0f, 0.0f);
              }
              let v_492 = v_471;
              let v_493 = v_470;
              let v_494 = v_469;
              let v_495 = v_492.y;
              var v_496 : vec3<f32>;
              {
                var v_497 : vec3<f32>;
                v_497 = vec3<f32>();
                var v_498 : i32;
                v_498 = 0i;
                loop {
                  var v_499 : vec3<f32>;
                  let v_500 = v_498;
                  let v_501 = v_497;
                  if ((v_500 < 10i)) {
                    let v_502 = WaterFsUniforms.waveParameters[v_500];
                    let v_503 = v_502.z;
                    if ((v_503 == 0.0f)) {
                      v_499 = v_501;
                      continue;
                    }
                    let v_504 = v_502.xy;
                    let v_505 = (dot(v_504, (v_9 + (v_347 * v_495))) - v_502.w);
                    let v_506 = sin(v_505);
                    let v_507 = (length(v_504) * v_503);
                    let v_508 = (v_504 * ((v_503 * cos(v_505)) * (1.0f + ((2.0f * v_507) * v_506))));
                    v_499 = (v_501 + vec3<f32>((v_503 * (v_506 + (v_507 * ((v_506 * v_506) - 0.5f)))), v_508.x, v_508.y));
                    continue;
                  } else {
                    v_496 = v_501;
                    break;
                  }

                  continuing {
                    v_497 = v_499;
                    v_498 = (v_500 + 1i);
                  }
                }
              }
              let v_509 = v_496;
              let v_510 = v_509.yz;
              let v_511 = dot(((v_510 + (vec2<f32>(v_493.y, v_494.y) * dot(v_510, v_347)))).xy, v_347);
              let v_512 = (v_353 * vec2<f32>(0.85000002384185791016f, 0.41999998688697814941f));
              let v_513 = floor(v_512);
              let v_514 = fract(v_512);
              let v_515 = ((v_514 * v_514) * (vec2<f32>(3.0f) - (v_514 * 2.0f)));
              let v_516 = v_515.x;
              let v_517 = mix(mix(fract((sin(dot(v_513, vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_513 + vec2<f32>(1.0f, 0.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_516), mix(fract((sin(dot((v_513 + vec2<f32>(0.0f, 1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_513 + vec2<f32>(1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_516), v_515.y);
              let v_518 = (v_353 * vec2<f32>(3.59999990463256835938f, 2.20000004768371582031f));
              let v_519 = floor(v_518);
              let v_520 = fract(v_518);
              let v_521 = ((v_520 * v_520) * (vec2<f32>(3.0f) - (v_520 * 2.0f)));
              let v_522 = v_521.x;
              let v_523 = mix(mix(fract((sin(dot(v_519, vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_519 + vec2<f32>(1.0f, 0.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_522), mix(fract((sin(dot((v_519 + vec2<f32>(0.0f, 1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_519 + vec2<f32>(1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_522), v_521.y);
              var v_524 : f32;
              var v_525 : f32;
              if (v_367) {
                let v_526 = clamp(((v_346 - v_349) / v_366), 0.0f, 1.0f);
                let v_527 = cos(v_350);
                let v_528 = sin(v_350);
                let v_529 = vec2<f32>(dot(v_9, vec2<f32>(v_527, v_528)), dot(v_9, vec2<f32>(-(v_528), v_527)));
                let v_530 = (v_529 * vec2<f32>(0.85000002384185791016f, 0.41999998688697814941f));
                let v_531 = floor(v_530);
                let v_532 = fract(v_530);
                let v_533 = ((v_532 * v_532) * (vec2<f32>(3.0f) - (v_532 * 2.0f)));
                let v_534 = v_533.x;
                let v_535 = mix(v_517, mix(mix(fract((sin(dot(v_531, vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_531 + vec2<f32>(1.0f, 0.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_534), mix(fract((sin(dot((v_531 + vec2<f32>(0.0f, 1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_531 + vec2<f32>(1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_534), v_533.y), v_526);
                let v_536 = (v_529 * vec2<f32>(3.59999990463256835938f, 2.20000004768371582031f));
                let v_537 = floor(v_536);
                let v_538 = fract(v_536);
                let v_539 = ((v_538 * v_538) * (vec2<f32>(3.0f) - (v_538 * 2.0f)));
                let v_540 = v_539.x;
                v_524 = mix(v_523, mix(mix(fract((sin(dot(v_537, vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_537 + vec2<f32>(1.0f, 0.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_540), mix(fract((sin(dot((v_537 + vec2<f32>(0.0f, 1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_537 + vec2<f32>(1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_540), v_539.y), v_526);
                v_525 = v_535;
              } else {
                v_524 = v_523;
                v_525 = v_517;
              }
              let v_541 = v_525;
              let v_542 = smoothstep(0.23999999463558197021f, 0.74000000953674316406f, ((0.55000001192092895508f * v_541) + (0.44999998807907104492f * v_524)));
              let v_543 = (smoothstep(0.34999999403953552246f, 4.19999980926513671875f, v_495) * v_468);
              let v_544 = (v_541 - 0.5f);
              let v_545 = smoothstep(0.09000000357627868652f, 0.30000001192092895508f, ((0.15999999642372131348f * v_544) - v_511));
              let v_546 = v_509.x;
              v_345 = max(v_390, max((((v_543 * v_545) * smoothstep(0.21999999880790710449f, 1.04999995231628417969f, v_546)) * v_542), ((((smoothstep(3.79999995231628417969f, 4.94999980926513671875f, v_495) * v_468) * smoothstep(-0.28000000119209289551f, 0.55000001192092895508f, (v_546 + (0.23999999463558197021f * v_544)))) * v_542) * 0.89999997615814208984f)));
            }
          }
          v_343 = (v_345 * (1.0f - smoothstep(WaterFsUniforms.wavePatch.z, WaterFsUniforms.wavePatch.w, v_12)));
        } else {
          v_343 = 0.0f;
        }
        let v_547 = v_343;
        let v_548 = WaterFsUniforms.cameraPosition_crossingTime.w;
        var v_549 : vec3<f32>;
        switch(0u) {
          default: {
            let v_550 = (v_9 - WaterFsUniforms.wakeOffset_presScale_histGain.xy);
            let v_551 = (24.0f - v_550.x);
            let v_552 = (v_551 * 0.25f);
            let v_553 = (v_548 - v_552);
            let v_554 = WaterFsUniforms.detailPhase_wakeAmp_surfScale.z;
            var v_555 : bool;
            if (!((v_554 == 0.0f))) {
              v_555 = (v_552 <= 0.0f);
            } else {
              v_555 = true;
            }
            var v_556 : bool;
            if (!(v_555)) {
              v_556 = (v_552 >= 12.0f);
            } else {
              v_556 = true;
            }
            var v_557 : bool;
            if (!(v_556)) {
              v_557 = (v_553 <= 0.0f);
            } else {
              v_557 = true;
            }
            var v_558 : bool;
            if (!(v_557)) {
              v_558 = (v_553 >= 12.0f);
            } else {
              v_558 = true;
            }
            if (v_558) {
              v_549 = vec3<f32>();
              break;
            }
            let v_559 = (v_550.y + 8.0f);
            let v_560 = sqrt(((v_559 * v_559) + 0.25f));
            let v_561 = (v_560 - (2.40000009536743164062f * v_553));
            if ((abs(v_561) >= 5.0f)) {
              v_549 = vec3<f32>();
              break;
            }
            let v_562 = (1.0f - ((v_561 * v_561) * 0.03999999910593032837f));
            let v_563 = (1.04719758033752441406f * v_561);
            let v_564 = sin(v_563);
            let v_565 = (((v_564 * v_562) * v_562) * v_562);
            let v_566 = (v_562 * (v_562 * (((1.04719758033752441406f * cos(v_563)) * v_562) - (((v_564 * 6.0f) * v_561) * 0.03999999910593032837f))));
            let v_567 = sin((v_551 * 0.06544984877109527588f));
            let v_568 = sin((v_553 * 0.26179939508438110352f));
            let v_569 = (v_567 * v_567);
            let v_570 = (v_568 * v_568);
            let v_571 = (0.26179939508438110352f * sin((v_551 * 0.13089969754219055176f)));
            let v_572 = (v_569 * v_570);
            let v_573 = (v_572 * v_566);
            v_549 = (vec3<f32>((v_572 * v_565), (((((v_571 * v_570) - (v_569 * (0.26179939508438110352f * sin((v_553 * 0.52359879016876220703f))))) * v_565) + (v_573 * 2.40000009536743164062f)) * -0.25f), ((v_573 * v_559) / v_560)) * v_554);
          }
        }
        let v_574 = v_549;
        var v_575 : f32;
        var v_576 : vec3<f32>;
        var v_577 : i32;
        switch(0u) {
          default: {
            let v_578 = WaterFsUniforms.flagsD.x;
            if ((v_578 != 0i)) {
              var v_579 : f32;
              var v_580 : vec3<f32>;
              switch(0u) {
                default: {
                  let v_581 = textureDimensions(objectWakeData, 0i);
                  let v_582 = vec2<f32>(f32(v_581.x), f32(v_581.y));
                  if ((WaterFsUniforms.flagsD.w != 0i)) {
                    let v_583 = ((v_9 - WaterFsUniforms.stampRect.xy) * WaterFsUniforms.stampRect.z);
                    let v_584 = v_583.x;
                    let v_585 = WaterFsUniforms.stampRect.w;
                    var v_586 : bool;
                    if ((v_584 >= v_585)) {
                      v_586 = (v_583.y >= v_585);
                    } else {
                      v_586 = false;
                    }
                    var v_587 : bool;
                    if (v_586) {
                      v_587 = (v_584 <= (1.0f - v_585));
                    } else {
                      v_587 = false;
                    }
                    var v_588 : bool;
                    if (v_587) {
                      v_588 = (v_583.y <= (1.0f - v_585));
                    } else {
                      v_588 = false;
                    }
                    if (v_588) {
                      let v_589 = textureSampleLevel(stampField, stampFieldSmp, v_583, 0.0f);
                      v_579 = v_589.w;
                      v_580 = v_589.xyz;
                      break;
                    }
                    let v_590 = WaterFsUniforms.flagsE.x;
                    var v_591 : f32;
                    var v_592 : vec3<f32>;
                    {
                      var v_593 : vec3<f32>;
                      v_593 = vec3<f32>();
                      var v_594 : f32;
                      v_594 = 0.0f;
                      var v_595 : i32;
                      v_595 = 0i;
                      loop {
                        var v_596 : vec3<f32>;
                        var v_597 : f32;
                        let v_598 = v_595;
                        let v_599 = v_594;
                        let v_600 = v_593;
                        if ((v_598 < 256i)) {
                          if ((v_598 >= v_590)) {
                            v_591 = v_599;
                            v_592 = v_600;
                            break;
                          }
                          let v_601 = i32((textureSampleLevel(objectWakeData, objectWakeSmp, ((vec2<f32>(f32(v_598), 2.0f) + vec2<f32>(0.5f)) / v_582), 0.0f).x + 0.5f));
                          let v_602 = f32(v_601);
                          let v_603 = textureSampleLevel(objectWakeData, objectWakeSmp, ((vec2<f32>(v_602, 0.0f) + vec2<f32>(0.5f)) / v_582), 0.0f);
                          let v_604 = textureSampleLevel(objectWakeData, objectWakeSmp, ((vec2<f32>(v_602, 1.0f) + vec2<f32>(0.5f)) / v_582), 0.0f);
                          var v_605 : bool;
                          if ((v_601 >= WaterFsUniforms.flagsD.z)) {
                            v_605 = (WaterFsUniforms.objectLives_reflTexel.y > 0.0f);
                          } else {
                            v_605 = false;
                          }
                          var v_606 : f32;
                          if (v_605) {
                            v_606 = WaterFsUniforms.objectLives_reflTexel.y;
                          } else {
                            v_606 = WaterFsUniforms.objectLives_reflTexel.x;
                          }
                          let v_607 = v_606;
                          var v_608 : f32;
                          var v_609 : vec3<f32>;
                          switch(0u) {
                            default: {
                              let v_610 = (v_9 - v_603.xy);
                              let v_611 = v_603.zw;
                              let v_612 = dot(v_610, v_611);
                              let v_613 = v_604.x;
                              if ((abs(v_612) >= v_613)) {
                                v_608 = v_599;
                                v_609 = vec3<f32>();
                                break;
                              }
                              let v_614 = vec2<f32>(-(v_603.w), v_603.z);
                              let v_615 = dot(v_610, v_614);
                              let v_616 = sqrt(((v_615 * v_615) + 0.25f));
                              let v_617 = v_604.y;
                              let v_618 = v_604.w;
                              let v_619 = (v_617 - (v_612 * v_618));
                              let v_620 = ((v_616 - 0.89999997615814208984f) - (2.40000009536743164062f * v_619));
                              var v_621 : bool;
                              if (!((v_620 <= -7.0f))) {
                                v_621 = (v_620 >= 2.0f);
                              } else {
                                v_621 = true;
                              }
                              if (v_621) {
                                v_608 = v_599;
                                v_609 = vec3<f32>();
                                break;
                              }
                              let v_622 = (0.25f + (0.25f * step(0.0f, v_620)));
                              let v_623 = (v_620 * v_620);
                              let v_624 = max(0.0f, (1.0f - ((v_623 * v_622) * v_622)));
                              let v_625 = (v_620 + 4.5f);
                              let v_626 = max(0.0f, (1.0f - ((v_625 * v_625) * 0.15999999642372131348f)));
                              let v_627 = (((v_624 * v_624) * v_624) - (((0.28000000119209289551f * v_626) * v_626) * v_626));
                              let v_628 = clamp((v_619 * 1.53846156597137451172f), 0.0f, 1.0f);
                              let v_629 = (0.25f * v_607);
                              let v_630 = clamp(((v_619 - ((0.75f * v_607) - (v_613 * v_618))) / v_629), 0.0f, 1.0f);
                              let v_631 = ((v_628 * v_628) * (3.0f - (2.0f * v_628)));
                              let v_632 = (1.0f - ((v_630 * v_630) * (3.0f - (2.0f * v_630))));
                              let v_633 = smoothstep(0.0f, 0.30000001192092895508f, v_617);
                              let v_634 = ((v_633 * v_631) * v_632);
                              let v_635 = (1.57079637050628662109f * (v_612 / v_613));
                              let v_636 = cos(v_635);
                              let v_637 = (v_636 * v_636);
                              let v_638 = ((((v_611 * ((((-3.14159274101257324219f / v_613) * v_636) * sin(v_635)) * v_627)) + (((v_614 * (v_615 / v_616)) + (v_611 * (2.40000009536743164062f * v_618))) * (v_637 * ((((((-6.0f * v_620) * v_622) * v_622) * v_624) * v_624) + (((v_625 * 0.26879999041557312012f) * v_626) * v_626))))) * v_634) - (v_611 * (((v_618 * v_637) * v_627) * (v_633 * (((((6.0f * v_628) * (1.0f - v_628)) * 1.53846156597137451172f) * v_632) - ((((v_631 * 6.0f) * v_630) * (1.0f - v_630)) / v_629))))));
                              let v_639 = max(0.0f, (1.0f - (v_623 * 4.93827152252197265625f)));
                              let v_640 = ((0.55000001192092895508f + (0.22499999403953552246f * sin(((2.29999995231628417969f * v_612) + (3.0f * v_619))))) + (0.22499999403953552246f * sin(((5.09999990463256835938f * v_612) - (4.19999980926513671875f * v_619)))));
                              let v_641 = v_604.z;
                              v_608 = (v_599 + ((((((clamp((v_641 * 0.55555558204650878906f), 0.0f, 1.0f) * v_637) * v_634) * v_639) * v_639) * v_639) * v_640));
                              v_609 = (vec3<f32>(((v_634 * v_637) * v_627), v_638.x, v_638.y) * v_641);
                            }
                          }
                          let v_642 = v_609;
                          let v_643 = v_608;
                          v_596 = (v_600 + v_642);
                          v_597 = v_643;
                          continue;
                        } else {
                          v_591 = v_599;
                          v_592 = v_600;
                          break;
                        }

                        continuing {
                          let v_644 = v_597;
                          v_593 = v_596;
                          v_594 = v_644;
                          v_595 = (v_598 + 1i);
                        }
                      }
                    }
                    let v_645 = v_592;
                    v_579 = v_591;
                    v_580 = v_645;
                    break;
                  }
                  let v_646 = WaterFsUniforms.flagsD.y;
                  var v_647 : f32;
                  var v_648 : vec3<f32>;
                  {
                    var v_649 : vec3<f32>;
                    v_649 = vec3<f32>();
                    var v_650 : f32;
                    v_650 = 0.0f;
                    var v_651 : i32;
                    v_651 = 0i;
                    loop {
                      var v_652 : vec3<f32>;
                      var v_653 : f32;
                      let v_654 = v_651;
                      let v_655 = v_650;
                      let v_656 = v_649;
                      if ((v_654 < 256i)) {
                        if ((v_654 >= v_646)) {
                          v_647 = v_655;
                          v_648 = v_656;
                          break;
                        }
                        let v_657 = f32(v_654);
                        let v_658 = textureSampleLevel(objectWakeData, objectWakeSmp, ((vec2<f32>(v_657, 0.0f) + vec2<f32>(0.5f)) / v_582), 0.0f);
                        let v_659 = textureSampleLevel(objectWakeData, objectWakeSmp, ((vec2<f32>(v_657, 1.0f) + vec2<f32>(0.5f)) / v_582), 0.0f);
                        var v_660 : bool;
                        if ((v_654 >= WaterFsUniforms.flagsD.z)) {
                          v_660 = (WaterFsUniforms.objectLives_reflTexel.y > 0.0f);
                        } else {
                          v_660 = false;
                        }
                        var v_661 : f32;
                        if (v_660) {
                          v_661 = WaterFsUniforms.objectLives_reflTexel.y;
                        } else {
                          v_661 = WaterFsUniforms.objectLives_reflTexel.x;
                        }
                        let v_662 = v_661;
                        var v_663 : f32;
                        var v_664 : vec3<f32>;
                        switch(0u) {
                          default: {
                            let v_665 = (v_9 - v_658.xy);
                            let v_666 = v_658.zw;
                            let v_667 = dot(v_665, v_666);
                            let v_668 = v_659.x;
                            if ((abs(v_667) >= v_668)) {
                              v_663 = v_655;
                              v_664 = vec3<f32>();
                              break;
                            }
                            let v_669 = vec2<f32>(-(v_658.w), v_658.z);
                            let v_670 = dot(v_665, v_669);
                            let v_671 = sqrt(((v_670 * v_670) + 0.25f));
                            let v_672 = v_659.y;
                            let v_673 = v_659.w;
                            let v_674 = (v_672 - (v_667 * v_673));
                            let v_675 = ((v_671 - 0.89999997615814208984f) - (2.40000009536743164062f * v_674));
                            var v_676 : bool;
                            if (!((v_675 <= -7.0f))) {
                              v_676 = (v_675 >= 2.0f);
                            } else {
                              v_676 = true;
                            }
                            if (v_676) {
                              v_663 = v_655;
                              v_664 = vec3<f32>();
                              break;
                            }
                            let v_677 = (0.25f + (0.25f * step(0.0f, v_675)));
                            let v_678 = (v_675 * v_675);
                            let v_679 = max(0.0f, (1.0f - ((v_678 * v_677) * v_677)));
                            let v_680 = (v_675 + 4.5f);
                            let v_681 = max(0.0f, (1.0f - ((v_680 * v_680) * 0.15999999642372131348f)));
                            let v_682 = (((v_679 * v_679) * v_679) - (((0.28000000119209289551f * v_681) * v_681) * v_681));
                            let v_683 = clamp((v_674 * 1.53846156597137451172f), 0.0f, 1.0f);
                            let v_684 = (0.25f * v_662);
                            let v_685 = clamp(((v_674 - ((0.75f * v_662) - (v_668 * v_673))) / v_684), 0.0f, 1.0f);
                            let v_686 = ((v_683 * v_683) * (3.0f - (2.0f * v_683)));
                            let v_687 = (1.0f - ((v_685 * v_685) * (3.0f - (2.0f * v_685))));
                            let v_688 = smoothstep(0.0f, 0.30000001192092895508f, v_672);
                            let v_689 = ((v_688 * v_686) * v_687);
                            let v_690 = (1.57079637050628662109f * (v_667 / v_668));
                            let v_691 = cos(v_690);
                            let v_692 = (v_691 * v_691);
                            let v_693 = ((((v_666 * ((((-3.14159274101257324219f / v_668) * v_691) * sin(v_690)) * v_682)) + (((v_669 * (v_670 / v_671)) + (v_666 * (2.40000009536743164062f * v_673))) * (v_692 * ((((((-6.0f * v_675) * v_677) * v_677) * v_679) * v_679) + (((v_680 * 0.26879999041557312012f) * v_681) * v_681))))) * v_689) - (v_666 * (((v_673 * v_692) * v_682) * (v_688 * (((((6.0f * v_683) * (1.0f - v_683)) * 1.53846156597137451172f) * v_687) - ((((v_686 * 6.0f) * v_685) * (1.0f - v_685)) / v_684))))));
                            let v_694 = max(0.0f, (1.0f - (v_678 * 4.93827152252197265625f)));
                            let v_695 = ((0.55000001192092895508f + (0.22499999403953552246f * sin(((2.29999995231628417969f * v_667) + (3.0f * v_674))))) + (0.22499999403953552246f * sin(((5.09999990463256835938f * v_667) - (4.19999980926513671875f * v_674)))));
                            let v_696 = v_659.z;
                            v_663 = (v_655 + ((((((clamp((v_696 * 0.55555558204650878906f), 0.0f, 1.0f) * v_692) * v_689) * v_694) * v_694) * v_694) * v_695));
                            v_664 = (vec3<f32>(((v_689 * v_692) * v_682), v_693.x, v_693.y) * v_696);
                          }
                        }
                        let v_697 = v_664;
                        let v_698 = v_663;
                        v_652 = (v_656 + v_697);
                        v_653 = v_698;
                        continue;
                      } else {
                        v_647 = v_655;
                        v_648 = v_656;
                        break;
                      }

                      continuing {
                        let v_699 = v_653;
                        v_649 = v_652;
                        v_650 = v_699;
                        v_651 = (v_654 + 1i);
                      }
                    }
                  }
                  let v_700 = v_648;
                  v_579 = v_647;
                  v_580 = v_700;
                }
              }
              let v_701 = v_580;
              v_575 = v_579;
              v_576 = v_701;
              v_577 = v_578;
              break;
            }
            let v_702 = min(WaterFsUniforms.flagsD.y, 64i);
            var v_703 : f32;
            var v_704 : f32;
            var v_705 : vec2<f32>;
            var v_706 : vec2<f32>;
            {
              var v_707 : f32;
              v_707 = 0.0f;
              var v_708 : vec2<f32>;
              v_708 = vec2<f32>();
              var v_709 : vec2<f32>;
              v_709 = vec2<f32>();
              var v_710 : f32;
              v_710 = 0.0f;
              var v_711 : i32;
              v_711 = 0i;
              loop {
                var v_712 : f32;
                var v_713 : vec2<f32>;
                var v_714 : vec2<f32>;
                var v_715 : f32;
                let v_716 = v_711;
                let v_717 = v_710;
                let v_718 = v_709;
                let v_719 = v_708;
                let v_720 = v_707;
                if ((v_716 < v_702)) {
                  let v_721 = WaterFsLegacyWakes.playerWakeOrigins[v_716];
                  let v_722 = WaterFsLegacyWakes.playerWakeParameters[v_716];
                  let v_723 = (v_9 - v_721.xy);
                  let v_724 = v_721.zw;
                  let v_725 = vec2<f32>(-(v_721.w), v_721.z);
                  let v_726 = dot(v_723, v_724);
                  let v_727 = v_722.x;
                  if ((abs(v_726) >= v_727)) {
                    v_712 = v_720;
                    v_713 = v_719;
                    v_714 = v_718;
                    v_715 = v_717;
                    continue;
                  }
                  let v_728 = v_722.w;
                  let v_729 = (v_722.y - (v_726 * v_728));
                  var v_730 : bool;
                  if (!((v_729 <= 0.40000000596046447754f))) {
                    v_730 = (v_729 >= 20.0f);
                  } else {
                    v_730 = true;
                  }
                  if (v_730) {
                    v_712 = v_720;
                    v_713 = v_719;
                    v_714 = v_718;
                    v_715 = v_717;
                    continue;
                  }
                  let v_731 = dot(v_723, v_725);
                  let v_732 = sqrt(((v_731 * v_731) + 0.25f));
                  let v_733 = ((v_732 - 0.89999997615814208984f) - (1.60000002384185791016f * v_729));
                  if ((abs(v_733) >= 4.5f)) {
                    v_712 = v_720;
                    v_713 = v_719;
                    v_714 = v_718;
                    v_715 = v_717;
                    continue;
                  }
                  let v_734 = (v_727 * v_727);
                  let v_735 = (1.0f - ((v_726 * v_726) / v_734));
                  let v_736 = (1.0f - ((v_733 * v_733) * 0.04938271641731262207f));
                  let v_737 = ((v_735 * v_735) * v_735);
                  let v_738 = ((v_736 * v_736) * v_736);
                  let v_739 = (-(v_724) * v_728);
                  let v_740 = ((v_725 * (v_731 / v_732)) - (v_739 * 1.60000002384185791016f));
                  let v_741 = (v_737 * v_738);
                  let v_742 = ((v_724 * (((((-6.0f * v_726) / v_734) * v_735) * v_735) * v_738)) + (v_740 * (v_737 * (((v_733 * -0.29629629850387573242f) * v_736) * v_736))));
                  let v_743 = clamp((v_729 - 0.40000000596046447754f), 0.0f, 1.0f);
                  let v_744 = clamp(((v_729 - 14.0f) * 0.16666667163372039795f), 0.0f, 1.0f);
                  let v_745 = ((v_743 * v_743) * (3.0f - (2.0f * v_743)));
                  let v_746 = (1.0f - ((v_744 * v_744) * (3.0f - (2.0f * v_744))));
                  let v_747 = (v_745 * v_746);
                  let v_748 = (1.04719758033752441406f * (v_733 - (1.39999997615814208984f * v_729)));
                  let v_749 = sin(v_748);
                  let v_750 = v_722.z;
                  let v_751 = ((v_750 * v_747) * v_749);
                  let v_752 = (v_718 + ((v_742 * v_751) + ((((v_739 * (((((6.0f * v_743) * (1.0f - v_743)) * v_746) - ((v_745 * v_744) * (1.0f - v_744))) * v_749)) + ((v_740 - (v_739 * 1.39999997615814208984f)) * (v_747 * (1.04719758033752441406f * cos(v_748))))) * v_750) * v_741)));
                  v_712 = (v_720 + (v_741 * v_751));
                  v_713 = (v_719 + v_742);
                  v_714 = v_752;
                  v_715 = (v_717 + v_741);
                  continue;
                } else {
                  v_703 = v_717;
                  v_704 = v_720;
                  v_705 = v_719;
                  v_706 = v_718;
                  break;
                }

                continuing {
                  let v_753 = v_715;
                  let v_754 = v_714;
                  let v_755 = v_713;
                  v_707 = v_712;
                  v_708 = v_755;
                  v_709 = v_754;
                  v_710 = v_753;
                  v_711 = (v_716 + 1i);
                }
              }
            }
            let v_756 = v_706;
            let v_757 = v_705;
            let v_758 = v_704;
            let v_759 = v_703;
            let v_760 = (1.0f + (v_759 * v_759));
            let v_761 = sqrt(v_760);
            let v_762 = (v_756 - (v_757 * ((v_758 * v_759) / v_760)));
            v_575 = 0.0f;
            v_576 = (vec3<f32>(v_758, v_762.x, v_762.y) / vec3<f32>(v_761, v_761, v_761));
            v_577 = v_578;
          }
        }
        let v_763 = v_577;
        let v_764 = v_576;
        let v_765 = (v_574 + v_764);
        let v_766 = v_765.x;
        let v_767 = ((v_765.yz * v_201) + (v_203 * v_766));
        let v_768 = (v_575 * v_201);
        let v_769 = (((vec3<f32>((v_766 * v_201), v_767.x, v_767.y) + vec3<f32>(v_202, v_205, v_206)) + vec3<f32>(v_208, v_210, v_211)) + vec3<f32>(v_213, v_215, v_216));
        let v_770 = (v_342.yz + v_769.yz);
        var v_771 : vec2<f32>;
        if ((v_14 != 0i)) {
          let v_772 = WaterFsUniforms.wavePatch.w;
          let v_773 = WaterFsUniforms.wavePatch.z;
          let v_774 = (v_772 - v_773);
          let v_775 = clamp(((v_12 - v_773) / v_774), 0.0f, 1.0f);
          let v_776 = max(v_12, 0.00100000004749745131f);
          v_771 = ((v_770 * (1.0f - ((v_775 * v_775) * (3.0f - (2.0f * v_775))))) + (((v_11 * (((-6.0f * v_775) * (1.0f - v_775)) / v_774)) / vec2<f32>(v_776, v_776)) * (v_342.x + v_769.x)));
        } else {
          v_771 = v_770;
        }
        let v_777 = v_771;
        var v_778 : bool;
        if ((v_217 != 0i)) {
          v_778 = (v_763 == 0i);
        } else {
          v_778 = false;
        }
        var v_779 : vec2<f32>;
        if (v_778) {
          v_779 = (v_777 * mix(0.55000001192092895508f, 1.0f, v_62));
        } else {
          v_779 = v_777;
        }
        let v_780 = v_779;
        let v_781 = normalize(vec3<f32>(-(v_780.x), 1.0f, -(v_780.y)));
        let v_782 = (v_44 * (vec3<f32>(0.77999997138977050781f, 0.93999999761581420898f, 1.0f) * (0.94999998807907104492f + (0.34999999403953552246f * dot(v_781.xz, vec2<f32>(0.69999998807907104492f))))));
        v_219 = v_769;
        v_220 = v_781;
        v_221 = v_547;
        v_222 = v_768;
        v_223 = v_782;
      } else {
        v_219 = vec3<f32>();
        v_220 = v_45;
        v_221 = 0.0f;
        v_222 = 0.0f;
        v_223 = (v_44 * vec3<f32>(0.72000002861022949219f, 0.89999997615814208984f, 1.0f));
      }
      let v_783 = v_223;
      let v_784 = v_222;
      let v_785 = v_221;
      let v_786 = v_220;
      let v_787 = v_219;
      let v_788 = (v_217 != 0i);
      var v_789 : vec3<f32>;
      var v_790 : vec3<f32>;
      if (v_788) {
        var v_791 : vec2<f32>;
        if (v_36) {
          let v_792 = WaterFsUniforms.historyDecode.z;
          let v_793 = WaterFsUniforms.historyDecode.w;
          let v_794 = cos(v_792);
          let v_795 = sin(v_792);
          let v_796 = vec2<f32>(v_794, v_795);
          let v_797 = normalize((v_796 + (vec2<f32>(v_795, -(v_794)) * 0.15999999642372131348f)));
          let v_798 = (dot(v_796, v_9) * 1.64999997615814208984f);
          let v_799 = WaterFsUniforms.detailPhase_wakeAmp_surfScale.x;
          let v_800 = (dot(v_797, v_9) * 3.70000004768371582031f);
          let v_801 = WaterFsUniforms.detailPhase_wakeAmp_surfScale.y;
          let v_802 = (v_796 * cos((v_798 - v_799)));
          let v_803 = (1.0f - smoothstep(0.64999997615814208984f, 2.5f, (1.64999997615814208984f * v_10)));
          let v_804 = ((v_797 * cos((v_800 - v_801))) * 0.44999998807907104492f);
          let v_805 = (1.0f - smoothstep(0.64999997615814208984f, 2.5f, (3.70000004768371582031f * v_10)));
          let v_806 = ((v_802 * v_803) + (v_804 * v_805));
          let v_807 = (v_793 - v_792);
          var v_808 : vec2<f32>;
          if ((abs(v_807) > 0.00009999999747378752f)) {
            let v_809 = clamp(((WaterFsUniforms.coastRect.w - v_792) / v_807), 0.0f, 1.0f);
            let v_810 = cos(v_793);
            let v_811 = sin(v_793);
            let v_812 = vec2<f32>(v_810, v_811);
            let v_813 = normalize((v_812 + (vec2<f32>(v_811, -(v_810)) * 0.15999999642372131348f)));
            let v_814 = ((dot(v_812, v_9) * 1.64999997615814208984f) - v_799);
            let v_815 = ((dot(v_813, v_9) * 3.70000004768371582031f) - v_801);
            v_808 = mix(v_806, (((v_812 * cos(v_814)) * v_803) + (((v_813 * cos(v_815)) * 0.44999998807907104492f) * v_805)), vec2<f32>(v_809, v_809));
          } else {
            v_808 = v_806;
          }
          v_791 = v_808;
        } else {
          let v_816 = ((dot(vec2<f32>(-0.60000002384185791016f, -0.80000001192092895508f), v_9) * 1.64999997615814208984f) - WaterFsUniforms.detailPhase_wakeAmp_surfScale.x);
          let v_817 = ((dot(vec2<f32>(0.80000001192092895508f, -0.60000002384185791016f), v_9) * 3.70000004768371582031f) - WaterFsUniforms.detailPhase_wakeAmp_surfScale.y);
          v_791 = (((vec2<f32>(-0.60000002384185791016f, -0.80000001192092895508f) * cos(v_816)) * (1.0f - smoothstep(0.64999997615814208984f, 2.5f, (1.64999997615814208984f * v_10)))) + (((vec2<f32>(0.80000001192092895508f, -0.60000002384185791016f) * cos(v_817)) * 0.44999998807907104492f) * (1.0f - smoothstep(0.64999997615814208984f, 2.5f, (3.70000004768371582031f * v_10)))));
        }
        let v_818 = (v_786.xz + ((v_791 * mix(0.00400000018998980522f, 0.03500000014901161194f, v_62)) * (1.0f + (1.20000004768371582031f * v_81))));
        let v_819 = normalize(vec3<f32>(v_818.x, v_786.y, v_818.y));
        let v_820 = (v_783 * mix(vec3<f32>(0.97000002861022949219f, 1.00999999046325683594f, 1.0f), vec3<f32>(1.03999996185302734375f, 1.07000005245208740234f, 0.98000001907348632812f), vec3<f32>(v_62, v_62, v_62)));
        let v_821 = ((1.0f - smoothstep(0.80000001192092895508f, 2.0f, v_56.y)) * v_57);
        let v_822 = ((1.0f - smoothstep(0.5f, 4.0f, v_56.x)) * v_57);
        let v_823 = (0.34999999403953552246f * v_821);
        let v_824 = ((mix(v_820, ((v_820 * vec3<f32>(1.05999994277954101562f, 1.10000002384185791016f, 1.0f)) + vec3<f32>(0.01999999955296516418f, 0.02999999932944774628f, 0.00999999977648258209f)), vec3<f32>(v_823, v_823, v_823)) * (1.0f + (0.05999999865889549255f * v_822))) * (1.0f - (0.14000000059604644775f * v_81)));
        v_789 = v_819;
        v_790 = v_824;
      } else {
        v_789 = v_786;
        v_790 = v_783;
      }
      let v_825 = v_790;
      let v_826 = v_789;
      var v_827 : f32;
      var v_828 : vec2<f32>;
      var v_829 : i32;
      switch(0u) {
        default: {
          let v_830 = WaterFsUniforms.flagsE.y;
          if ((v_830 == 0i)) {
            v_827 = 0.0f;
            v_828 = vec2<f32>();
            v_829 = v_830;
            break;
          }
          let v_831 = (v_9 - WaterFsUniforms.historyRect.xy);
          let v_832 = WaterFsUniforms.historyRect.z;
          let v_833 = (v_831 * v_832);
          let v_834 = (min(v_833, (vec2<f32>(1.0f) - v_833)) * (1.0f / v_832));
          let v_835 = smoothstep(0.0f, WaterFsUniforms.historyRect.w, min(v_834.x, v_834.y));
          if ((v_835 <= 0.0f)) {
            v_827 = 0.0f;
            v_828 = vec2<f32>();
            v_829 = v_830;
            break;
          }
          let v_836 = max(f32(textureDimensions(historyField, 0i).x), 1.0f);
          let v_837 = (1.0f / v_836);
          let v_838 = textureSampleLevel(historyField, historyFieldSmp, v_833, 0.0f);
          let v_839 = vec2<f32>(v_837, 0.0f);
          let v_840 = textureSampleLevel(historyField, historyFieldSmp, (v_833 + v_839), 0.0f).y;
          let v_841 = WaterFsUniforms.historyDecode.x;
          let v_842 = WaterFsUniforms.historyDecode.y;
          let v_843 = (textureSampleLevel(historyField, historyFieldSmp, (v_833 - v_839), 0.0f).y - v_841);
          let v_844 = vec2<f32>(0.0f, v_837);
          let v_845 = (textureSampleLevel(historyField, historyFieldSmp, (v_833 + v_844), 0.0f).y - v_841);
          let v_846 = (textureSampleLevel(historyField, historyFieldSmp, (v_833 - v_844), 0.0f).y - v_841);
          var v_847 : f32;
          if (v_36) {
            let v_848 = WaterFsUniforms.historyDecode.z;
            let v_849 = WaterFsUniforms.historyDecode.w;
            let v_850 = cos(v_848);
            let v_851 = sin(v_848);
            let v_852 = dot(v_9, vec2<f32>(v_850, v_851));
            let v_853 = dot(v_9, vec2<f32>(-(v_851), v_850));
            let v_854 = (0.5f + ((0.25f * sin((((v_853 * 3.40000009536743164062f) + (1.60000002384185791016f * sin((v_852 * 0.44999998807907104492f)))) + (0.80000001192092895508f * sin(((v_852 * 1.29999995231628417969f) + (v_853 * 0.69999998807907104492f))))))) * (0.60000002384185791016f + (0.40000000596046447754f * sin(((v_852 * 0.89999997615814208984f) + (2.0f * sin((v_853 * 1.10000002384185791016f)))))))));
            let v_855 = (v_849 - v_848);
            var v_856 : f32;
            if ((abs(v_855) > 0.00009999999747378752f)) {
              let v_857 = clamp(((WaterFsUniforms.coastRect.w - v_848) / v_855), 0.0f, 1.0f);
              let v_858 = cos(v_849);
              let v_859 = sin(v_849);
              let v_860 = dot(v_9, vec2<f32>(v_858, v_859));
              let v_861 = dot(v_9, vec2<f32>(-(v_859), v_858));
              v_856 = mix(v_854, (0.5f + ((0.25f * sin((((v_861 * 3.40000009536743164062f) + (1.60000002384185791016f * sin((v_860 * 0.44999998807907104492f)))) + (0.80000001192092895508f * sin(((v_860 * 1.29999995231628417969f) + (v_861 * 0.69999998807907104492f))))))) * (0.60000002384185791016f + (0.40000000596046447754f * sin(((v_860 * 0.89999997615814208984f) + (2.0f * sin((v_861 * 1.10000002384185791016f))))))))), v_857);
            } else {
              v_856 = v_854;
            }
            v_847 = v_856;
          } else {
            let v_862 = dot(v_9, vec2<f32>(-0.60000002384185791016f, -0.80000001192092895508f));
            let v_863 = dot(v_9, vec2<f32>(0.80000001192092895508f, -0.60000002384185791016f));
            v_847 = (0.5f + ((0.25f * sin((((v_863 * 3.40000009536743164062f) + (1.60000002384185791016f * sin((v_862 * 0.44999998807907104492f)))) + (0.80000001192092895508f * sin(((v_862 * 1.29999995231628417969f) + (v_863 * 0.69999998807907104492f))))))) * (0.60000002384185791016f + (0.40000000596046447754f * sin(((v_862 * 0.89999997615814208984f) + (2.0f * sin((v_863 * 1.10000002384185791016f)))))))));
          }
          let v_864 = v_847;
          let v_865 = (v_835 * smoothstep((v_864 - 0.20000000298023223877f), (v_864 + 0.15000000596046447754f), v_838.x));
          let v_866 = (1.0f - smoothstep(0.34999999403953552246f, 0.89999997615814208984f, v_10));
          let v_867 = (2.0f / (v_836 * v_832));
          let v_868 = ((((vec2<f32>((v_842 * ((v_840 - v_841) - v_843)), (v_842 * (v_845 - v_846))) / vec2<f32>(v_867, v_867)) * WaterFsUniforms.wakeOffset_presScale_histGain.w) * v_835) * v_866);
          v_827 = v_865;
          v_828 = v_868;
          v_829 = v_830;
        }
      }
      let v_869 = v_829;
      let v_870 = v_828;
      let v_871 = v_827;
      var v_872 : f32;
      if (v_788) {
        v_872 = mix(1.25f, 0.85000002384185791016f, v_62);
      } else {
        v_872 = 1.0f;
      }
      let v_873 = (v_870 * v_872);
      var v_874 : vec3<f32>;
      var v_875 : vec3<f32>;
      if ((v_869 != 0i)) {
        let v_876 = v_826.y;
        let v_877 = normalize(vec3<f32>((v_826.x - (v_873.x * v_876)), v_876, (v_826.z - (v_873.y * v_876))));
        let v_878 = (v_825 * (1.0f + (0.34999999403953552246f * dot(v_873, vec2<f32>(0.69999998807907104492f)))));
        v_874 = v_877;
        v_875 = v_878;
      } else {
        v_874 = v_826;
        v_875 = v_825;
      }
      let v_879 = v_875;
      let v_880 = v_874;
      let v_881 = (WaterFsUniforms.flagsC.y != 0i);
      var v_882 : vec3<f32>;
      var v_883 : vec3<f32>;
      if (v_881) {
        var v_884 : vec2<f32>;
        switch(0u) {
          default: {
            let v_885 = max(f32(textureDimensions(nordicTile, 0i).x), 1.0f);
            let v_886 = vec2<f32>(v_885, v_885);
            let v_887 = (((v_9 * vec2<f32>(0.28000000119209289551f, 0.18000000715255737305f)) - WaterFsUniforms.shoreFoam_gustOffset.zw) / v_886);
            let v_888 = smoothstep(0.20000000298023223877f, 0.69999998807907104492f, textureSampleLevel(nordicTile, nordicTileSmp, v_887, 0.0f).z);
            if (v_36) {
              let v_889 = WaterFsUniforms.historyDecode.z;
              let v_890 = WaterFsUniforms.historyDecode.w;
              let v_891 = cos(v_889);
              let v_892 = sin(v_889);
              let v_893 = vec2<f32>(v_891, v_892);
              let v_894 = vec2<f32>(-(v_892), v_891);
              let v_895 = normalize((v_893 + (v_894 * 0.14000000059604644775f)));
              let v_896 = normalize((v_893 - (v_894 * 0.18000000715255737305f)));
              let v_897 = WaterFsUniforms.nordicPhase.x;
              let v_898 = vec2<f32>(v_892, -(v_891));
              let v_899 = vec2<f32>((0.63999998569488525391f * dot(v_9, v_898)), dot(v_9, v_893));
              let v_900 = vec2<f32>(0.0f, v_897);
              let v_901 = log2(max(1.0f, (v_10 * 4.0f)));
              let v_902 = (textureSampleLevel(nordicTile, nordicTileSmp, (((v_899 * 4.0f) - v_900) / v_886), v_901).xy - vec2<f32>(0.50196081399917602539f));
              let v_903 = WaterFsUniforms.nordicPhase.y;
              let v_904 = vec2<f32>(v_895.y, -(v_895.x));
              let v_905 = vec2<f32>(0.0f, v_903);
              let v_906 = ((vec2<f32>((0.63999998569488525391f * dot(v_9, v_904)), dot(v_9, v_895)) * 10.0f) - v_905);
              let v_907 = log2(max(1.0f, (v_10 * 10.0f)));
              let v_908 = (textureSampleLevel(nordicTile, nordicTileSmp, (v_906 / v_886), v_907).xy - vec2<f32>(0.50196081399917602539f));
              let v_909 = WaterFsUniforms.nordicPhase.z;
              let v_910 = vec2<f32>(v_896.y, -(v_896.x));
              let v_911 = vec2<f32>(0.0f, v_909);
              let v_912 = ((vec2<f32>((0.63999998569488525391f * dot(v_9, v_910)), dot(v_9, v_896)) * 17.0f) - v_911);
              let v_913 = log2(max(1.0f, (v_10 * 17.0f)));
              let v_914 = (textureSampleLevel(nordicTile, nordicTileSmp, (v_912 / v_886), v_913).xy - vec2<f32>(0.50196081399917602539f));
              let v_915 = vec2<f32>(0.0f, WaterFsUniforms.nordicPhase.w);
              let v_916 = log2(max(1.0f, (v_10 * 32.0f)));
              let v_917 = (textureSampleLevel(nordicTile, nordicTileSmp, (((v_899 * 32.0f) - v_915) / v_886), v_916).xy - vec2<f32>(0.50196081399917602539f));
              let v_918 = ((((v_898 * (0.63999998569488525391f * v_902.x)) + (v_893 * v_902.y)) + ((((v_904 * (0.63999998569488525391f * v_908.x)) + (v_895 * v_908.y)) + ((v_910 * (0.63999998569488525391f * v_914.x)) + (v_896 * v_914.y))) * 0.87000000476837158203f)) + (((v_898 * (0.63999998569488525391f * v_917.x)) + (v_893 * v_917.y)) * 0.55000001192092895508f));
              let v_919 = (v_890 - v_889);
              var v_920 : vec2<f32>;
              if ((abs(v_919) > 0.00009999999747378752f)) {
                let v_921 = clamp(((WaterFsUniforms.coastRect.w - v_889) / v_919), 0.0f, 1.0f);
                let v_922 = cos(v_890);
                let v_923 = sin(v_890);
                let v_924 = vec2<f32>(v_922, v_923);
                let v_925 = vec2<f32>(-(v_923), v_922);
                let v_926 = normalize((v_924 + (v_925 * 0.14000000059604644775f)));
                let v_927 = normalize((v_924 - (v_925 * 0.18000000715255737305f)));
                let v_928 = vec2<f32>(v_923, -(v_922));
                let v_929 = vec2<f32>((0.63999998569488525391f * dot(v_9, v_928)), dot(v_9, v_924));
                let v_930 = (textureSampleLevel(nordicTile, nordicTileSmp, (((v_929 * 4.0f) - v_900) / v_886), v_901).xy - vec2<f32>(0.50196081399917602539f));
                let v_931 = vec2<f32>(v_926.y, -(v_926.x));
                let v_932 = ((vec2<f32>((0.63999998569488525391f * dot(v_9, v_931)), dot(v_9, v_926)) * 10.0f) - v_905);
                let v_933 = (textureSampleLevel(nordicTile, nordicTileSmp, (v_932 / v_886), v_907).xy - vec2<f32>(0.50196081399917602539f));
                let v_934 = vec2<f32>(v_927.y, -(v_927.x));
                let v_935 = ((vec2<f32>((0.63999998569488525391f * dot(v_9, v_934)), dot(v_9, v_927)) * 17.0f) - v_911);
                let v_936 = (textureSampleLevel(nordicTile, nordicTileSmp, (v_935 / v_886), v_913).xy - vec2<f32>(0.50196081399917602539f));
                let v_937 = (textureSampleLevel(nordicTile, nordicTileSmp, (((v_929 * 32.0f) - v_915) / v_886), v_916).xy - vec2<f32>(0.50196081399917602539f));
                v_920 = mix(v_918, ((((v_928 * (0.63999998569488525391f * v_930.x)) + (v_924 * v_930.y)) + ((((v_931 * (0.63999998569488525391f * v_933.x)) + (v_926 * v_933.y)) + ((v_934 * (0.63999998569488525391f * v_936.x)) + (v_927 * v_936.y))) * 0.87000000476837158203f)) + (((v_928 * (0.63999998569488525391f * v_937.x)) + (v_924 * v_937.y)) * 0.55000001192092895508f)), vec2<f32>(v_921, v_921));
              } else {
                v_920 = v_918;
              }
              v_884 = (v_920 * (0.31999999284744262695f + (0.75999999046325683594f * v_888)));
              break;
            }
            let v_938 = WaterFsUniforms.nordicPhase.x;
            let v_939 = ((vec2<f32>((0.63999998569488525391f * dot(v_9, vec2<f32>(0.95999997854232788086f, -0.28000000119209289551f))), dot(v_9, vec2<f32>(0.28000000119209289551f, 0.95999997854232788086f))) * 4.0f) - vec2<f32>(0.0f, v_938));
            let v_940 = log2(max(1.0f, (v_10 * 4.0f)));
            let v_941 = (textureSampleLevel(nordicTile, nordicTileSmp, (v_939 / v_886), v_940).xy - vec2<f32>(0.50196081399917602539f));
            let v_942 = WaterFsUniforms.nordicPhase.y;
            let v_943 = ((vec2<f32>((0.63999998569488525391f * dot(v_9, vec2<f32>(0.57200002670288085938f, 0.81999999284744262695f))), dot(v_9, vec2<f32>(-0.81999999284744262695f, 0.57200002670288085938f))) * 10.0f) - vec2<f32>(0.0f, v_942));
            let v_944 = log2(max(1.0f, (v_10 * 10.0f)));
            let v_945 = (textureSampleLevel(nordicTile, nordicTileSmp, (v_943 / v_886), v_944).xy - vec2<f32>(0.50196081399917602539f));
            let v_946 = WaterFsUniforms.nordicPhase.z;
            let v_947 = ((vec2<f32>((0.63999998569488525391f * dot(v_9, vec2<f32>(0.70399999618530273438f, -0.70999997854232788086f))), dot(v_9, vec2<f32>(0.70999997854232788086f, 0.70399999618530273438f))) * 17.0f) - vec2<f32>(0.0f, v_946));
            let v_948 = log2(max(1.0f, (v_10 * 17.0f)));
            let v_949 = (textureSampleLevel(nordicTile, nordicTileSmp, (v_947 / v_886), v_948).xy - vec2<f32>(0.50196081399917602539f));
            let v_950 = WaterFsUniforms.nordicPhase.w;
            let v_951 = ((vec2<f32>((0.63999998569488525391f * dot(v_9, vec2<f32>(0.99800002574920654297f, -0.05999999865889549255f))), dot(v_9, vec2<f32>(0.05999999865889549255f, 0.99800002574920654297f))) * 32.0f) - vec2<f32>(0.0f, v_950));
            let v_952 = log2(max(1.0f, (v_10 * 32.0f)));
            let v_953 = (textureSampleLevel(nordicTile, nordicTileSmp, (v_951 / v_886), v_952).xy - vec2<f32>(0.50196081399917602539f));
            v_884 = (((((vec2<f32>(0.95999997854232788086f, -0.28000000119209289551f) * (0.63999998569488525391f * v_941.x)) + (vec2<f32>(0.28000000119209289551f, 0.95999997854232788086f) * v_941.y)) + ((((vec2<f32>(0.57200002670288085938f, 0.81999999284744262695f) * (0.63999998569488525391f * v_945.x)) + (vec2<f32>(-0.81999999284744262695f, 0.57200002670288085938f) * v_945.y)) + ((vec2<f32>(0.70399999618530273438f, -0.70999997854232788086f) * (0.63999998569488525391f * v_949.x)) + (vec2<f32>(0.70999997854232788086f, 0.70399999618530273438f) * v_949.y))) * 0.87000000476837158203f)) + (((vec2<f32>(0.99800002574920654297f, -0.05999999865889549255f) * (0.63999998569488525391f * v_953.x)) + (vec2<f32>(0.05999999865889549255f, 0.99800002574920654297f) * v_953.y)) * 0.55000001192092895508f)) * (0.31999999284744262695f + (0.75999999046325683594f * v_888)));
          }
        }
        let v_954 = v_884;
        let v_955 = WaterFsUniforms.nordicOptions.x;
        var v_956 : vec2<f32>;
        if ((v_955 == 1.0f)) {
          v_956 = (v_954 * 0.5f);
        } else {
          v_956 = v_954;
        }
        let v_957 = v_956;
        var v_958 : vec2<f32>;
        if ((v_955 == 2.0f)) {
          v_958 = (v_957 * 1.5f);
        } else {
          v_958 = v_957;
        }
        let v_959 = v_958;
        var v_960 : vec2<f32>;
        if (v_788) {
          v_960 = (v_959 * mix(0.44999998807907104492f, 1.0f, v_62));
        } else {
          v_960 = v_959;
        }
        let v_961 = v_960;
        let v_962 = normalize((v_880 - (vec3<f32>(v_961.x, 0.0f, v_961.y) * v_880.y)));
        let v_963 = WaterFsUniforms.nordicOptions.z;
        let v_964 = (v_963 == 1.0f);
        let v_965 = (v_963 == 2.0f);
        let v_966 = select(select(vec3<f32>(0.02500000037252902985f, 0.28999999165534973145f, 0.36000001430511474609f), vec3<f32>(0.04500000178813934326f, 0.25f, 0.43999999761581420898f), vec3<bool>(v_964, v_964, v_964)), vec3<f32>(0.05000000074505805969f, 0.33000001311302185059f, 0.28999999165534973145f), vec3<bool>(v_965, v_965, v_965));
        var v_967 : bool;
        if (v_788) {
          v_967 = (v_55 != 0i);
        } else {
          v_967 = false;
        }
        var v_968 : vec3<f32>;
        if (v_967) {
          v_968 = (v_966 + ((vec3<f32>(0.15999999642372131348f, 0.15000000596046447754f, 0.03999999910593032837f) * exp((vec3<f32>(-1.12999999523162841797f, -0.41999998688697814941f, -0.28999999165534973145f) * v_56.y))) * v_57));
        } else {
          v_968 = v_966;
        }
        let v_969 = ((v_968 * v_43) * (1.0f + clamp(dot(v_961, vec2<f32>(0.64999997615814208984f, 1.14999997615814208984f)), -0.36000001430511474609f, 0.43999999761581420898f)));
        v_882 = v_962;
        v_883 = v_969;
      } else {
        v_882 = v_880;
        v_883 = v_879;
      }
      let v_970 = v_883;
      let v_971 = v_882;
      let v_972 = (WaterFsUniforms.cameraPosition_crossingTime.xyz - v_3);
      let v_973 = normalize(v_972);
      var v_974 : vec3<f32>;
      var v_975 : f32;
      switch(0u) {
        default: {
          let v_976 = WaterFsUniforms.highlightTint_windowLight.w;
          let v_977 = WaterFsUniforms.flagsC.z;
          var v_978 : bool;
          if ((v_977 != 0i)) {
            v_978 = (v_976 <= 0.0f);
          } else {
            v_978 = true;
          }
          if (v_978) {
            v_974 = vec3<f32>();
            v_975 = v_976;
            break;
          }
          let v_979 = textureDimensions(lightClusters, 0i);
          let v_980 = vec2<f32>(f32(v_979.x), f32(v_979.y));
          var v_981 : vec2<i32>;
          var v_982 : bool;
          switch(0u) {
            default: {
              let v_983 = (v_977 == 2i);
              if (v_983) {
                v_981 = vec2<i32>(0i, WaterFsUniforms.flagsC.w);
                v_982 = v_983;
                break;
              }
              let v_984 = WaterFsUniforms.lightClusterLayout.x;
              let v_985 = floor((v_9 / vec2<f32>(v_984, v_984)));
              let v_986 = WaterFsUniforms.lightClusterLayout.y;
              let v_987 = vec2<f32>(v_986, v_986);
              let v_988 = (v_985 - (v_987 * floor((v_985 / v_987))));
              let v_989 = (i32(WaterFsUniforms.lightClusterLayout.z) + ((i32(v_988.y) * i32(v_986)) + i32(v_988.x)));
              let v_990 = textureSampleLevel(lightClusters, lightClustersSmp, ((vec2<f32>(vec2<i32>((v_989 % 256i), (v_989 / 256i))) + vec2<f32>(0.5f)) / v_980), 0.0f);
              v_981 = vec2<i32>(i32(v_990.x), i32(v_990.y));
              v_982 = v_983;
            }
          }
          let v_991 = v_982;
          let v_992 = v_981;
          let v_993 = reflect(-(v_973), v_971);
          var v_994 : vec3<f32>;
          {
            var v_995 : vec3<f32>;
            v_995 = vec3<f32>();
            var v_996 : i32;
            v_996 = 0i;
            loop {
              var v_997 : vec3<f32>;
              let v_998 = v_996;
              let v_999 = v_995;
              if ((v_998 < v_992.y)) {
                var v_1000 : i32;
                switch(0u) {
                  default: {
                    if (v_991) {
                      v_1000 = v_998;
                      break;
                    }
                    let v_1001 = (v_992.x + v_998);
                    let v_1002 = (i32(WaterFsUniforms.lightClusterLayout.w) + (v_1001 / 4i));
                    let v_1003 = textureSampleLevel(lightClusters, lightClustersSmp, ((vec2<f32>(vec2<i32>((v_1002 % 256i), (v_1002 / 256i))) + vec2<f32>(0.5f)) / v_980), 0.0f);
                    let v_1004 = (v_1001 % 4i);
                    if ((v_1004 == 0i)) {
                      v_1000 = i32(v_1003.x);
                      break;
                    }
                    if ((v_1004 == 1i)) {
                      v_1000 = i32(v_1003.y);
                      break;
                    }
                    if ((v_1004 == 2i)) {
                      v_1000 = i32(v_1003.z);
                      break;
                    }
                    v_1000 = i32(v_1003.w);
                  }
                }
                let v_1005 = (v_1000 * 4i);
                let v_1006 = textureSampleLevel(lightClusters, lightClustersSmp, ((vec2<f32>(vec2<i32>((v_1005 % 256i), (v_1005 / 256i))) + vec2<f32>(0.5f)) / v_980), 0.0f);
                let v_1007 = (v_1006.xyz - v_3);
                let v_1008 = length(v_1007);
                let v_1009 = v_1006.w;
                if ((v_1008 >= v_1009)) {
                  v_997 = v_999;
                  continue;
                }
                let v_1010 = max(v_1008, 0.00100000004749745131f);
                let v_1011 = (v_1007 / vec3<f32>(v_1010, v_1010, v_1010));
                let v_1012 = (v_1005 + 1i);
                let v_1013 = textureSampleLevel(lightClusters, lightClustersSmp, ((vec2<f32>(vec2<i32>((v_1012 % 256i), (v_1012 / 256i))) + vec2<f32>(0.5f)) / v_980), 0.0f);
                let v_1014 = (v_1005 + 3i);
                let v_1015 = textureSampleLevel(lightClusters, lightClustersSmp, ((vec2<f32>(vec2<i32>((v_1014 % 256i), (v_1014 / 256i))) + vec2<f32>(0.5f)) / v_980), 0.0f);
                let v_1016 = v_1015.y;
                var v_1017 : f32;
                if ((v_1016 >= 0.0f)) {
                  let v_1018 = (v_1005 + 2i);
                  v_1017 = smoothstep(v_1016, v_1015.x, dot(normalize(textureSampleLevel(lightClusters, lightClustersSmp, ((vec2<f32>(vec2<i32>((v_1018 % 256i), (v_1018 / 256i))) + vec2<f32>(0.5f)) / v_980), 0.0f).xyz), -(v_1011)));
                } else {
                  v_1017 = 1.0f;
                }
                let v_1019 = v_1017;
                let v_1020 = (1.0f - (v_1008 / v_1009));
                let v_1021 = pow(max(dot(v_993, v_1011), 0.0f), 48.0f);
                v_997 = (v_999 + (v_1013.xyz * ((((v_1013.w * v_1020) * v_1020) * v_1019) * ((0.15999999642372131348f * max(v_1011.y, 0.0f)) + (1.20000004768371582031f * v_1021)))));
                continue;
              } else {
                v_994 = v_999;
                break;
              }

              continuing {
                v_995 = v_997;
                v_996 = (v_998 + 1i);
              }
            }
          }
          v_974 = (v_994 * v_976);
          v_975 = v_976;
        }
      }
      let v_1022 = v_975;
      let v_1023 = v_974;
      if ((WaterFsUniforms.flagsA.w == 0i)) {
        let v_1024 = (0.55000001192092895508f * v_871);
        let v_1025 = mix(v_970, (vec3<f32>(0.64999997615814208984f, 0.77999997138977050781f, 0.80000001192092895508f) * v_43), vec3<f32>(v_1024, v_1024, v_1024));
        var v_1026 : vec3<f32>;
        switch(0u) {
          default: {
            var v_1027 : f32;
            switch(0u) {
              default: {
                if ((WaterFsUniforms.flagsB.w == 0i)) {
                  v_1027 = -1.0f;
                  break;
                }
                let v_1028 = textureSampleLevel(sceneDepth, sceneDepthSmp, (v_1.xy * WaterFsUniforms.sceneDepthParams.zw), 0.0f).x;
                if ((v_1028 >= 1.0f)) {
                  v_1027 = -1.0f;
                  break;
                }
                let v_1029 = WaterFsUniforms.sceneDepthParams.x;
                let v_1030 = WaterFsUniforms.sceneDepthParams.y;
                let v_1031 = (v_1029 * v_1030);
                let v_1032 = (v_1030 - v_1029);
                let v_1033 = ((v_1031 / max((v_1030 - (v_1028 * v_1032)), 0.00000099999999747524f)) - (v_1031 / max((v_1030 - (v_1.z * v_1032)), 0.00000099999999747524f)));
                v_1027 = select(v_1033, -1.0f, (v_1033 < 0.0f));
              }
            }
            let v_1034 = v_1027;
            if ((v_1034 < 0.0f)) {
              v_1026 = v_1025;
              break;
            }
            let v_1035 = length(v_972);
            let v_1036 = ((1.0f - smoothstep(0.20000000298023223877f, (2.0f + (0.01499999966472387314f * v_1035)), v_1034)) * (1.0f - smoothstep(250.0f, 400.0f, v_1035)));
            let v_1037 = v_3.x;
            let v_1038 = v_3.z;
            let v_1039 = (v_1036 * smoothstep(0.25f, 0.69999998807907104492f, (0.5f + (0.5f * sin(((((v_1037 * 1.89999997615814208984f) + (v_1038 * 1.29999995231628417969f)) + (1.5f * sin(((v_1038 * 0.69999998807907104492f) - (v_1037 * 0.40000000596046447754f))))) + WaterFsUniforms.detailPhase_wakeAmp_surfScale.x))))));
            var v_1040 : f32;
            var v_1041 : f32;
            if ((WaterFsUniforms.wakeOffset_presScale_histGain.z > 1.0f)) {
              let v_1042 = (floor(((v_1036 * 3.0f) + 0.5f)) * 0.3333333432674407959f);
              v_1040 = (floor(((v_1039 * 3.0f) + 0.5f)) * 0.3333333432674407959f);
              v_1041 = v_1042;
            } else {
              v_1040 = v_1039;
              v_1041 = v_1036;
            }
            let v_1043 = v_1041;
            let v_1044 = (0.55000001192092895508f * v_1040);
            v_1026 = mix((v_1025 * (1.0f + (0.10000000149011611938f * v_1043))), (vec3<f32>(0.69999998807907104492f, 0.81999999284744262695f, 0.83999997377395629883f) * v_43), vec3<f32>(v_1044, v_1044, v_1044));
          }
        }
        let v_1045 = v_1026;
        var v_1046 : vec2<f32>;
        switch(0u) {
          default: {
            var v_1047 : bool;
            if ((v_55 != 0i)) {
              v_1047 = (WaterFsUniforms.shoreFoam_gustOffset.x <= 0.0f);
            } else {
              v_1047 = true;
            }
            var v_1048 : bool;
            if (!(v_1047)) {
              v_1048 = (v_57 <= 0.0f);
            } else {
              v_1048 = true;
            }
            if (v_1048) {
              v_1046 = vec2<f32>();
              break;
            }
            let v_1049 = max((v_56.x - WaterFsUniforms.shoreFoam_gustOffset.y), 0.0f);
            let v_1050 = (1.0f - smoothstep(0.30000001192092895508f, 1.60000002384185791016f, v_1049));
            let v_1051 = (v_9 * 0.44999998807907104492f);
            let v_1052 = floor(v_1051);
            let v_1053 = fract(v_1051);
            let v_1054 = ((v_1053 * v_1053) * (vec2<f32>(3.0f) - (v_1053 * 2.0f)));
            let v_1055 = v_1054.x;
            let v_1056 = (0.64999997615814208984f * mix(mix(fract((sin(dot(v_1052, vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_1052 + vec2<f32>(1.0f, 0.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_1055), mix(fract((sin(dot((v_1052 + vec2<f32>(0.0f, 1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_1052 + vec2<f32>(1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_1055), v_1054.y));
            let v_1057 = ((v_9 * 1.29999995231628417969f) + vec2<f32>(17.0f));
            let v_1058 = floor(v_1057);
            let v_1059 = fract(v_1057);
            let v_1060 = ((v_1059 * v_1059) * (vec2<f32>(3.0f) - (v_1059 * 2.0f)));
            let v_1061 = v_1060.x;
            let v_1062 = (v_1056 + (0.34999999403953552246f * mix(mix(fract((sin(dot(v_1058, vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_1058 + vec2<f32>(1.0f, 0.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_1061), mix(fract((sin(dot((v_1058 + vec2<f32>(0.0f, 1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_1058 + vec2<f32>(1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_1061), v_1060.y)));
            v_1046 = ((vec2<f32>(v_1050, (((1.0f - smoothstep(0.05000000074505805969f, 0.40000000596046447754f, v_1049)) * smoothstep(0.44999998807907104492f, 0.69999998807907104492f, v_1062)) * (1.0f - smoothstep(150.0f, 350.0f, length(v_972))))) * v_57) * WaterFsUniforms.shoreFoam_gustOffset.x);
          }
        }
        let v_1063 = v_1046;
        let v_1064 = (0.40000000596046447754f * v_1063.y);
        let v_1065 = mix((v_1045 * (1.0f - (0.11999999731779098511f * v_1063.x))), (vec3<f32>(0.66000002622604370117f, 0.80000001192092895508f, 0.81999999284744262695f) * v_43), vec3<f32>(v_1064, v_1064, v_1064));
        var v_1066 : f32;
        switch(0u) {
          default: {
            if ((WaterFsUniforms.flagsB.x == 0i)) {
              v_1066 = 1.0f;
              break;
            }
            let v_1067 = WaterFsUniforms.sunDirection_waterShadowFloor.w;
            var v_1068 : f32;
            switch(0u) {
              default: {
                let v_1069 = vec4<f32>(v_60, v_3.y, v_59, 1.0f);
                let v_1070 = (v_1069 * transpose(WaterFsUniforms.lightViewProjection));
                let v_1071 = v_1070.w;
                let v_1072 = (v_1070.xyz / vec3<f32>(v_1071, v_1071, v_1071));
                let v_1073 = v_1072.x;
                let v_1074 = ((v_1073 * 0.5f) + 0.5f);
                let v_1075 = v_1072.y;
                let v_1076 = (0.5f - (v_1075 * 0.5f));
                let v_1077 = v_1072.z;
                let v_1078 = max(abs(v_1073), abs(v_1075));
                var v_1079 : bool;
                if ((v_1074 > 0.0f)) {
                  v_1079 = (v_1074 < 1.0f);
                } else {
                  v_1079 = false;
                }
                var v_1080 : bool;
                if (v_1079) {
                  v_1080 = (v_1076 > 0.0f);
                } else {
                  v_1080 = false;
                }
                var v_1081 : bool;
                if (v_1080) {
                  v_1081 = (v_1076 < 1.0f);
                } else {
                  v_1081 = false;
                }
                var v_1082 : bool;
                if (v_1081) {
                  v_1082 = (v_1077 > 0.0f);
                } else {
                  v_1082 = false;
                }
                var v_1083 : bool;
                if (v_1082) {
                  v_1083 = (v_1077 < 1.0f);
                } else {
                  v_1083 = false;
                }
                var v_1084 : f32;
                if (v_1083) {
                  v_1084 = select(1.0f, 0.0f, ((v_1077 - 0.00018000000272877514f) > textureSampleLevel(shadowMap, shadowSmp, vec2<f32>(v_1074, v_1076), 0.0f).x));
                } else {
                  v_1084 = 1.0f;
                }
                let v_1085 = v_1084;
                if ((WaterFsUniforms.flagsB.y == 0i)) {
                  v_1068 = v_1085;
                  break;
                }
                let v_1086 = (1.0f - smoothstep(0.69999998807907104492f, 0.94999998807907104492f, v_1078));
                if ((v_1086 >= 1.0f)) {
                  v_1068 = v_1085;
                  break;
                }
                let v_1087 = (v_1069 * transpose(WaterFsUniforms.farLightViewProjection));
                let v_1088 = v_1087.w;
                let v_1089 = (v_1087.xyz / vec3<f32>(v_1088, v_1088, v_1088));
                let v_1090 = v_1089.x;
                let v_1091 = ((v_1090 * 0.5f) + 0.5f);
                let v_1092 = v_1089.y;
                let v_1093 = (0.5f - (v_1092 * 0.5f));
                let v_1094 = v_1089.z;
                var v_1095 : bool;
                if ((v_1091 > 0.0f)) {
                  v_1095 = (v_1091 < 1.0f);
                } else {
                  v_1095 = false;
                }
                var v_1096 : bool;
                if (v_1095) {
                  v_1096 = (v_1093 > 0.0f);
                } else {
                  v_1096 = false;
                }
                var v_1097 : bool;
                if (v_1096) {
                  v_1097 = (v_1093 < 1.0f);
                } else {
                  v_1097 = false;
                }
                var v_1098 : bool;
                if (v_1097) {
                  v_1098 = (v_1094 > 0.0f);
                } else {
                  v_1098 = false;
                }
                var v_1099 : bool;
                if (v_1098) {
                  v_1099 = (v_1094 < 1.0f);
                } else {
                  v_1099 = false;
                }
                var v_1100 : f32;
                if (v_1099) {
                  v_1100 = mix(select(1.0f, 0.0f, ((v_1094 - 0.00011454545165179297f) > textureSampleLevel(farShadowMap, farShadowSmp, vec2<f32>(v_1091, v_1093), 0.0f).x)), 1.0f, smoothstep(0.80000001192092895508f, 0.98000001907348632812f, max(abs(v_1090), abs(v_1092))));
                } else {
                  v_1100 = 1.0f;
                }
                v_1068 = mix(v_1100, v_1085, v_1086);
              }
            }
            v_1066 = mix(v_1067, 1.0f, v_1068);
          }
        }
        let v_1101 = ((v_1065 * v_1066) + v_1023);
        v_8 = vec4<f32>(v_1101.x, v_1101.y, v_1101.z, 1.0f);
        break;
      }
      let v_1102 = vec4<f32>(v_60, v_3.y, v_59, 1.0f);
      let v_1103 = (v_1102 * transpose(WaterFsUniforms.reflectionViewProjection));
      let v_1104 = v_1103.w;
      let v_1105 = max(v_1104, 0.00009999999747378752f);
      let v_1106 = (v_1103.xy / vec2<f32>(v_1105, v_1105));
      let v_1107 = v_3.x;
      let v_1108 = v_3.z;
      let v_1109 = (vec2<f32>((sin(((v_1107 * 0.09000000357627868652f) + WaterFsUniforms.reflectionRipplePhase.x)) + sin(((v_1108 * 0.05000000074505805969f) - WaterFsUniforms.reflectionRipplePhase.y))), (sin(((v_1108 * 0.07999999821186065674f) + WaterFsUniforms.reflectionRipplePhase.z)) + sin(((v_1107 * 0.03999999910593032837f) + WaterFsUniforms.reflectionRipplePhase.w)))) * 0.00249999994412064552f);
      var v_1110 : vec2<f32>;
      if (v_218) {
        v_1110 = (v_971.xz * 0.07999999821186065674f);
      } else {
        v_1110 = v_1109;
      }
      let v_1111 = v_1110;
      var v_1112 : bool;
      if (v_788) {
        v_1112 = (v_13 == 0i);
      } else {
        v_1112 = false;
      }
      var v_1113 : vec2<f32>;
      if (v_1112) {
        v_1113 = ((v_971.xz * 0.05999999865889549255f) + (v_1111 * mix(0.25f, 0.75f, v_62)));
      } else {
        v_1113 = v_1111;
      }
      let v_1114 = v_1113;
      var v_1115 : vec2<f32>;
      var v_1116 : f32;
      if (v_881) {
        var v_1117 : f32;
        if (v_788) {
          v_1117 = (1.0f - smoothstep(0.10000000149011611938f, 0.30000001192092895508f, v_973.y));
        } else {
          v_1117 = 0.0f;
        }
        let v_1118 = v_1117;
        let v_1119 = v_971.xz;
        let v_1120 = (v_1119 * vec2<f32>(-0.09000000357627868652f, -0.23999999463558197021f));
        let v_1121 = (v_1119 * vec2<f32>(-28.8000011444091796875f, -48.0f));
        let v_1122 = vec2<f32>(v_1118, v_1118);
        let v_1123 = mix(((round((v_1121 * 0.5f)) * 2.0f) * vec2<f32>(0.00312500004656612873f, 0.00499999988824129105f)), v_1120, v_1122);
        let v_1124 = WaterFsUniforms.nordicOptions.w;
        var v_1125 : vec2<f32>;
        if ((v_1124 == 1.0f)) {
          v_1125 = mix((round(v_1121) * vec2<f32>(0.00312500004656612873f, 0.00499999988824129105f)), v_1120, v_1122);
        } else {
          v_1125 = v_1123;
        }
        let v_1126 = (v_1124 == 2.0f);
        v_1115 = select(v_1125, v_1120, vec2<bool>(v_1126, v_1126));
        v_1116 = v_1118;
      } else {
        v_1115 = v_1114;
        v_1116 = 0.0f;
      }
      let v_1127 = v_1116;
      let v_1128 = v_1115;
      let v_1129 = (vec2<f32>(((v_1106.x * 0.5f) + 0.5f), (0.5f - (v_1106.y * 0.5f))) + vec2<f32>(v_1128.x, -(v_1128.y)));
      let v_1130 = min(v_1129, (vec2<f32>(1.0f) - v_1129));
      let v_1131 = select(smoothstep(0.0f, 0.02500000037252902985f, min(v_1130.x, v_1130.y)), 0.0f, (v_1104 <= 0.0f));
      let v_1132 = clamp(v_1129, vec2<f32>(0.00400000018998980522f), vec2<f32>(0.99599999189376831055f));
      let v_1133 = textureSampleLevel(reflectionTexture, reflectionSmp, v_1132, 0.0f);
      let v_1134 = v_1133.xyz;
      let v_1135 = dot(v_971, v_973);
      let v_1136 = max(0.0f, v_1135);
      let v_1137 = (1.0f - v_1136);
      let v_1138 = (v_1137 * v_1137);
      let v_1139 = mix(0.10000000149011611938f, select(0.41999998688697814941f, 0.29999998211860656738f, v_218), v_1138);
      var v_1140 : f32;
      if (v_788) {
        v_1140 = mix(0.12999999523162841797f, mix(0.37999999523162841797f, 0.25f, v_62), v_1138);
      } else {
        v_1140 = v_1139;
      }
      let v_1141 = ((v_1140 * (1.0f - (0.5f * v_81))) * v_1131);
      let v_1142 = mix(v_970, (v_1134 * vec3<f32>(0.95999997854232788086f, 0.99000000953674316406f, 1.0f)), vec3<f32>(v_1141, v_1141, v_1141));
      let v_1143 = WaterFsUniforms.glintColor_glintSparkle.xyz;
      var v_1144 : f32;
      if (any((v_1143 > vec3<f32>()))) {
        var v_1145 : f32;
        switch(0u) {
          default: {
            var v_1146 : bool;
            if (v_80) {
              v_1146 = (v_217 == 0i);
            } else {
              v_1146 = true;
            }
            if (v_1146) {
              v_1145 = 0.0f;
              break;
            }
            let v_1147 = normalize(WaterFsUniforms.sunDirection_waterShadowFloor.xyz);
            let v_1148 = -(v_973);
            let v_1149 = smoothstep(0.89999997615814208984f, 0.98500001430511474609f, dot(reflect(v_1148, v_971), v_1147));
            if ((v_1149 <= 0.0f)) {
              v_1145 = 0.0f;
              break;
            }
            let v_1150 = (v_9 + (vec2<f32>(sin(((v_59 * 0.82999998331069946289f) + (2.0f * sin((v_60 * 0.31000000238418579102f))))), sin(((v_60 * 0.70999997854232788086f) + (2.0f * sin((v_59 * 0.37000000476837158203f)))))) * 0.89999997615814208984f));
            var v_1151 : vec2<f32>;
            {
              var v_1152 : vec2<f32>;
              v_1152 = vec2<f32>();
              var v_1153 : i32;
              v_1153 = 0i;
              loop {
                let v_1154 = v_1153;
                let v_1155 = v_1152;
                if ((v_1154 < 5i)) {
                  continue;
                } else {
                  v_1151 = v_1155;
                  break;
                }

                continuing {
                  let v_1156 = WaterFsUniforms.glitterWaves[v_1154].xy;
                  let v_1157 = length(v_1156);
                  v_1152 = (v_1155 + ((v_1156 / vec2<f32>(v_1157, v_1157)) * cos((dot(v_1156, v_1150) - WaterFsUniforms.glitterWaves[v_1154].z))));
                  v_1153 = (v_1154 + 1i);
                }
              }
            }
            let v_1158 = v_1151;
            let v_1159 = dot(reflect(v_1148, normalize(vec3<f32>((v_971.x - (0.10999999940395355225f * v_1158.x)), v_971.y, (v_971.z - (0.10999999940395355225f * v_1158.y))))), v_1147);
            let v_1160 = (1.0f - (0.00120000005699694157f * (1.0f + (3.0f * min(v_10, 4.0f)))));
            let v_1161 = length(v_972);
            let v_1162 = ((((v_1149 * step(v_1160, v_1159)) * mix(0.34999999403953552246f, 1.0f, v_62)) * smoothstep(10.0f, 35.0f, v_1161)) * (1.0f - (0.89999997615814208984f * WaterFsUniforms.squallWater.w)));
            let v_1163 = WaterFsUniforms.glintColor_glintSparkle.w;
            if ((v_1163 >= 1.0f)) {
              v_1145 = v_1162;
              break;
            }
            v_1145 = ((v_1162 * step(fract((dot(floor((v_1150 * 1.70000004768371582031f)), vec2<f32>(0.61799997091293334961f, 0.38190001249313354492f)) * 7.30999994277954101562f)), v_1163)) * (1.0f - smoothstep(1.5f, 4.5f, v_10)));
          }
        }
        let v_1164 = (0.75f * v_1145);
        var v_1165 : f32;
        switch(0u) {
          default: {
            let v_1166 = WaterFsUniforms.waterLight_glintSheen.w;
            var v_1167 : bool;
            if (!((v_1166 <= 0.0f))) {
              v_1167 = (v_79 == 0i);
            } else {
              v_1167 = true;
            }
            var v_1168 : bool;
            if (!(v_1167)) {
              v_1168 = (v_217 == 0i);
            } else {
              v_1168 = true;
            }
            if (v_1168) {
              v_1165 = 0.0f;
              break;
            }
            let v_1169 = normalize(WaterFsUniforms.sunDirection_waterShadowFloor.xyz);
            let v_1170 = reflect(-(v_973), normalize(mix(v_971, vec3<f32>(0.0f, 1.0f, 0.0f), vec3<f32>(0.34999999403953552246f))));
            let v_1171 = normalize(v_1170.xz);
            let v_1172 = normalize(v_1169.xz);
            let v_1173 = v_1172.y;
            let v_1174 = v_1172.x;
            let v_1175 = abs(atan2(((v_1171.x * v_1173) - (v_1171.y * v_1174)), dot(v_1171, v_1172)));
            let v_1176 = abs((asin(clamp(v_1170.y, -1.0f, 1.0f)) - asin(clamp(v_1169.y, -1.0f, 1.0f))));
            let v_1177 = ((1.0f - smoothstep(0.03500000014901161194f, 0.09000000357627868652f, v_1175)) * (1.0f - smoothstep(0.05999999865889549255f, 0.40000000596046447754f, v_1176)));
            let v_1178 = length(v_972);
            v_1165 = ((v_1166 * floor(((((v_1177 * mix(0.40000000596046447754f, 1.0f, step(-0.25f, sin((((dot(v_9, v_1172) * 1.29999995231628417969f) + (1.60000002384185791016f * sin((dot(v_9, vec2<f32>(-(v_1173), v_1174)) * 0.44999998807907104492f)))) + WaterFsUniforms.detailPhase_wakeAmp_surfScale.x))))) * ((mix(0.60000002384185791016f, 1.0f, v_62) * smoothstep(10.0f, 35.0f, v_1178)) * (1.0f - (0.89999997615814208984f * WaterFsUniforms.squallWater.w)))) * 3.0f) + 0.34999999403953552246f))) * 0.3333333432674407959f);
          }
        }
        v_1144 = max(v_1164, v_1165);
      } else {
        v_1144 = 0.0f;
      }
      let v_1179 = v_1144;
      var v_1180 : vec3<f32>;
      var v_1181 : vec3<f32>;
      var v_1182 : f32;
      if (v_881) {
        let v_1183 = (0.03999999910593032837f + (0.95999997854232788086f * pow((1.0f - clamp(v_1135, 0.0f, 1.0f)), 3.79999995231628417969f)));
        var v_1184 : vec3<f32> = v_1134;
        v_1184.y = max(v_1133.y, (0.83999997377395629883f * v_1133.z));
        let v_1185 = v_1184;
        let v_1186 = (v_1131 * v_1183);
        let v_1187 = sqrt(mix((v_970 * v_970), (v_1185 * v_1185), vec3<f32>(v_1186, v_1186, v_1186)));
        let v_1188 = dot(v_1187, vec3<f32>(0.23999999463558197021f, 0.66000002622604370117f, 0.10000000149011611938f));
        let v_1189 = mix((round((v_1188 * 13.0f)) * 0.07692307978868484497f), v_1188, v_1127);
        let v_1190 = WaterFsUniforms.nordicOptions.w;
        var v_1191 : f32;
        if ((v_1190 == 1.0f)) {
          v_1191 = mix((round((v_1188 * 26.0f)) * 0.03846153989434242249f), v_1188, v_1127);
        } else {
          v_1191 = v_1189;
        }
        let v_1192 = select(v_1191, v_1188, (v_1190 == 2.0f));
        let v_1193 = vec3<f32>(v_1192, v_1192, v_1192);
        let v_1194 = mix(((v_1187 + v_1193) - vec3<f32>(v_1188, v_1188, v_1188)), mix(vec3<f32>(0.01600000075995922089f, 0.09000000357627868652f, 0.18999999761581420898f), vec3<f32>(0.61000001430511474609f, 0.86000001430511474609f, 0.91000002622604370117f), v_1193), vec3<f32>(0.18000000715255737305f));
        let v_1195 = min(1.0f, (round((pow(max(0.0f, dot(v_971, normalize((v_973 + normalize(WaterFsUniforms.sunDirection_waterShadowFloor.xyz))))), 940.0f) * 4.0f)) * 0.375f));
        let v_1196 = WaterFsUniforms.nordicOptions.y;
        var v_1197 : f32;
        if ((v_1196 == 1.0f)) {
          v_1197 = (v_1195 * 0.40000000596046447754f);
        } else {
          v_1197 = v_1195;
        }
        let v_1198 = select(v_1197, 0.0f, (v_1196 == 2.0f));
        v_1180 = v_1194;
        v_1181 = vec3<f32>();
        v_1182 = v_1198;
      } else {
        var v_1199 : vec3<f32>;
        var v_1200 : f32;
        if (v_218) {
          let v_1201 = normalize((v_973 + normalize(WaterFsUniforms.sunDirection_waterShadowFloor.xyz)));
          var v_1202 : vec3<f32>;
          if (v_788) {
            v_1202 = (vec3<f32>(0.09000000357627868652f, 0.10000000149011611938f, 0.08500000089406967163f) * mix(0.25f, 1.0f, v_62));
          } else {
            v_1202 = vec3<f32>(0.28000000119209289551f, 0.25f, 0.17000000178813934326f);
          }
          let v_1203 = v_1202;
          let v_1204 = pow(max(dot(v_971, v_1201), 0.0f), 96.0f);
          v_1199 = v_1203;
          v_1200 = v_1204;
        } else {
          v_1199 = vec3<f32>();
          v_1200 = 0.0f;
        }
        let v_1205 = v_1200;
        let v_1206 = v_1199;
        v_1180 = v_1142;
        v_1181 = v_1206;
        v_1182 = v_1205;
      }
      let v_1207 = v_1182;
      let v_1208 = v_1181;
      let v_1209 = v_1180;
      let v_1210 = max(v_1179, v_1207);
      var v_1211 : f32;
      switch(0u) {
        default: {
          var v_1212 : bool;
          if (!((WaterFsUniforms.terrainRect.z == 0.0f))) {
            v_1212 = (v_1210 < 0.00100000004749745131f);
          } else {
            v_1212 = true;
          }
          if (v_1212) {
            v_1211 = 1.0f;
            break;
          }
          let v_1213 = WaterFsUniforms.sunDirection_waterShadowFloor;
          let v_1214 = WaterFsUniforms.terrainRect;
          let v_1215 = v_1214.zw;
          let v_1216 = (normalize(vec2<f32>(-(v_1213.x), v_1213.z)) * v_1215);
          let v_1217 = asin(v_1213.y);
          let v_1218 = tan((v_1217 - 0.04699999839067459106f));
          let v_1219 = tan((v_1217 + 0.04699999839067459106f));
          var v_1220 : f32;
          var v_1221 : f32;
          var v_1222 : bool;
          {
            var v_1223 : f32;
            v_1223 = v_1218;
            var v_1224 : f32;
            v_1224 = 32.0f;
            var v_1225 : i32;
            v_1225 = 0i;
            loop {
              var v_1226 : f32;
              var v_1227 : f32;
              let v_1228 = v_1225;
              let v_1229 = v_1224;
              let v_1230 = v_1223;
              if ((v_1228 < 48i)) {
                let v_1231 = v_3.y;
                if (((v_1229 * v_1230) > (655.3499755859375f - v_1231))) {
                  v_1220 = 0.0f;
                  v_1221 = v_1230;
                  v_1222 = false;
                  break;
                }
                let v_1232 = (((vec2<f32>(-(v_1107), v_1108) - v_1214.xy) * v_1215) + (v_1216 * v_1229));
                var v_1233 : bool;
                if (!(any((v_1232 < vec2<f32>())))) {
                  v_1233 = any((v_1232 > vec2<f32>(1.0f)));
                } else {
                  v_1233 = true;
                }
                if (v_1233) {
                  v_1220 = 0.0f;
                  v_1221 = v_1230;
                  v_1222 = false;
                  break;
                }
                let v_1234 = dot(textureSampleLevel(terrainHeights, terrainSmp, v_1232, 0.0f).xy, vec2<f32>(652.79998779296875f, 2.54999995231628417969f));
                var v_1235 : f32;
                if ((v_1234 > 0.0f)) {
                  let v_1236 = max(v_1230, ((v_1234 - v_1231) / v_1229));
                  if ((v_1236 >= v_1219)) {
                    v_1220 = 0.0f;
                    v_1221 = v_1236;
                    v_1222 = true;
                    break;
                  }
                  v_1235 = v_1236;
                } else {
                  v_1235 = v_1230;
                }
                let v_1237 = v_1235;
                let v_1238 = (v_1229 + max(32.0f, (v_1229 * 0.10999999940395355225f)));
                v_1226 = v_1237;
                v_1227 = v_1238;
                continue;
              } else {
                v_1220 = 0.0f;
                v_1221 = v_1230;
                v_1222 = false;
                break;
              }

              continuing {
                let v_1239 = v_1227;
                v_1223 = v_1226;
                v_1224 = v_1239;
                v_1225 = (v_1228 + 1i);
              }
            }
          }
          let v_1240 = v_1222;
          let v_1241 = v_1221;
          let v_1242 = v_1220;
          if (v_1240) {
            v_1211 = v_1242;
            break;
          }
          v_1211 = (1.0f - smoothstep(v_1218, v_1219, v_1241));
        }
      }
      let v_1243 = v_1211;
      let v_1244 = (WaterFsUniforms.highlightTint_windowLight.xyz * (v_1207 * v_1243));
      var v_1245 : vec3<f32>;
      if (v_881) {
        v_1245 = (mix(v_1209, vec3<f32>(0.94999998807907104492f, 0.99000000953674316406f, 1.0f), v_1244) + ((vec3<f32>(0.11999999731779098511f, 0.21999999880790710449f, 0.18000000715255737305f) * clamp(v_787.x, 0.0f, 1.0f)) * v_43));
      } else {
        v_1245 = (v_1209 + (v_1208 * v_1244));
      }
      let v_1246 = v_1245;
      var v_1247 : bool;
      if (!((WaterFsUniforms.detailPhase_wakeAmp_surfScale.z > 0.0f))) {
        v_1247 = (WaterFsUniforms.flagsD.y > 0i);
      } else {
        v_1247 = true;
      }
      var v_1248 : bool;
      if (!(v_1247)) {
        v_1248 = (WaterFsUniforms.vesselMotion.y > 0.0f);
      } else {
        v_1248 = true;
      }
      var v_1249 : bool;
      if (!(v_1248)) {
        v_1249 = (WaterFsUniforms.stormArea.w > 0.0f);
      } else {
        v_1249 = true;
      }
      var v_1250 : bool;
      if (!(v_1249)) {
        v_1250 = (v_213 > 0.0f);
      } else {
        v_1250 = true;
      }
      var v_1251 : vec3<f32>;
      if (v_1250) {
        let v_1252 = ((v_787.x - v_202) - v_208);
        var v_1253 : f32;
        if ((WaterFsUniforms.flagsD.x != 0i)) {
          v_1253 = (clamp(v_784, 0.0f, 1.0f) * clamp((v_1252 * 3.33333325386047363281f), 0.0f, 1.0f));
        } else {
          v_1253 = clamp((v_1252 * 2.63157892227172851562f), 0.0f, 1.0f);
        }
        let v_1254 = (v_1253 * 0.64999997615814208984f);
        let v_1255 = ((6.28318548202514648438f / max(WaterFsUniforms.vesselShape.y, 0.00100000004749745131f)) * v_202);
        let v_1256 = length(vec3<f32>(v_1255, v_205, v_206));
        let v_1257 = max(v_1254, (0.37999999523162841797f * (smoothstep(0.89999997615814208984f, 0.99000000953674316406f, (v_1255 / max(v_1256, 0.00009999999747378752f))) * smoothstep(0.11999999731779098511f, 0.5f, v_1256))));
        let v_1258 = (0.41999998688697814941f * v_208);
        let v_1259 = length(vec3<f32>(v_1258, v_210, v_211));
        let v_1260 = max(v_1257, (0.28000000119209289551f * (smoothstep(0.89999997615814208984f, 0.99000000953674316406f, (v_1258 / max(v_1259, 0.00009999999747378752f))) * smoothstep(0.11999999731779098511f, 0.5f, v_1259))));
        let v_1261 = (0.40000000596046447754f * v_213);
        let v_1262 = length(vec3<f32>(v_1261, v_215, v_216));
        let v_1263 = max(v_1260, (0.80000001192092895508f * (smoothstep(0.89999997615814208984f, 0.99000000953674316406f, (v_1261 / max(v_1262, 0.00009999999747378752f))) * smoothstep(0.11999999731779098511f, 0.5f, v_1262))));
        let v_1264 = (v_9 - WaterFsUniforms.stormArea.xy);
        let v_1265 = max(v_180, 1.0f);
        let v_1266 = (v_1264 / vec2<f32>(v_1265, v_1265));
        let v_1267 = max(0.0f, (1.0f - dot(v_1266, v_1266)));
        var v_1268 : vec3<f32>;
        if ((WaterFsUniforms.stormArea.w > 0.0f)) {
          v_1268 = (v_1246 * (1.0f - (0.31999999284744262695f * (v_1267 * v_1267))));
        } else {
          v_1268 = v_1246;
        }
        v_1251 = mix(v_1268, (vec3<f32>(0.64999997615814208984f, 0.77999997138977050781f, 0.80000001192092895508f) * v_43), vec3<f32>(v_1263, v_1263, v_1263));
      } else {
        v_1251 = v_1246;
      }
      let v_1269 = v_1251;
      var v_1270 : vec3<f32>;
      if (v_36) {
        let v_1271 = smoothstep(0.34999999403953552246f, 0.85000002384185791016f, v_871);
        v_1270 = mix(vec3<f32>(0.68000000715255737305f, 0.81999999284744262695f, 0.85000002384185791016f), vec3<f32>(0.89999997615814208984f, 0.98000001907348632812f, 1.0f), vec3<f32>(v_1271, v_1271, v_1271));
      } else {
        v_1270 = vec3<f32>(0.64999997615814208984f, 0.77999997138977050781f, 0.80000001192092895508f);
      }
      let v_1272 = v_1270;
      var v_1273 : f32;
      if (v_36) {
        v_1273 = mix(0.55000001192092895508f, 0.81999999284744262695f, v_871);
      } else {
        v_1273 = 0.55000001192092895508f;
      }
      let v_1274 = (v_1273 * v_871);
      let v_1275 = mix(v_1269, (v_1272 * v_43), vec3<f32>(v_1274, v_1274, v_1274));
      var v_1276 : vec3<f32>;
      if (v_36) {
        v_1276 = mix(v_1275, (vec3<f32>(0.89999997615814208984f, 0.98000001907348632812f, 1.0f) * v_43), vec3<f32>(v_785, v_785, v_785));
      } else {
        v_1276 = v_1275;
      }
      let v_1277 = v_1276;
      var v_1278 : vec3<f32>;
      switch(0u) {
        default: {
          var v_1279 : f32;
          switch(0u) {
            default: {
              if ((WaterFsUniforms.flagsB.w == 0i)) {
                v_1279 = -1.0f;
                break;
              }
              let v_1280 = textureSampleLevel(sceneDepth, sceneDepthSmp, (v_1.xy * WaterFsUniforms.sceneDepthParams.zw), 0.0f).x;
              if ((v_1280 >= 1.0f)) {
                v_1279 = -1.0f;
                break;
              }
              let v_1281 = WaterFsUniforms.sceneDepthParams.x;
              let v_1282 = WaterFsUniforms.sceneDepthParams.y;
              let v_1283 = (v_1281 * v_1282);
              let v_1284 = (v_1282 - v_1281);
              let v_1285 = ((v_1283 / max((v_1282 - (v_1280 * v_1284)), 0.00000099999999747524f)) - (v_1283 / max((v_1282 - (v_1.z * v_1284)), 0.00000099999999747524f)));
              v_1279 = select(v_1285, -1.0f, (v_1285 < 0.0f));
            }
          }
          let v_1286 = v_1279;
          if ((v_1286 < 0.0f)) {
            v_1278 = v_1277;
            break;
          }
          let v_1287 = length(v_972);
          let v_1288 = ((1.0f - smoothstep(0.20000000298023223877f, (2.0f + (0.01499999966472387314f * v_1287)), v_1286)) * (1.0f - smoothstep(250.0f, 400.0f, v_1287)));
          let v_1289 = (v_1288 * smoothstep(0.25f, 0.69999998807907104492f, (0.5f + (0.5f * sin(((((v_1107 * 1.89999997615814208984f) + (v_1108 * 1.29999995231628417969f)) + (1.5f * sin(((v_1108 * 0.69999998807907104492f) - (v_1107 * 0.40000000596046447754f))))) + WaterFsUniforms.detailPhase_wakeAmp_surfScale.x))))));
          var v_1290 : f32;
          var v_1291 : f32;
          if ((WaterFsUniforms.wakeOffset_presScale_histGain.z > 1.0f)) {
            let v_1292 = (floor(((v_1288 * 3.0f) + 0.5f)) * 0.3333333432674407959f);
            v_1290 = (floor(((v_1289 * 3.0f) + 0.5f)) * 0.3333333432674407959f);
            v_1291 = v_1292;
          } else {
            v_1290 = v_1289;
            v_1291 = v_1288;
          }
          let v_1293 = v_1291;
          let v_1294 = (0.55000001192092895508f * v_1290);
          v_1278 = mix((v_1277 * (1.0f + (0.10000000149011611938f * v_1293))), (vec3<f32>(0.69999998807907104492f, 0.81999999284744262695f, 0.83999997377395629883f) * v_43), vec3<f32>(v_1294, v_1294, v_1294));
        }
      }
      let v_1295 = v_1278;
      var v_1296 : vec2<f32>;
      switch(0u) {
        default: {
          var v_1297 : bool;
          if ((v_55 != 0i)) {
            v_1297 = (WaterFsUniforms.shoreFoam_gustOffset.x <= 0.0f);
          } else {
            v_1297 = true;
          }
          var v_1298 : bool;
          if (!(v_1297)) {
            v_1298 = (v_57 <= 0.0f);
          } else {
            v_1298 = true;
          }
          if (v_1298) {
            v_1296 = vec2<f32>();
            break;
          }
          let v_1299 = max((v_56.x - WaterFsUniforms.shoreFoam_gustOffset.y), 0.0f);
          let v_1300 = (1.0f - smoothstep(0.30000001192092895508f, 1.60000002384185791016f, v_1299));
          let v_1301 = (v_9 * 0.44999998807907104492f);
          let v_1302 = floor(v_1301);
          let v_1303 = fract(v_1301);
          let v_1304 = ((v_1303 * v_1303) * (vec2<f32>(3.0f) - (v_1303 * 2.0f)));
          let v_1305 = v_1304.x;
          let v_1306 = (0.64999997615814208984f * mix(mix(fract((sin(dot(v_1302, vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_1302 + vec2<f32>(1.0f, 0.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_1305), mix(fract((sin(dot((v_1302 + vec2<f32>(0.0f, 1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_1302 + vec2<f32>(1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_1305), v_1304.y));
          let v_1307 = ((v_9 * 1.29999995231628417969f) + vec2<f32>(17.0f));
          let v_1308 = floor(v_1307);
          let v_1309 = fract(v_1307);
          let v_1310 = ((v_1309 * v_1309) * (vec2<f32>(3.0f) - (v_1309 * 2.0f)));
          let v_1311 = v_1310.x;
          let v_1312 = (v_1306 + (0.34999999403953552246f * mix(mix(fract((sin(dot(v_1308, vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_1308 + vec2<f32>(1.0f, 0.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_1311), mix(fract((sin(dot((v_1308 + vec2<f32>(0.0f, 1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_1308 + vec2<f32>(1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_1311), v_1310.y)));
          v_1296 = ((vec2<f32>(v_1300, (((1.0f - smoothstep(0.05000000074505805969f, 0.40000000596046447754f, v_1299)) * smoothstep(0.44999998807907104492f, 0.69999998807907104492f, v_1312)) * (1.0f - smoothstep(150.0f, 350.0f, length(v_972))))) * v_57) * WaterFsUniforms.shoreFoam_gustOffset.x);
        }
      }
      let v_1313 = v_1296;
      let v_1314 = (0.40000000596046447754f * v_1313.y);
      let v_1315 = (v_1179 * v_1243);
      let v_1316 = mix(mix((v_1295 * (1.0f - (0.11999999731779098511f * v_1313.x))), (vec3<f32>(0.66000002622604370117f, 0.80000001192092895508f, 0.81999999284744262695f) * v_43), vec3<f32>(v_1314, v_1314, v_1314)), v_1143, vec3<f32>(v_1315, v_1315, v_1315));
      var v_1317 : vec4<f32>;
      switch(0u) {
        default: {
          let v_1318 = smoothstep(0.5f, 1.0f, v_1022);
          if ((v_1318 <= 0.0f)) {
            v_1317 = vec4<f32>();
            break;
          }
          var v_1319 : f32;
          var v_1320 : vec3<f32>;
          {
            var v_1321 : vec3<f32>;
            v_1321 = vec3<f32>();
            var v_1322 : f32;
            v_1322 = 0.0f;
            var v_1323 : i32;
            v_1323 = -4i;
            loop {
              var v_1324 : vec3<f32>;
              var v_1325 : f32;
              let v_1326 = v_1323;
              let v_1327 = v_1322;
              let v_1328 = v_1321;
              if ((v_1326 <= 10i)) {
                let v_1329 = f32(v_1326);
                let v_1330 = (v_1132.y - ((v_1329 * 2.0f) * WaterFsUniforms.objectLives_reflTexel.w));
                var v_1331 : bool;
                if (!((v_1330 < 0.0f))) {
                  v_1331 = (v_1330 > 1.0f);
                } else {
                  v_1331 = true;
                }
                if (v_1331) {
                  v_1324 = v_1328;
                  v_1325 = v_1327;
                  continue;
                }
                let v_1332 = textureSampleLevel(reflectionTexture, reflectionSmp, vec2<f32>(v_1132.x, v_1330), 0.0f);
                let v_1333 = ((smoothstep(0.20000000298023223877f, 0.36000001430511474609f, (v_1332.x - v_1332.z)) * smoothstep(0.51999998092651367188f, 0.69999998807907104492f, v_1332.y)) * (1.0f - (abs(v_1329) / select(12.0f, 6.0f, (v_1326 < 0i)))));
                let v_1334 = (v_1333 > v_1327);
                let v_1335 = select(v_1328, v_1332.xyz, vec3<bool>(v_1334, v_1334, v_1334));
                let v_1336 = select(v_1327, v_1333, v_1334);
                v_1324 = v_1335;
                v_1325 = v_1336;
                continue;
              } else {
                v_1319 = v_1327;
                v_1320 = v_1328;
                break;
              }

              continuing {
                let v_1337 = v_1325;
                v_1321 = v_1324;
                v_1322 = v_1337;
                v_1323 = (v_1326 + 1i);
              }
            }
          }
          let v_1338 = v_1320;
          v_1317 = vec4<f32>(v_1338.x, v_1338.y, v_1338.z, ((floor((((v_1319 * (mix(0.25f, 1.0f, step(-0.34999999403953552246f, (sin((((v_59 * 1.89999997615814208984f) + (1.39999997615814208984f * sin((v_60 * 0.55000001192092895508f)))) + WaterFsUniforms.detailPhase_wakeAmp_surfScale.x)) + (0.60000002384185791016f * sin((((v_60 * 2.70000004768371582031f) - (v_59 * 0.80000001192092895508f)) + WaterFsUniforms.detailPhase_wakeAmp_surfScale.y)))))) * mix(1.0f, 0.75f, v_62))) * 3.0f) + 0.30000001192092895508f)) * 0.3333333432674407959f) * v_1318));
        }
      }
      let v_1339 = v_1317;
      let v_1340 = (v_1339.w * v_1131);
      let v_1341 = mix(v_1316, v_1339.xyz, vec3<f32>(v_1340, v_1340, v_1340));
      var v_1342 : f32;
      switch(0u) {
        default: {
          if ((WaterFsUniforms.flagsB.x == 0i)) {
            v_1342 = 1.0f;
            break;
          }
          let v_1343 = WaterFsUniforms.sunDirection_waterShadowFloor.w;
          var v_1344 : f32;
          switch(0u) {
            default: {
              let v_1345 = (v_1102 * transpose(WaterFsUniforms.lightViewProjection));
              let v_1346 = v_1345.w;
              let v_1347 = (v_1345.xyz / vec3<f32>(v_1346, v_1346, v_1346));
              let v_1348 = v_1347.x;
              let v_1349 = ((v_1348 * 0.5f) + 0.5f);
              let v_1350 = v_1347.y;
              let v_1351 = (0.5f - (v_1350 * 0.5f));
              let v_1352 = v_1347.z;
              let v_1353 = max(abs(v_1348), abs(v_1350));
              var v_1354 : bool;
              if ((v_1349 > 0.0f)) {
                v_1354 = (v_1349 < 1.0f);
              } else {
                v_1354 = false;
              }
              var v_1355 : bool;
              if (v_1354) {
                v_1355 = (v_1351 > 0.0f);
              } else {
                v_1355 = false;
              }
              var v_1356 : bool;
              if (v_1355) {
                v_1356 = (v_1351 < 1.0f);
              } else {
                v_1356 = false;
              }
              var v_1357 : bool;
              if (v_1356) {
                v_1357 = (v_1352 > 0.0f);
              } else {
                v_1357 = false;
              }
              var v_1358 : bool;
              if (v_1357) {
                v_1358 = (v_1352 < 1.0f);
              } else {
                v_1358 = false;
              }
              var v_1359 : f32;
              if (v_1358) {
                v_1359 = select(1.0f, 0.0f, ((v_1352 - 0.00018000000272877514f) > textureSampleLevel(shadowMap, shadowSmp, vec2<f32>(v_1349, v_1351), 0.0f).x));
              } else {
                v_1359 = 1.0f;
              }
              let v_1360 = v_1359;
              if ((WaterFsUniforms.flagsB.y == 0i)) {
                v_1344 = v_1360;
                break;
              }
              let v_1361 = (1.0f - smoothstep(0.69999998807907104492f, 0.94999998807907104492f, v_1353));
              if ((v_1361 >= 1.0f)) {
                v_1344 = v_1360;
                break;
              }
              let v_1362 = (v_1102 * transpose(WaterFsUniforms.farLightViewProjection));
              let v_1363 = v_1362.w;
              let v_1364 = (v_1362.xyz / vec3<f32>(v_1363, v_1363, v_1363));
              let v_1365 = v_1364.x;
              let v_1366 = ((v_1365 * 0.5f) + 0.5f);
              let v_1367 = v_1364.y;
              let v_1368 = (0.5f - (v_1367 * 0.5f));
              let v_1369 = v_1364.z;
              var v_1370 : bool;
              if ((v_1366 > 0.0f)) {
                v_1370 = (v_1366 < 1.0f);
              } else {
                v_1370 = false;
              }
              var v_1371 : bool;
              if (v_1370) {
                v_1371 = (v_1368 > 0.0f);
              } else {
                v_1371 = false;
              }
              var v_1372 : bool;
              if (v_1371) {
                v_1372 = (v_1368 < 1.0f);
              } else {
                v_1372 = false;
              }
              var v_1373 : bool;
              if (v_1372) {
                v_1373 = (v_1369 > 0.0f);
              } else {
                v_1373 = false;
              }
              var v_1374 : bool;
              if (v_1373) {
                v_1374 = (v_1369 < 1.0f);
              } else {
                v_1374 = false;
              }
              var v_1375 : f32;
              if (v_1374) {
                v_1375 = mix(select(1.0f, 0.0f, ((v_1369 - 0.00011454545165179297f) > textureSampleLevel(farShadowMap, farShadowSmp, vec2<f32>(v_1366, v_1368), 0.0f).x)), 1.0f, smoothstep(0.80000001192092895508f, 0.98000001907348632812f, max(abs(v_1365), abs(v_1367))));
              } else {
                v_1375 = 1.0f;
              }
              v_1344 = mix(v_1375, v_1360, v_1361);
            }
          }
          v_1342 = mix(v_1343, 1.0f, v_1344);
        }
      }
      let v_1376 = ((v_1341 * v_1342) + v_1023);
      v_8 = vec4<f32>(v_1376.x, v_1376.y, v_1376.z, 1.0f);
    }
  }
  v = v_8;
}

@fragment
fn main(@builtin(position) v_1377 : vec4<f32>, @location(1u) v_1378 : vec4<f32>, @location(2u) v_1379 : vec3<f32>, @location(3u) v_1380 : vec3<f32>) -> @location(0u) vec4<f32> {
  main_inner(v_1377, v_1378, v_1379, v_1380);
  return v;
}
