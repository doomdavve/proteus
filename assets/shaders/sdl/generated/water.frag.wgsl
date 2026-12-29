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
              let v_389 = ((smoothstep(0.60000002384185791016f, 1.70000004768371582031f, v_342.x) * v_387) * v_388);
              if (v_115) {
                v_345 = v_389;
                break;
              }
              var v_390 : vec2<f32>;
              if (v_16) {
                let v_391 = clamp(((v_9 - WaterFsUniforms.coastRect.xy) * v_15), vec2<f32>(), vec2<f32>(46.99900054931640625f));
                let v_392 = vec2<u32>(v_391);
                let v_393 = fract(v_391);
                let v_394 = ((v_392.y * 48u) + v_392.x);
                let v_395 = (vec2<f32>(0.0f, f32((((WaterFsUniforms.coastNodes[(v_394 / 8u)][((v_394 / 2u) % 4u)] >> ((16u * (v_394 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                let v_396 = (v_392 + vec2<u32>(1u, 0u));
                let v_397 = ((v_396.y * 48u) + v_396.x);
                let v_398 = (vec2<f32>(0.0f, f32((((WaterFsUniforms.coastNodes[(v_397 / 8u)][((v_397 / 2u) % 4u)] >> ((16u * (v_397 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                let v_399 = (v_392 + vec2<u32>(0u, 1u));
                let v_400 = ((v_399.y * 48u) + v_399.x);
                let v_401 = (vec2<f32>(0.0f, f32((((WaterFsUniforms.coastNodes[(v_400 / 8u)][((v_400 / 2u) % 4u)] >> ((16u * (v_400 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                let v_402 = (v_392 + vec2<u32>(1u));
                let v_403 = ((v_402.y * 48u) + v_402.x);
                let v_404 = (vec2<f32>(0.0f, f32((((WaterFsUniforms.coastNodes[(v_403 / 8u)][((v_403 / 2u) % 4u)] >> ((16u * (v_403 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                let v_405 = v_393.x;
                let v_406 = vec2<f32>(v_405, v_405);
                let v_407 = v_393.y;
                v_390 = mix(mix(v_395, v_398, v_406), mix(v_401, v_404, v_406), vec2<f32>(v_407, v_407));
              } else {
                v_390 = vec2<f32>(1.0f, 0.0f);
              }
              if ((v_390.y <= 0.25f)) {
                v_345 = v_389;
                break;
              }
              var v_408 : f32;
              switch(0u) {
                default: {
                  if (v_115) {
                    v_408 = 1.0f;
                    break;
                  }
                  var v_409 : vec2<f32>;
                  if (v_16) {
                    let v_410 = clamp(((v_9 - WaterFsUniforms.coastRect.xy) * v_15), vec2<f32>(), vec2<f32>(46.99900054931640625f));
                    let v_411 = vec2<u32>(v_410);
                    let v_412 = fract(v_410);
                    let v_413 = ((v_411.y * 48u) + v_411.x);
                    let v_414 = (vec2<f32>(f32(((WaterFsUniforms.coastNodes[(v_413 / 8u)][((v_413 / 2u) % 4u)] >> ((16u * (v_413 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                    let v_415 = (v_411 + vec2<u32>(1u, 0u));
                    let v_416 = ((v_415.y * 48u) + v_415.x);
                    let v_417 = (vec2<f32>(f32(((WaterFsUniforms.coastNodes[(v_416 / 8u)][((v_416 / 2u) % 4u)] >> ((16u * (v_416 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                    let v_418 = (v_411 + vec2<u32>(0u, 1u));
                    let v_419 = ((v_418.y * 48u) + v_418.x);
                    let v_420 = (vec2<f32>(f32(((WaterFsUniforms.coastNodes[(v_419 / 8u)][((v_419 / 2u) % 4u)] >> ((16u * (v_419 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                    let v_421 = (v_411 + vec2<u32>(1u));
                    let v_422 = ((v_421.y * 48u) + v_421.x);
                    let v_423 = (vec2<f32>(f32(((WaterFsUniforms.coastNodes[(v_422 / 8u)][((v_422 / 2u) % 4u)] >> ((16u * (v_422 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                    let v_424 = v_412.x;
                    let v_425 = vec2<f32>(v_424, v_424);
                    let v_426 = v_412.y;
                    v_409 = mix(mix(v_414, v_417, v_425), mix(v_420, v_423, v_425), vec2<f32>(v_426, v_426));
                  } else {
                    v_409 = vec2<f32>(1.0f, 0.0f);
                  }
                  let v_427 = v_409;
                  var v_428 : vec2<f32>;
                  if (v_16) {
                    let v_429 = clamp((((v_9 - (v_347 * 18.0f)) - WaterFsUniforms.coastRect.xy) * v_15), vec2<f32>(), vec2<f32>(46.99900054931640625f));
                    let v_430 = vec2<u32>(v_429);
                    let v_431 = fract(v_429);
                    let v_432 = ((v_430.y * 48u) + v_430.x);
                    let v_433 = (vec2<f32>(f32(((WaterFsUniforms.coastNodes[(v_432 / 8u)][((v_432 / 2u) % 4u)] >> ((16u * (v_432 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                    let v_434 = (v_430 + vec2<u32>(1u, 0u));
                    let v_435 = ((v_434.y * 48u) + v_434.x);
                    let v_436 = (vec2<f32>(f32(((WaterFsUniforms.coastNodes[(v_435 / 8u)][((v_435 / 2u) % 4u)] >> ((16u * (v_435 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                    let v_437 = (v_430 + vec2<u32>(0u, 1u));
                    let v_438 = ((v_437.y * 48u) + v_437.x);
                    let v_439 = (vec2<f32>(f32(((WaterFsUniforms.coastNodes[(v_438 / 8u)][((v_438 / 2u) % 4u)] >> ((16u * (v_438 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                    let v_440 = (v_430 + vec2<u32>(1u));
                    let v_441 = ((v_440.y * 48u) + v_440.x);
                    let v_442 = (vec2<f32>(f32(((WaterFsUniforms.coastNodes[(v_441 / 8u)][((v_441 / 2u) % 4u)] >> ((16u * (v_441 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                    let v_443 = v_431.x;
                    let v_444 = vec2<f32>(v_443, v_443);
                    let v_445 = v_431.y;
                    v_428 = mix(mix(v_433, v_436, v_444), mix(v_439, v_442, v_444), vec2<f32>(v_445, v_445));
                  } else {
                    v_428 = vec2<f32>(1.0f, 0.0f);
                  }
                  let v_446 = v_428;
                  var v_447 : vec2<f32>;
                  if (v_16) {
                    let v_448 = clamp((((v_9 - (v_347 * 30.0f)) - WaterFsUniforms.coastRect.xy) * v_15), vec2<f32>(), vec2<f32>(46.99900054931640625f));
                    let v_449 = vec2<u32>(v_448);
                    let v_450 = fract(v_448);
                    let v_451 = ((v_449.y * 48u) + v_449.x);
                    let v_452 = (vec2<f32>(f32(((WaterFsUniforms.coastNodes[(v_451 / 8u)][((v_451 / 2u) % 4u)] >> ((16u * (v_451 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                    let v_453 = (v_449 + vec2<u32>(1u, 0u));
                    let v_454 = ((v_453.y * 48u) + v_453.x);
                    let v_455 = (vec2<f32>(f32(((WaterFsUniforms.coastNodes[(v_454 / 8u)][((v_454 / 2u) % 4u)] >> ((16u * (v_454 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                    let v_456 = (v_449 + vec2<u32>(0u, 1u));
                    let v_457 = ((v_456.y * 48u) + v_456.x);
                    let v_458 = (vec2<f32>(f32(((WaterFsUniforms.coastNodes[(v_457 / 8u)][((v_457 / 2u) % 4u)] >> ((16u * (v_457 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                    let v_459 = (v_449 + vec2<u32>(1u));
                    let v_460 = ((v_459.y * 48u) + v_459.x);
                    let v_461 = (vec2<f32>(f32(((WaterFsUniforms.coastNodes[(v_460 / 8u)][((v_460 / 2u) % 4u)] >> ((16u * (v_460 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                    let v_462 = v_450.x;
                    let v_463 = vec2<f32>(v_462, v_462);
                    let v_464 = v_450.y;
                    v_447 = mix(mix(v_452, v_455, v_463), mix(v_458, v_461, v_463), vec2<f32>(v_464, v_464));
                  } else {
                    v_447 = vec2<f32>(1.0f, 0.0f);
                  }
                  let v_465 = v_447;
                  let v_466 = (smoothstep(0.10000000149011611938f, 0.41999998688697814941f, v_446.x) * smoothstep(0.34999999403953552246f, 0.80000001192092895508f, v_465.x));
                  v_408 = max(smoothstep(0.28000000119209289551f, 0.72000002861022949219f, v_427.x), v_466);
                }
              }
              let v_467 = v_408;
              if ((v_467 <= 0.00499999988824129105f)) {
                v_345 = v_389;
                break;
              }
              var v_468 : vec2<f32>;
              var v_469 : vec2<f32>;
              var v_470 : vec2<f32>;
              if (v_16) {
                let v_471 = clamp(((v_9 - WaterFsUniforms.coastRect.xy) * v_15), vec2<f32>(), vec2<f32>(46.99900054931640625f));
                let v_472 = vec2<u32>(v_471);
                let v_473 = fract(v_471);
                let v_474 = ((v_472.y * 48u) + v_472.x);
                let v_475 = (vec2<f32>(0.0f, f32((((WaterFsUniforms.coastNodes[(v_474 / 8u)][((v_474 / 2u) % 4u)] >> ((16u * (v_474 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                let v_476 = (v_472 + vec2<u32>(1u, 0u));
                let v_477 = ((v_476.y * 48u) + v_476.x);
                let v_478 = (vec2<f32>(0.0f, f32((((WaterFsUniforms.coastNodes[(v_477 / 8u)][((v_477 / 2u) % 4u)] >> ((16u * (v_477 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                let v_479 = (v_472 + vec2<u32>(0u, 1u));
                let v_480 = ((v_479.y * 48u) + v_479.x);
                let v_481 = (vec2<f32>(0.0f, f32((((WaterFsUniforms.coastNodes[(v_480 / 8u)][((v_480 / 2u) % 4u)] >> ((16u * (v_480 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                let v_482 = (v_472 + vec2<u32>(1u));
                let v_483 = ((v_482.y * 48u) + v_482.x);
                let v_484 = (vec2<f32>(0.0f, f32((((WaterFsUniforms.coastNodes[(v_483 / 8u)][((v_483 / 2u) % 4u)] >> ((16u * (v_483 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                let v_485 = v_473.x;
                let v_486 = vec2<f32>(v_485, v_485);
                let v_487 = v_473.y;
                let v_488 = vec2<f32>(v_487, v_487);
                let v_489 = mix(mix(v_475, v_478, v_486), mix(v_481, v_484, v_486), v_488);
                let v_490 = (mix((v_478 - v_475), (v_484 - v_481), v_488) * v_15);
                v_468 = (mix((v_481 - v_475), (v_484 - v_478), v_486) * v_15);
                v_469 = v_490;
                v_470 = v_489;
              } else {
                v_468 = vec2<f32>();
                v_469 = vec2<f32>();
                v_470 = vec2<f32>(1.0f, 0.0f);
              }
              let v_491 = v_470;
              let v_492 = v_469;
              let v_493 = v_468;
              let v_494 = v_491.y;
              var v_495 : vec3<f32>;
              {
                var v_496 : vec3<f32>;
                v_496 = vec3<f32>();
                var v_497 : i32;
                v_497 = 0i;
                loop {
                  var v_498 : vec3<f32>;
                  let v_499 = v_497;
                  let v_500 = v_496;
                  if ((v_499 < 10i)) {
                    let v_501 = WaterFsUniforms.waveParameters[v_499];
                    let v_502 = v_501.z;
                    if ((v_502 == 0.0f)) {
                      v_498 = v_500;
                      continue;
                    }
                    let v_503 = v_501.xy;
                    let v_504 = (dot(v_503, (v_9 + (v_347 * v_494))) - v_501.w);
                    let v_505 = sin(v_504);
                    let v_506 = (length(v_503) * v_502);
                    let v_507 = (v_503 * ((v_502 * cos(v_504)) * (1.0f + ((2.0f * v_506) * v_505))));
                    v_498 = (v_500 + vec3<f32>((v_502 * (v_505 + (v_506 * ((v_505 * v_505) - 0.5f)))), v_507.x, v_507.y));
                    continue;
                  } else {
                    v_495 = v_500;
                    break;
                  }

                  continuing {
                    v_496 = v_498;
                    v_497 = (v_499 + 1i);
                  }
                }
              }
              let v_508 = v_495;
              let v_509 = v_508.yz;
              let v_510 = dot(((v_509 + (vec2<f32>(v_492.y, v_493.y) * dot(v_509, v_347)))).xy, v_347);
              let v_511 = (v_353 * vec2<f32>(0.85000002384185791016f, 0.41999998688697814941f));
              let v_512 = floor(v_511);
              let v_513 = fract(v_511);
              let v_514 = ((v_513 * v_513) * (vec2<f32>(3.0f) - (v_513 * 2.0f)));
              let v_515 = v_514.x;
              let v_516 = mix(mix(fract((sin(dot(v_512, vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_512 + vec2<f32>(1.0f, 0.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_515), mix(fract((sin(dot((v_512 + vec2<f32>(0.0f, 1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_512 + vec2<f32>(1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_515), v_514.y);
              let v_517 = (v_353 * vec2<f32>(3.59999990463256835938f, 2.20000004768371582031f));
              let v_518 = floor(v_517);
              let v_519 = fract(v_517);
              let v_520 = ((v_519 * v_519) * (vec2<f32>(3.0f) - (v_519 * 2.0f)));
              let v_521 = v_520.x;
              let v_522 = mix(mix(fract((sin(dot(v_518, vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_518 + vec2<f32>(1.0f, 0.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_521), mix(fract((sin(dot((v_518 + vec2<f32>(0.0f, 1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_518 + vec2<f32>(1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_521), v_520.y);
              var v_523 : f32;
              var v_524 : f32;
              if (v_367) {
                let v_525 = clamp(((v_346 - v_349) / v_366), 0.0f, 1.0f);
                let v_526 = cos(v_350);
                let v_527 = sin(v_350);
                let v_528 = vec2<f32>(dot(v_9, vec2<f32>(v_526, v_527)), dot(v_9, vec2<f32>(-(v_527), v_526)));
                let v_529 = (v_528 * vec2<f32>(0.85000002384185791016f, 0.41999998688697814941f));
                let v_530 = floor(v_529);
                let v_531 = fract(v_529);
                let v_532 = ((v_531 * v_531) * (vec2<f32>(3.0f) - (v_531 * 2.0f)));
                let v_533 = v_532.x;
                let v_534 = mix(v_516, mix(mix(fract((sin(dot(v_530, vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_530 + vec2<f32>(1.0f, 0.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_533), mix(fract((sin(dot((v_530 + vec2<f32>(0.0f, 1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_530 + vec2<f32>(1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_533), v_532.y), v_525);
                let v_535 = (v_528 * vec2<f32>(3.59999990463256835938f, 2.20000004768371582031f));
                let v_536 = floor(v_535);
                let v_537 = fract(v_535);
                let v_538 = ((v_537 * v_537) * (vec2<f32>(3.0f) - (v_537 * 2.0f)));
                let v_539 = v_538.x;
                v_523 = mix(v_522, mix(mix(fract((sin(dot(v_536, vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_536 + vec2<f32>(1.0f, 0.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_539), mix(fract((sin(dot((v_536 + vec2<f32>(0.0f, 1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_536 + vec2<f32>(1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_539), v_538.y), v_525);
                v_524 = v_534;
              } else {
                v_523 = v_522;
                v_524 = v_516;
              }
              let v_540 = v_524;
              let v_541 = smoothstep(0.23999999463558197021f, 0.74000000953674316406f, ((0.55000001192092895508f * v_540) + (0.44999998807907104492f * v_523)));
              let v_542 = (smoothstep(0.34999999403953552246f, 4.19999980926513671875f, v_494) * v_467);
              let v_543 = (v_540 - 0.5f);
              let v_544 = smoothstep(0.09000000357627868652f, 0.30000001192092895508f, ((0.15999999642372131348f * v_543) - v_510));
              let v_545 = v_508.x;
              v_345 = max(v_389, max((((v_542 * v_544) * smoothstep(0.21999999880790710449f, 1.04999995231628417969f, v_545)) * v_541), ((((smoothstep(3.79999995231628417969f, 4.94999980926513671875f, v_494) * v_467) * smoothstep(-0.28000000119209289551f, 0.55000001192092895508f, (v_545 + (0.23999999463558197021f * v_543)))) * v_541) * 0.89999997615814208984f)));
            }
          }
          v_343 = (v_345 * (1.0f - smoothstep(WaterFsUniforms.wavePatch.z, WaterFsUniforms.wavePatch.w, v_12)));
        } else {
          v_343 = 0.0f;
        }
        let v_546 = v_343;
        let v_547 = WaterFsUniforms.cameraPosition_crossingTime.w;
        var v_548 : vec3<f32>;
        switch(0u) {
          default: {
            let v_549 = (v_9 - WaterFsUniforms.wakeOffset_presScale_histGain.xy);
            let v_550 = (24.0f - v_549.x);
            let v_551 = (v_550 * 0.25f);
            let v_552 = (v_547 - v_551);
            let v_553 = WaterFsUniforms.detailPhase_wakeAmp_surfScale.z;
            var v_554 : bool;
            if (!((v_553 == 0.0f))) {
              v_554 = (v_551 <= 0.0f);
            } else {
              v_554 = true;
            }
            var v_555 : bool;
            if (!(v_554)) {
              v_555 = (v_551 >= 12.0f);
            } else {
              v_555 = true;
            }
            var v_556 : bool;
            if (!(v_555)) {
              v_556 = (v_552 <= 0.0f);
            } else {
              v_556 = true;
            }
            var v_557 : bool;
            if (!(v_556)) {
              v_557 = (v_552 >= 12.0f);
            } else {
              v_557 = true;
            }
            if (v_557) {
              v_548 = vec3<f32>();
              break;
            }
            let v_558 = (v_549.y + 8.0f);
            let v_559 = sqrt(((v_558 * v_558) + 0.25f));
            let v_560 = (v_559 - (2.40000009536743164062f * v_552));
            if ((abs(v_560) >= 5.0f)) {
              v_548 = vec3<f32>();
              break;
            }
            let v_561 = (1.0f - ((v_560 * v_560) * 0.03999999910593032837f));
            let v_562 = (1.04719758033752441406f * v_560);
            let v_563 = sin(v_562);
            let v_564 = (((v_563 * v_561) * v_561) * v_561);
            let v_565 = (v_561 * (v_561 * (((1.04719758033752441406f * cos(v_562)) * v_561) - (((v_563 * 6.0f) * v_560) * 0.03999999910593032837f))));
            let v_566 = sin((v_550 * 0.06544984877109527588f));
            let v_567 = sin((v_552 * 0.26179939508438110352f));
            let v_568 = (v_566 * v_566);
            let v_569 = (v_567 * v_567);
            let v_570 = (0.26179939508438110352f * sin((v_550 * 0.13089969754219055176f)));
            let v_571 = (v_568 * v_569);
            let v_572 = (v_571 * v_565);
            v_548 = (vec3<f32>((v_571 * v_564), (((((v_570 * v_569) - (v_568 * (0.26179939508438110352f * sin((v_552 * 0.52359879016876220703f))))) * v_564) + (v_572 * 2.40000009536743164062f)) * -0.25f), ((v_572 * v_558) / v_559)) * v_553);
          }
        }
        let v_573 = v_548;
        var v_574 : f32;
        var v_575 : vec3<f32>;
        var v_576 : i32;
        switch(0u) {
          default: {
            let v_577 = WaterFsUniforms.flagsD.x;
            if ((v_577 != 0i)) {
              var v_578 : f32;
              var v_579 : vec3<f32>;
              switch(0u) {
                default: {
                  let v_580 = textureDimensions(objectWakeData, 0i);
                  let v_581 = vec2<f32>(f32(v_580.x), f32(v_580.y));
                  if ((WaterFsUniforms.flagsD.w != 0i)) {
                    let v_582 = ((v_9 - WaterFsUniforms.stampRect.xy) * WaterFsUniforms.stampRect.z);
                    let v_583 = v_582.x;
                    let v_584 = WaterFsUniforms.stampRect.w;
                    var v_585 : bool;
                    if ((v_583 >= v_584)) {
                      v_585 = (v_582.y >= v_584);
                    } else {
                      v_585 = false;
                    }
                    var v_586 : bool;
                    if (v_585) {
                      v_586 = (v_583 <= (1.0f - v_584));
                    } else {
                      v_586 = false;
                    }
                    var v_587 : bool;
                    if (v_586) {
                      v_587 = (v_582.y <= (1.0f - v_584));
                    } else {
                      v_587 = false;
                    }
                    if (v_587) {
                      let v_588 = textureSampleLevel(stampField, stampFieldSmp, v_582, 0.0f);
                      v_578 = v_588.w;
                      v_579 = v_588.xyz;
                      break;
                    }
                    let v_589 = WaterFsUniforms.flagsE.x;
                    var v_590 : f32;
                    var v_591 : vec3<f32>;
                    {
                      var v_592 : vec3<f32>;
                      v_592 = vec3<f32>();
                      var v_593 : f32;
                      v_593 = 0.0f;
                      var v_594 : i32;
                      v_594 = 0i;
                      loop {
                        var v_595 : vec3<f32>;
                        var v_596 : f32;
                        let v_597 = v_594;
                        let v_598 = v_593;
                        let v_599 = v_592;
                        if ((v_597 < 256i)) {
                          if ((v_597 >= v_589)) {
                            v_590 = v_598;
                            v_591 = v_599;
                            break;
                          }
                          let v_600 = i32((textureSampleLevel(objectWakeData, objectWakeSmp, ((vec2<f32>(f32(v_597), 2.0f) + vec2<f32>(0.5f)) / v_581), 0.0f).x + 0.5f));
                          let v_601 = f32(v_600);
                          let v_602 = textureSampleLevel(objectWakeData, objectWakeSmp, ((vec2<f32>(v_601, 0.0f) + vec2<f32>(0.5f)) / v_581), 0.0f);
                          let v_603 = textureSampleLevel(objectWakeData, objectWakeSmp, ((vec2<f32>(v_601, 1.0f) + vec2<f32>(0.5f)) / v_581), 0.0f);
                          var v_604 : bool;
                          if ((v_600 >= WaterFsUniforms.flagsD.z)) {
                            v_604 = (WaterFsUniforms.objectLives_reflTexel.y > 0.0f);
                          } else {
                            v_604 = false;
                          }
                          var v_605 : f32;
                          if (v_604) {
                            v_605 = WaterFsUniforms.objectLives_reflTexel.y;
                          } else {
                            v_605 = WaterFsUniforms.objectLives_reflTexel.x;
                          }
                          let v_606 = v_605;
                          var v_607 : f32;
                          var v_608 : vec3<f32>;
                          switch(0u) {
                            default: {
                              let v_609 = (v_9 - v_602.xy);
                              let v_610 = v_602.zw;
                              let v_611 = dot(v_609, v_610);
                              let v_612 = v_603.x;
                              if ((abs(v_611) >= v_612)) {
                                v_607 = v_598;
                                v_608 = vec3<f32>();
                                break;
                              }
                              let v_613 = vec2<f32>(-(v_602.w), v_602.z);
                              let v_614 = dot(v_609, v_613);
                              let v_615 = sqrt(((v_614 * v_614) + 0.25f));
                              let v_616 = v_603.y;
                              let v_617 = v_603.w;
                              let v_618 = (v_616 - (v_611 * v_617));
                              let v_619 = ((v_615 - 0.89999997615814208984f) - (2.40000009536743164062f * v_618));
                              var v_620 : bool;
                              if (!((v_619 <= -7.0f))) {
                                v_620 = (v_619 >= 2.0f);
                              } else {
                                v_620 = true;
                              }
                              if (v_620) {
                                v_607 = v_598;
                                v_608 = vec3<f32>();
                                break;
                              }
                              let v_621 = (0.25f + (0.25f * step(0.0f, v_619)));
                              let v_622 = (v_619 * v_619);
                              let v_623 = max(0.0f, (1.0f - ((v_622 * v_621) * v_621)));
                              let v_624 = (v_619 + 4.5f);
                              let v_625 = max(0.0f, (1.0f - ((v_624 * v_624) * 0.15999999642372131348f)));
                              let v_626 = (((v_623 * v_623) * v_623) - (((0.28000000119209289551f * v_625) * v_625) * v_625));
                              let v_627 = clamp((v_618 * 1.53846156597137451172f), 0.0f, 1.0f);
                              let v_628 = (0.25f * v_606);
                              let v_629 = clamp(((v_618 - ((0.75f * v_606) - (v_612 * v_617))) / v_628), 0.0f, 1.0f);
                              let v_630 = ((v_627 * v_627) * (3.0f - (2.0f * v_627)));
                              let v_631 = (1.0f - ((v_629 * v_629) * (3.0f - (2.0f * v_629))));
                              let v_632 = smoothstep(0.0f, 0.30000001192092895508f, v_616);
                              let v_633 = ((v_632 * v_630) * v_631);
                              let v_634 = (1.57079637050628662109f * (v_611 / v_612));
                              let v_635 = cos(v_634);
                              let v_636 = (v_635 * v_635);
                              let v_637 = ((((v_610 * ((((-3.14159274101257324219f / v_612) * v_635) * sin(v_634)) * v_626)) + (((v_613 * (v_614 / v_615)) + (v_610 * (2.40000009536743164062f * v_617))) * (v_636 * ((((((-6.0f * v_619) * v_621) * v_621) * v_623) * v_623) + (((v_624 * 0.26879999041557312012f) * v_625) * v_625))))) * v_633) - (v_610 * (((v_617 * v_636) * v_626) * (v_632 * (((((6.0f * v_627) * (1.0f - v_627)) * 1.53846156597137451172f) * v_631) - ((((v_630 * 6.0f) * v_629) * (1.0f - v_629)) / v_628))))));
                              let v_638 = max(0.0f, (1.0f - (v_622 * 4.93827152252197265625f)));
                              let v_639 = ((0.55000001192092895508f + (0.22499999403953552246f * sin(((2.29999995231628417969f * v_611) + (3.0f * v_618))))) + (0.22499999403953552246f * sin(((5.09999990463256835938f * v_611) - (4.19999980926513671875f * v_618)))));
                              let v_640 = v_603.z;
                              v_607 = (v_598 + ((((((clamp((v_640 * 0.55555558204650878906f), 0.0f, 1.0f) * v_636) * v_633) * v_638) * v_638) * v_638) * v_639));
                              v_608 = (vec3<f32>(((v_633 * v_636) * v_626), v_637.x, v_637.y) * v_640);
                            }
                          }
                          let v_641 = v_608;
                          let v_642 = v_607;
                          v_595 = (v_599 + v_641);
                          v_596 = v_642;
                          continue;
                        } else {
                          v_590 = v_598;
                          v_591 = v_599;
                          break;
                        }

                        continuing {
                          let v_643 = v_596;
                          v_592 = v_595;
                          v_593 = v_643;
                          v_594 = (v_597 + 1i);
                        }
                      }
                    }
                    let v_644 = v_591;
                    v_578 = v_590;
                    v_579 = v_644;
                    break;
                  }
                  let v_645 = WaterFsUniforms.flagsD.y;
                  var v_646 : f32;
                  var v_647 : vec3<f32>;
                  {
                    var v_648 : vec3<f32>;
                    v_648 = vec3<f32>();
                    var v_649 : f32;
                    v_649 = 0.0f;
                    var v_650 : i32;
                    v_650 = 0i;
                    loop {
                      var v_651 : vec3<f32>;
                      var v_652 : f32;
                      let v_653 = v_650;
                      let v_654 = v_649;
                      let v_655 = v_648;
                      if ((v_653 < 256i)) {
                        if ((v_653 >= v_645)) {
                          v_646 = v_654;
                          v_647 = v_655;
                          break;
                        }
                        let v_656 = f32(v_653);
                        let v_657 = textureSampleLevel(objectWakeData, objectWakeSmp, ((vec2<f32>(v_656, 0.0f) + vec2<f32>(0.5f)) / v_581), 0.0f);
                        let v_658 = textureSampleLevel(objectWakeData, objectWakeSmp, ((vec2<f32>(v_656, 1.0f) + vec2<f32>(0.5f)) / v_581), 0.0f);
                        var v_659 : bool;
                        if ((v_653 >= WaterFsUniforms.flagsD.z)) {
                          v_659 = (WaterFsUniforms.objectLives_reflTexel.y > 0.0f);
                        } else {
                          v_659 = false;
                        }
                        var v_660 : f32;
                        if (v_659) {
                          v_660 = WaterFsUniforms.objectLives_reflTexel.y;
                        } else {
                          v_660 = WaterFsUniforms.objectLives_reflTexel.x;
                        }
                        let v_661 = v_660;
                        var v_662 : f32;
                        var v_663 : vec3<f32>;
                        switch(0u) {
                          default: {
                            let v_664 = (v_9 - v_657.xy);
                            let v_665 = v_657.zw;
                            let v_666 = dot(v_664, v_665);
                            let v_667 = v_658.x;
                            if ((abs(v_666) >= v_667)) {
                              v_662 = v_654;
                              v_663 = vec3<f32>();
                              break;
                            }
                            let v_668 = vec2<f32>(-(v_657.w), v_657.z);
                            let v_669 = dot(v_664, v_668);
                            let v_670 = sqrt(((v_669 * v_669) + 0.25f));
                            let v_671 = v_658.y;
                            let v_672 = v_658.w;
                            let v_673 = (v_671 - (v_666 * v_672));
                            let v_674 = ((v_670 - 0.89999997615814208984f) - (2.40000009536743164062f * v_673));
                            var v_675 : bool;
                            if (!((v_674 <= -7.0f))) {
                              v_675 = (v_674 >= 2.0f);
                            } else {
                              v_675 = true;
                            }
                            if (v_675) {
                              v_662 = v_654;
                              v_663 = vec3<f32>();
                              break;
                            }
                            let v_676 = (0.25f + (0.25f * step(0.0f, v_674)));
                            let v_677 = (v_674 * v_674);
                            let v_678 = max(0.0f, (1.0f - ((v_677 * v_676) * v_676)));
                            let v_679 = (v_674 + 4.5f);
                            let v_680 = max(0.0f, (1.0f - ((v_679 * v_679) * 0.15999999642372131348f)));
                            let v_681 = (((v_678 * v_678) * v_678) - (((0.28000000119209289551f * v_680) * v_680) * v_680));
                            let v_682 = clamp((v_673 * 1.53846156597137451172f), 0.0f, 1.0f);
                            let v_683 = (0.25f * v_661);
                            let v_684 = clamp(((v_673 - ((0.75f * v_661) - (v_667 * v_672))) / v_683), 0.0f, 1.0f);
                            let v_685 = ((v_682 * v_682) * (3.0f - (2.0f * v_682)));
                            let v_686 = (1.0f - ((v_684 * v_684) * (3.0f - (2.0f * v_684))));
                            let v_687 = smoothstep(0.0f, 0.30000001192092895508f, v_671);
                            let v_688 = ((v_687 * v_685) * v_686);
                            let v_689 = (1.57079637050628662109f * (v_666 / v_667));
                            let v_690 = cos(v_689);
                            let v_691 = (v_690 * v_690);
                            let v_692 = ((((v_665 * ((((-3.14159274101257324219f / v_667) * v_690) * sin(v_689)) * v_681)) + (((v_668 * (v_669 / v_670)) + (v_665 * (2.40000009536743164062f * v_672))) * (v_691 * ((((((-6.0f * v_674) * v_676) * v_676) * v_678) * v_678) + (((v_679 * 0.26879999041557312012f) * v_680) * v_680))))) * v_688) - (v_665 * (((v_672 * v_691) * v_681) * (v_687 * (((((6.0f * v_682) * (1.0f - v_682)) * 1.53846156597137451172f) * v_686) - ((((v_685 * 6.0f) * v_684) * (1.0f - v_684)) / v_683))))));
                            let v_693 = max(0.0f, (1.0f - (v_677 * 4.93827152252197265625f)));
                            let v_694 = ((0.55000001192092895508f + (0.22499999403953552246f * sin(((2.29999995231628417969f * v_666) + (3.0f * v_673))))) + (0.22499999403953552246f * sin(((5.09999990463256835938f * v_666) - (4.19999980926513671875f * v_673)))));
                            let v_695 = v_658.z;
                            v_662 = (v_654 + ((((((clamp((v_695 * 0.55555558204650878906f), 0.0f, 1.0f) * v_691) * v_688) * v_693) * v_693) * v_693) * v_694));
                            v_663 = (vec3<f32>(((v_688 * v_691) * v_681), v_692.x, v_692.y) * v_695);
                          }
                        }
                        let v_696 = v_663;
                        let v_697 = v_662;
                        v_651 = (v_655 + v_696);
                        v_652 = v_697;
                        continue;
                      } else {
                        v_646 = v_654;
                        v_647 = v_655;
                        break;
                      }

                      continuing {
                        let v_698 = v_652;
                        v_648 = v_651;
                        v_649 = v_698;
                        v_650 = (v_653 + 1i);
                      }
                    }
                  }
                  let v_699 = v_647;
                  v_578 = v_646;
                  v_579 = v_699;
                }
              }
              let v_700 = v_579;
              v_574 = v_578;
              v_575 = v_700;
              v_576 = v_577;
              break;
            }
            let v_701 = min(WaterFsUniforms.flagsD.y, 64i);
            var v_702 : f32;
            var v_703 : f32;
            var v_704 : vec2<f32>;
            var v_705 : vec2<f32>;
            {
              var v_706 : f32;
              v_706 = 0.0f;
              var v_707 : vec2<f32>;
              v_707 = vec2<f32>();
              var v_708 : vec2<f32>;
              v_708 = vec2<f32>();
              var v_709 : f32;
              v_709 = 0.0f;
              var v_710 : i32;
              v_710 = 0i;
              loop {
                var v_711 : f32;
                var v_712 : vec2<f32>;
                var v_713 : vec2<f32>;
                var v_714 : f32;
                let v_715 = v_710;
                let v_716 = v_709;
                let v_717 = v_708;
                let v_718 = v_707;
                let v_719 = v_706;
                if ((v_715 < v_701)) {
                  let v_720 = WaterFsLegacyWakes.playerWakeOrigins[v_715];
                  let v_721 = WaterFsLegacyWakes.playerWakeParameters[v_715];
                  let v_722 = (v_9 - v_720.xy);
                  let v_723 = v_720.zw;
                  let v_724 = vec2<f32>(-(v_720.w), v_720.z);
                  let v_725 = dot(v_722, v_723);
                  let v_726 = v_721.x;
                  if ((abs(v_725) >= v_726)) {
                    v_711 = v_719;
                    v_712 = v_718;
                    v_713 = v_717;
                    v_714 = v_716;
                    continue;
                  }
                  let v_727 = v_721.w;
                  let v_728 = (v_721.y - (v_725 * v_727));
                  var v_729 : bool;
                  if (!((v_728 <= 0.40000000596046447754f))) {
                    v_729 = (v_728 >= 20.0f);
                  } else {
                    v_729 = true;
                  }
                  if (v_729) {
                    v_711 = v_719;
                    v_712 = v_718;
                    v_713 = v_717;
                    v_714 = v_716;
                    continue;
                  }
                  let v_730 = dot(v_722, v_724);
                  let v_731 = sqrt(((v_730 * v_730) + 0.25f));
                  let v_732 = ((v_731 - 0.89999997615814208984f) - (1.60000002384185791016f * v_728));
                  if ((abs(v_732) >= 4.5f)) {
                    v_711 = v_719;
                    v_712 = v_718;
                    v_713 = v_717;
                    v_714 = v_716;
                    continue;
                  }
                  let v_733 = (v_726 * v_726);
                  let v_734 = (1.0f - ((v_725 * v_725) / v_733));
                  let v_735 = (1.0f - ((v_732 * v_732) * 0.04938271641731262207f));
                  let v_736 = ((v_734 * v_734) * v_734);
                  let v_737 = ((v_735 * v_735) * v_735);
                  let v_738 = (-(v_723) * v_727);
                  let v_739 = ((v_724 * (v_730 / v_731)) - (v_738 * 1.60000002384185791016f));
                  let v_740 = (v_736 * v_737);
                  let v_741 = ((v_723 * (((((-6.0f * v_725) / v_733) * v_734) * v_734) * v_737)) + (v_739 * (v_736 * (((v_732 * -0.29629629850387573242f) * v_735) * v_735))));
                  let v_742 = clamp((v_728 - 0.40000000596046447754f), 0.0f, 1.0f);
                  let v_743 = clamp(((v_728 - 14.0f) * 0.16666667163372039795f), 0.0f, 1.0f);
                  let v_744 = ((v_742 * v_742) * (3.0f - (2.0f * v_742)));
                  let v_745 = (1.0f - ((v_743 * v_743) * (3.0f - (2.0f * v_743))));
                  let v_746 = (v_744 * v_745);
                  let v_747 = (1.04719758033752441406f * (v_732 - (1.39999997615814208984f * v_728)));
                  let v_748 = sin(v_747);
                  let v_749 = v_721.z;
                  let v_750 = ((v_749 * v_746) * v_748);
                  let v_751 = (v_717 + ((v_741 * v_750) + ((((v_738 * (((((6.0f * v_742) * (1.0f - v_742)) * v_745) - ((v_744 * v_743) * (1.0f - v_743))) * v_748)) + ((v_739 - (v_738 * 1.39999997615814208984f)) * (v_746 * (1.04719758033752441406f * cos(v_747))))) * v_749) * v_740)));
                  v_711 = (v_719 + (v_740 * v_750));
                  v_712 = (v_718 + v_741);
                  v_713 = v_751;
                  v_714 = (v_716 + v_740);
                  continue;
                } else {
                  v_702 = v_716;
                  v_703 = v_719;
                  v_704 = v_718;
                  v_705 = v_717;
                  break;
                }

                continuing {
                  let v_752 = v_714;
                  let v_753 = v_713;
                  let v_754 = v_712;
                  v_706 = v_711;
                  v_707 = v_754;
                  v_708 = v_753;
                  v_709 = v_752;
                  v_710 = (v_715 + 1i);
                }
              }
            }
            let v_755 = v_705;
            let v_756 = v_704;
            let v_757 = v_703;
            let v_758 = v_702;
            let v_759 = (1.0f + (v_758 * v_758));
            let v_760 = sqrt(v_759);
            let v_761 = (v_755 - (v_756 * ((v_757 * v_758) / v_759)));
            v_574 = 0.0f;
            v_575 = (vec3<f32>(v_757, v_761.x, v_761.y) / vec3<f32>(v_760, v_760, v_760));
            v_576 = v_577;
          }
        }
        let v_762 = v_576;
        let v_763 = v_575;
        let v_764 = (v_573 + v_763);
        let v_765 = v_764.x;
        let v_766 = ((v_764.yz * v_201) + (v_203 * v_765));
        let v_767 = (v_574 * v_201);
        let v_768 = (((vec3<f32>((v_765 * v_201), v_766.x, v_766.y) + vec3<f32>(v_202, v_205, v_206)) + vec3<f32>(v_208, v_210, v_211)) + vec3<f32>(v_213, v_215, v_216));
        let v_769 = (v_342.yz + v_768.yz);
        var v_770 : vec2<f32>;
        if ((v_14 != 0i)) {
          let v_771 = WaterFsUniforms.wavePatch.w;
          let v_772 = WaterFsUniforms.wavePatch.z;
          let v_773 = (v_771 - v_772);
          let v_774 = clamp(((v_12 - v_772) / v_773), 0.0f, 1.0f);
          let v_775 = max(v_12, 0.00100000004749745131f);
          v_770 = ((v_769 * (1.0f - ((v_774 * v_774) * (3.0f - (2.0f * v_774))))) + (((v_11 * (((-6.0f * v_774) * (1.0f - v_774)) / v_773)) / vec2<f32>(v_775, v_775)) * (v_342.x + v_768.x)));
        } else {
          v_770 = v_769;
        }
        let v_776 = v_770;
        var v_777 : bool;
        if ((v_217 != 0i)) {
          v_777 = (v_762 == 0i);
        } else {
          v_777 = false;
        }
        var v_778 : vec2<f32>;
        if (v_777) {
          v_778 = (v_776 * mix(0.55000001192092895508f, 1.0f, v_62));
        } else {
          v_778 = v_776;
        }
        let v_779 = v_778;
        let v_780 = normalize(vec3<f32>(-(v_779.x), 1.0f, -(v_779.y)));
        let v_781 = (v_44 * (vec3<f32>(0.77999997138977050781f, 0.93999999761581420898f, 1.0f) * (0.94999998807907104492f + (0.34999999403953552246f * dot(v_780.xz, vec2<f32>(0.69999998807907104492f))))));
        v_219 = v_768;
        v_220 = v_780;
        v_221 = v_546;
        v_222 = v_767;
        v_223 = v_781;
      } else {
        v_219 = vec3<f32>();
        v_220 = v_45;
        v_221 = 0.0f;
        v_222 = 0.0f;
        v_223 = (v_44 * vec3<f32>(0.72000002861022949219f, 0.89999997615814208984f, 1.0f));
      }
      let v_782 = v_223;
      let v_783 = v_222;
      let v_784 = v_221;
      let v_785 = v_220;
      let v_786 = v_219;
      let v_787 = (v_217 != 0i);
      var v_788 : vec3<f32>;
      var v_789 : vec3<f32>;
      if (v_787) {
        var v_790 : vec2<f32>;
        if (v_36) {
          let v_791 = WaterFsUniforms.historyDecode.z;
          let v_792 = WaterFsUniforms.historyDecode.w;
          let v_793 = cos(v_791);
          let v_794 = sin(v_791);
          let v_795 = vec2<f32>(v_793, v_794);
          let v_796 = normalize((v_795 + (vec2<f32>(v_794, -(v_793)) * 0.15999999642372131348f)));
          let v_797 = (dot(v_795, v_9) * 1.64999997615814208984f);
          let v_798 = WaterFsUniforms.detailPhase_wakeAmp_surfScale.x;
          let v_799 = (dot(v_796, v_9) * 3.70000004768371582031f);
          let v_800 = WaterFsUniforms.detailPhase_wakeAmp_surfScale.y;
          let v_801 = (v_795 * cos((v_797 - v_798)));
          let v_802 = (1.0f - smoothstep(0.64999997615814208984f, 2.5f, (1.64999997615814208984f * v_10)));
          let v_803 = ((v_796 * cos((v_799 - v_800))) * 0.44999998807907104492f);
          let v_804 = (1.0f - smoothstep(0.64999997615814208984f, 2.5f, (3.70000004768371582031f * v_10)));
          let v_805 = ((v_801 * v_802) + (v_803 * v_804));
          let v_806 = (v_792 - v_791);
          var v_807 : vec2<f32>;
          if ((abs(v_806) > 0.00009999999747378752f)) {
            let v_808 = clamp(((WaterFsUniforms.coastRect.w - v_791) / v_806), 0.0f, 1.0f);
            let v_809 = cos(v_792);
            let v_810 = sin(v_792);
            let v_811 = vec2<f32>(v_809, v_810);
            let v_812 = normalize((v_811 + (vec2<f32>(v_810, -(v_809)) * 0.15999999642372131348f)));
            let v_813 = ((dot(v_811, v_9) * 1.64999997615814208984f) - v_798);
            let v_814 = ((dot(v_812, v_9) * 3.70000004768371582031f) - v_800);
            v_807 = mix(v_805, (((v_811 * cos(v_813)) * v_802) + (((v_812 * cos(v_814)) * 0.44999998807907104492f) * v_804)), vec2<f32>(v_808, v_808));
          } else {
            v_807 = v_805;
          }
          v_790 = v_807;
        } else {
          let v_815 = ((dot(vec2<f32>(-0.60000002384185791016f, -0.80000001192092895508f), v_9) * 1.64999997615814208984f) - WaterFsUniforms.detailPhase_wakeAmp_surfScale.x);
          let v_816 = ((dot(vec2<f32>(0.80000001192092895508f, -0.60000002384185791016f), v_9) * 3.70000004768371582031f) - WaterFsUniforms.detailPhase_wakeAmp_surfScale.y);
          v_790 = (((vec2<f32>(-0.60000002384185791016f, -0.80000001192092895508f) * cos(v_815)) * (1.0f - smoothstep(0.64999997615814208984f, 2.5f, (1.64999997615814208984f * v_10)))) + (((vec2<f32>(0.80000001192092895508f, -0.60000002384185791016f) * cos(v_816)) * 0.44999998807907104492f) * (1.0f - smoothstep(0.64999997615814208984f, 2.5f, (3.70000004768371582031f * v_10)))));
        }
        let v_817 = (v_785.xz + ((v_790 * mix(0.00400000018998980522f, 0.03500000014901161194f, v_62)) * (1.0f + (1.20000004768371582031f * v_81))));
        let v_818 = normalize(vec3<f32>(v_817.x, v_785.y, v_817.y));
        let v_819 = (v_782 * mix(vec3<f32>(0.97000002861022949219f, 1.00999999046325683594f, 1.0f), vec3<f32>(1.03999996185302734375f, 1.07000005245208740234f, 0.98000001907348632812f), vec3<f32>(v_62, v_62, v_62)));
        let v_820 = ((1.0f - smoothstep(0.80000001192092895508f, 2.0f, v_56.y)) * v_57);
        let v_821 = ((1.0f - smoothstep(0.5f, 4.0f, v_56.x)) * v_57);
        let v_822 = (0.34999999403953552246f * v_820);
        let v_823 = ((mix(v_819, ((v_819 * vec3<f32>(1.05999994277954101562f, 1.10000002384185791016f, 1.0f)) + vec3<f32>(0.01999999955296516418f, 0.02999999932944774628f, 0.00999999977648258209f)), vec3<f32>(v_822, v_822, v_822)) * (1.0f + (0.05999999865889549255f * v_821))) * (1.0f - (0.14000000059604644775f * v_81)));
        v_788 = v_818;
        v_789 = v_823;
      } else {
        v_788 = v_785;
        v_789 = v_782;
      }
      let v_824 = v_789;
      let v_825 = v_788;
      var v_826 : f32;
      var v_827 : vec2<f32>;
      var v_828 : i32;
      switch(0u) {
        default: {
          let v_829 = WaterFsUniforms.flagsE.y;
          if ((v_829 == 0i)) {
            v_826 = 0.0f;
            v_827 = vec2<f32>();
            v_828 = v_829;
            break;
          }
          let v_830 = (v_9 - WaterFsUniforms.historyRect.xy);
          let v_831 = WaterFsUniforms.historyRect.z;
          let v_832 = (v_830 * v_831);
          let v_833 = (min(v_832, (vec2<f32>(1.0f) - v_832)) * (1.0f / v_831));
          let v_834 = smoothstep(0.0f, WaterFsUniforms.historyRect.w, min(v_833.x, v_833.y));
          if ((v_834 <= 0.0f)) {
            v_826 = 0.0f;
            v_827 = vec2<f32>();
            v_828 = v_829;
            break;
          }
          let v_835 = max(f32(textureDimensions(historyField, 0i).x), 1.0f);
          let v_836 = (1.0f / v_835);
          let v_837 = textureSampleLevel(historyField, historyFieldSmp, v_832, 0.0f);
          let v_838 = vec2<f32>(v_836, 0.0f);
          let v_839 = textureSampleLevel(historyField, historyFieldSmp, (v_832 + v_838), 0.0f).y;
          let v_840 = WaterFsUniforms.historyDecode.x;
          let v_841 = WaterFsUniforms.historyDecode.y;
          let v_842 = (textureSampleLevel(historyField, historyFieldSmp, (v_832 - v_838), 0.0f).y - v_840);
          let v_843 = vec2<f32>(0.0f, v_836);
          let v_844 = (textureSampleLevel(historyField, historyFieldSmp, (v_832 + v_843), 0.0f).y - v_840);
          let v_845 = (textureSampleLevel(historyField, historyFieldSmp, (v_832 - v_843), 0.0f).y - v_840);
          var v_846 : f32;
          if (v_36) {
            let v_847 = WaterFsUniforms.historyDecode.z;
            let v_848 = WaterFsUniforms.historyDecode.w;
            let v_849 = cos(v_847);
            let v_850 = sin(v_847);
            let v_851 = dot(v_9, vec2<f32>(v_849, v_850));
            let v_852 = dot(v_9, vec2<f32>(-(v_850), v_849));
            let v_853 = (0.5f + ((0.25f * sin((((v_852 * 3.40000009536743164062f) + (1.60000002384185791016f * sin((v_851 * 0.44999998807907104492f)))) + (0.80000001192092895508f * sin(((v_851 * 1.29999995231628417969f) + (v_852 * 0.69999998807907104492f))))))) * (0.60000002384185791016f + (0.40000000596046447754f * sin(((v_851 * 0.89999997615814208984f) + (2.0f * sin((v_852 * 1.10000002384185791016f)))))))));
            let v_854 = (v_848 - v_847);
            var v_855 : f32;
            if ((abs(v_854) > 0.00009999999747378752f)) {
              let v_856 = clamp(((WaterFsUniforms.coastRect.w - v_847) / v_854), 0.0f, 1.0f);
              let v_857 = cos(v_848);
              let v_858 = sin(v_848);
              let v_859 = dot(v_9, vec2<f32>(v_857, v_858));
              let v_860 = dot(v_9, vec2<f32>(-(v_858), v_857));
              v_855 = mix(v_853, (0.5f + ((0.25f * sin((((v_860 * 3.40000009536743164062f) + (1.60000002384185791016f * sin((v_859 * 0.44999998807907104492f)))) + (0.80000001192092895508f * sin(((v_859 * 1.29999995231628417969f) + (v_860 * 0.69999998807907104492f))))))) * (0.60000002384185791016f + (0.40000000596046447754f * sin(((v_859 * 0.89999997615814208984f) + (2.0f * sin((v_860 * 1.10000002384185791016f))))))))), v_856);
            } else {
              v_855 = v_853;
            }
            v_846 = v_855;
          } else {
            let v_861 = dot(v_9, vec2<f32>(-0.60000002384185791016f, -0.80000001192092895508f));
            let v_862 = dot(v_9, vec2<f32>(0.80000001192092895508f, -0.60000002384185791016f));
            v_846 = (0.5f + ((0.25f * sin((((v_862 * 3.40000009536743164062f) + (1.60000002384185791016f * sin((v_861 * 0.44999998807907104492f)))) + (0.80000001192092895508f * sin(((v_861 * 1.29999995231628417969f) + (v_862 * 0.69999998807907104492f))))))) * (0.60000002384185791016f + (0.40000000596046447754f * sin(((v_861 * 0.89999997615814208984f) + (2.0f * sin((v_862 * 1.10000002384185791016f)))))))));
          }
          let v_863 = v_846;
          let v_864 = (v_834 * smoothstep((v_863 - 0.20000000298023223877f), (v_863 + 0.15000000596046447754f), v_837.x));
          let v_865 = (1.0f - smoothstep(0.34999999403953552246f, 0.89999997615814208984f, v_10));
          let v_866 = (2.0f / (v_835 * v_831));
          let v_867 = ((((vec2<f32>((v_841 * ((v_839 - v_840) - v_842)), (v_841 * (v_844 - v_845))) / vec2<f32>(v_866, v_866)) * WaterFsUniforms.wakeOffset_presScale_histGain.w) * v_834) * v_865);
          v_826 = v_864;
          v_827 = v_867;
          v_828 = v_829;
        }
      }
      let v_868 = v_828;
      let v_869 = v_827;
      let v_870 = v_826;
      var v_871 : f32;
      if (v_787) {
        v_871 = mix(1.25f, 0.85000002384185791016f, v_62);
      } else {
        v_871 = 1.0f;
      }
      let v_872 = (v_869 * v_871);
      var v_873 : vec3<f32>;
      var v_874 : vec3<f32>;
      if ((v_868 != 0i)) {
        let v_875 = v_825.y;
        let v_876 = normalize(vec3<f32>((v_825.x - (v_872.x * v_875)), v_875, (v_825.z - (v_872.y * v_875))));
        let v_877 = (v_824 * (1.0f + (0.34999999403953552246f * dot(v_872, vec2<f32>(0.69999998807907104492f)))));
        v_873 = v_876;
        v_874 = v_877;
      } else {
        v_873 = v_825;
        v_874 = v_824;
      }
      let v_878 = v_874;
      let v_879 = v_873;
      let v_880 = (WaterFsUniforms.flagsC.y != 0i);
      var v_881 : vec3<f32>;
      var v_882 : vec3<f32>;
      if (v_880) {
        var v_883 : vec2<f32>;
        switch(0u) {
          default: {
            let v_884 = max(f32(textureDimensions(nordicTile, 0i).x), 1.0f);
            let v_885 = vec2<f32>(v_884, v_884);
            let v_886 = (((v_9 * vec2<f32>(0.28000000119209289551f, 0.18000000715255737305f)) - WaterFsUniforms.shoreFoam_gustOffset.zw) / v_885);
            let v_887 = smoothstep(0.20000000298023223877f, 0.69999998807907104492f, textureSampleLevel(nordicTile, nordicTileSmp, v_886, 0.0f).z);
            if (v_36) {
              let v_888 = WaterFsUniforms.historyDecode.z;
              let v_889 = WaterFsUniforms.historyDecode.w;
              let v_890 = cos(v_888);
              let v_891 = sin(v_888);
              let v_892 = vec2<f32>(v_890, v_891);
              let v_893 = vec2<f32>(-(v_891), v_890);
              let v_894 = normalize((v_892 + (v_893 * 0.14000000059604644775f)));
              let v_895 = normalize((v_892 - (v_893 * 0.18000000715255737305f)));
              let v_896 = WaterFsUniforms.nordicPhase.x;
              let v_897 = vec2<f32>(v_891, -(v_890));
              let v_898 = vec2<f32>((0.63999998569488525391f * dot(v_9, v_897)), dot(v_9, v_892));
              let v_899 = vec2<f32>(0.0f, v_896);
              let v_900 = log2(max(1.0f, (v_10 * 4.0f)));
              let v_901 = (textureSampleLevel(nordicTile, nordicTileSmp, (((v_898 * 4.0f) - v_899) / v_885), v_900).xy - vec2<f32>(0.50196081399917602539f));
              let v_902 = WaterFsUniforms.nordicPhase.y;
              let v_903 = vec2<f32>(v_894.y, -(v_894.x));
              let v_904 = vec2<f32>(0.0f, v_902);
              let v_905 = ((vec2<f32>((0.63999998569488525391f * dot(v_9, v_903)), dot(v_9, v_894)) * 10.0f) - v_904);
              let v_906 = log2(max(1.0f, (v_10 * 10.0f)));
              let v_907 = (textureSampleLevel(nordicTile, nordicTileSmp, (v_905 / v_885), v_906).xy - vec2<f32>(0.50196081399917602539f));
              let v_908 = WaterFsUniforms.nordicPhase.z;
              let v_909 = vec2<f32>(v_895.y, -(v_895.x));
              let v_910 = vec2<f32>(0.0f, v_908);
              let v_911 = ((vec2<f32>((0.63999998569488525391f * dot(v_9, v_909)), dot(v_9, v_895)) * 17.0f) - v_910);
              let v_912 = log2(max(1.0f, (v_10 * 17.0f)));
              let v_913 = (textureSampleLevel(nordicTile, nordicTileSmp, (v_911 / v_885), v_912).xy - vec2<f32>(0.50196081399917602539f));
              let v_914 = vec2<f32>(0.0f, WaterFsUniforms.nordicPhase.w);
              let v_915 = log2(max(1.0f, (v_10 * 32.0f)));
              let v_916 = (textureSampleLevel(nordicTile, nordicTileSmp, (((v_898 * 32.0f) - v_914) / v_885), v_915).xy - vec2<f32>(0.50196081399917602539f));
              let v_917 = ((((v_897 * (0.63999998569488525391f * v_901.x)) + (v_892 * v_901.y)) + ((((v_903 * (0.63999998569488525391f * v_907.x)) + (v_894 * v_907.y)) + ((v_909 * (0.63999998569488525391f * v_913.x)) + (v_895 * v_913.y))) * 0.87000000476837158203f)) + (((v_897 * (0.63999998569488525391f * v_916.x)) + (v_892 * v_916.y)) * 0.55000001192092895508f));
              let v_918 = (v_889 - v_888);
              var v_919 : vec2<f32>;
              if ((abs(v_918) > 0.00009999999747378752f)) {
                let v_920 = clamp(((WaterFsUniforms.coastRect.w - v_888) / v_918), 0.0f, 1.0f);
                let v_921 = cos(v_889);
                let v_922 = sin(v_889);
                let v_923 = vec2<f32>(v_921, v_922);
                let v_924 = vec2<f32>(-(v_922), v_921);
                let v_925 = normalize((v_923 + (v_924 * 0.14000000059604644775f)));
                let v_926 = normalize((v_923 - (v_924 * 0.18000000715255737305f)));
                let v_927 = vec2<f32>(v_922, -(v_921));
                let v_928 = vec2<f32>((0.63999998569488525391f * dot(v_9, v_927)), dot(v_9, v_923));
                let v_929 = (textureSampleLevel(nordicTile, nordicTileSmp, (((v_928 * 4.0f) - v_899) / v_885), v_900).xy - vec2<f32>(0.50196081399917602539f));
                let v_930 = vec2<f32>(v_925.y, -(v_925.x));
                let v_931 = ((vec2<f32>((0.63999998569488525391f * dot(v_9, v_930)), dot(v_9, v_925)) * 10.0f) - v_904);
                let v_932 = (textureSampleLevel(nordicTile, nordicTileSmp, (v_931 / v_885), v_906).xy - vec2<f32>(0.50196081399917602539f));
                let v_933 = vec2<f32>(v_926.y, -(v_926.x));
                let v_934 = ((vec2<f32>((0.63999998569488525391f * dot(v_9, v_933)), dot(v_9, v_926)) * 17.0f) - v_910);
                let v_935 = (textureSampleLevel(nordicTile, nordicTileSmp, (v_934 / v_885), v_912).xy - vec2<f32>(0.50196081399917602539f));
                let v_936 = (textureSampleLevel(nordicTile, nordicTileSmp, (((v_928 * 32.0f) - v_914) / v_885), v_915).xy - vec2<f32>(0.50196081399917602539f));
                v_919 = mix(v_917, ((((v_927 * (0.63999998569488525391f * v_929.x)) + (v_923 * v_929.y)) + ((((v_930 * (0.63999998569488525391f * v_932.x)) + (v_925 * v_932.y)) + ((v_933 * (0.63999998569488525391f * v_935.x)) + (v_926 * v_935.y))) * 0.87000000476837158203f)) + (((v_927 * (0.63999998569488525391f * v_936.x)) + (v_923 * v_936.y)) * 0.55000001192092895508f)), vec2<f32>(v_920, v_920));
              } else {
                v_919 = v_917;
              }
              v_883 = (v_919 * (0.31999999284744262695f + (0.75999999046325683594f * v_887)));
              break;
            }
            let v_937 = WaterFsUniforms.nordicPhase.x;
            let v_938 = ((vec2<f32>((0.63999998569488525391f * dot(v_9, vec2<f32>(0.95999997854232788086f, -0.28000000119209289551f))), dot(v_9, vec2<f32>(0.28000000119209289551f, 0.95999997854232788086f))) * 4.0f) - vec2<f32>(0.0f, v_937));
            let v_939 = log2(max(1.0f, (v_10 * 4.0f)));
            let v_940 = (textureSampleLevel(nordicTile, nordicTileSmp, (v_938 / v_885), v_939).xy - vec2<f32>(0.50196081399917602539f));
            let v_941 = WaterFsUniforms.nordicPhase.y;
            let v_942 = ((vec2<f32>((0.63999998569488525391f * dot(v_9, vec2<f32>(0.57200002670288085938f, 0.81999999284744262695f))), dot(v_9, vec2<f32>(-0.81999999284744262695f, 0.57200002670288085938f))) * 10.0f) - vec2<f32>(0.0f, v_941));
            let v_943 = log2(max(1.0f, (v_10 * 10.0f)));
            let v_944 = (textureSampleLevel(nordicTile, nordicTileSmp, (v_942 / v_885), v_943).xy - vec2<f32>(0.50196081399917602539f));
            let v_945 = WaterFsUniforms.nordicPhase.z;
            let v_946 = ((vec2<f32>((0.63999998569488525391f * dot(v_9, vec2<f32>(0.70399999618530273438f, -0.70999997854232788086f))), dot(v_9, vec2<f32>(0.70999997854232788086f, 0.70399999618530273438f))) * 17.0f) - vec2<f32>(0.0f, v_945));
            let v_947 = log2(max(1.0f, (v_10 * 17.0f)));
            let v_948 = (textureSampleLevel(nordicTile, nordicTileSmp, (v_946 / v_885), v_947).xy - vec2<f32>(0.50196081399917602539f));
            let v_949 = WaterFsUniforms.nordicPhase.w;
            let v_950 = ((vec2<f32>((0.63999998569488525391f * dot(v_9, vec2<f32>(0.99800002574920654297f, -0.05999999865889549255f))), dot(v_9, vec2<f32>(0.05999999865889549255f, 0.99800002574920654297f))) * 32.0f) - vec2<f32>(0.0f, v_949));
            let v_951 = log2(max(1.0f, (v_10 * 32.0f)));
            let v_952 = (textureSampleLevel(nordicTile, nordicTileSmp, (v_950 / v_885), v_951).xy - vec2<f32>(0.50196081399917602539f));
            v_883 = (((((vec2<f32>(0.95999997854232788086f, -0.28000000119209289551f) * (0.63999998569488525391f * v_940.x)) + (vec2<f32>(0.28000000119209289551f, 0.95999997854232788086f) * v_940.y)) + ((((vec2<f32>(0.57200002670288085938f, 0.81999999284744262695f) * (0.63999998569488525391f * v_944.x)) + (vec2<f32>(-0.81999999284744262695f, 0.57200002670288085938f) * v_944.y)) + ((vec2<f32>(0.70399999618530273438f, -0.70999997854232788086f) * (0.63999998569488525391f * v_948.x)) + (vec2<f32>(0.70999997854232788086f, 0.70399999618530273438f) * v_948.y))) * 0.87000000476837158203f)) + (((vec2<f32>(0.99800002574920654297f, -0.05999999865889549255f) * (0.63999998569488525391f * v_952.x)) + (vec2<f32>(0.05999999865889549255f, 0.99800002574920654297f) * v_952.y)) * 0.55000001192092895508f)) * (0.31999999284744262695f + (0.75999999046325683594f * v_887)));
          }
        }
        let v_953 = v_883;
        let v_954 = WaterFsUniforms.nordicOptions.x;
        var v_955 : vec2<f32>;
        if ((v_954 == 1.0f)) {
          v_955 = (v_953 * 0.5f);
        } else {
          v_955 = v_953;
        }
        let v_956 = v_955;
        var v_957 : vec2<f32>;
        if ((v_954 == 2.0f)) {
          v_957 = (v_956 * 1.5f);
        } else {
          v_957 = v_956;
        }
        let v_958 = v_957;
        var v_959 : vec2<f32>;
        if (v_787) {
          v_959 = (v_958 * mix(0.44999998807907104492f, 1.0f, v_62));
        } else {
          v_959 = v_958;
        }
        let v_960 = v_959;
        let v_961 = normalize((v_879 - (vec3<f32>(v_960.x, 0.0f, v_960.y) * v_879.y)));
        let v_962 = WaterFsUniforms.nordicOptions.z;
        let v_963 = (v_962 == 1.0f);
        let v_964 = (v_962 == 2.0f);
        let v_965 = select(select(vec3<f32>(0.02500000037252902985f, 0.28999999165534973145f, 0.36000001430511474609f), vec3<f32>(0.04500000178813934326f, 0.25f, 0.43999999761581420898f), vec3<bool>(v_963, v_963, v_963)), vec3<f32>(0.05000000074505805969f, 0.33000001311302185059f, 0.28999999165534973145f), vec3<bool>(v_964, v_964, v_964));
        var v_966 : bool;
        if (v_787) {
          v_966 = (v_55 != 0i);
        } else {
          v_966 = false;
        }
        var v_967 : vec3<f32>;
        if (v_966) {
          v_967 = (v_965 + ((vec3<f32>(0.15999999642372131348f, 0.15000000596046447754f, 0.03999999910593032837f) * exp((vec3<f32>(-1.12999999523162841797f, -0.41999998688697814941f, -0.28999999165534973145f) * v_56.y))) * v_57));
        } else {
          v_967 = v_965;
        }
        let v_968 = ((v_967 * v_43) * (1.0f + clamp(dot(v_960, vec2<f32>(0.64999997615814208984f, 1.14999997615814208984f)), -0.36000001430511474609f, 0.43999999761581420898f)));
        v_881 = v_961;
        v_882 = v_968;
      } else {
        v_881 = v_879;
        v_882 = v_878;
      }
      let v_969 = v_882;
      let v_970 = v_881;
      let v_971 = (WaterFsUniforms.cameraPosition_crossingTime.xyz - v_3);
      let v_972 = normalize(v_971);
      var v_973 : vec3<f32>;
      var v_974 : f32;
      switch(0u) {
        default: {
          let v_975 = WaterFsUniforms.highlightTint_windowLight.w;
          let v_976 = WaterFsUniforms.flagsC.z;
          var v_977 : bool;
          if ((v_976 != 0i)) {
            v_977 = (v_975 <= 0.0f);
          } else {
            v_977 = true;
          }
          if (v_977) {
            v_973 = vec3<f32>();
            v_974 = v_975;
            break;
          }
          let v_978 = textureDimensions(lightClusters, 0i);
          let v_979 = vec2<f32>(f32(v_978.x), f32(v_978.y));
          var v_980 : vec2<i32>;
          var v_981 : bool;
          switch(0u) {
            default: {
              let v_982 = (v_976 == 2i);
              if (v_982) {
                v_980 = vec2<i32>(0i, WaterFsUniforms.flagsC.w);
                v_981 = v_982;
                break;
              }
              let v_983 = WaterFsUniforms.lightClusterLayout.x;
              let v_984 = floor((v_9 / vec2<f32>(v_983, v_983)));
              let v_985 = WaterFsUniforms.lightClusterLayout.y;
              let v_986 = vec2<f32>(v_985, v_985);
              let v_987 = (v_984 - (v_986 * floor((v_984 / v_986))));
              let v_988 = (i32(WaterFsUniforms.lightClusterLayout.z) + ((i32(v_987.y) * i32(v_985)) + i32(v_987.x)));
              let v_989 = textureSampleLevel(lightClusters, lightClustersSmp, ((vec2<f32>(vec2<i32>((v_988 % 256i), (v_988 / 256i))) + vec2<f32>(0.5f)) / v_979), 0.0f);
              v_980 = vec2<i32>(i32(v_989.x), i32(v_989.y));
              v_981 = v_982;
            }
          }
          let v_990 = v_981;
          let v_991 = v_980;
          let v_992 = reflect(-(v_972), v_970);
          var v_993 : vec3<f32>;
          {
            var v_994 : vec3<f32>;
            v_994 = vec3<f32>();
            var v_995 : i32;
            v_995 = 0i;
            loop {
              var v_996 : vec3<f32>;
              let v_997 = v_995;
              let v_998 = v_994;
              if ((v_997 < v_991.y)) {
                var v_999 : i32;
                switch(0u) {
                  default: {
                    if (v_990) {
                      v_999 = v_997;
                      break;
                    }
                    let v_1000 = (v_991.x + v_997);
                    let v_1001 = (i32(WaterFsUniforms.lightClusterLayout.w) + (v_1000 / 4i));
                    let v_1002 = textureSampleLevel(lightClusters, lightClustersSmp, ((vec2<f32>(vec2<i32>((v_1001 % 256i), (v_1001 / 256i))) + vec2<f32>(0.5f)) / v_979), 0.0f);
                    let v_1003 = (v_1000 % 4i);
                    if ((v_1003 == 0i)) {
                      v_999 = i32(v_1002.x);
                      break;
                    }
                    if ((v_1003 == 1i)) {
                      v_999 = i32(v_1002.y);
                      break;
                    }
                    if ((v_1003 == 2i)) {
                      v_999 = i32(v_1002.z);
                      break;
                    }
                    v_999 = i32(v_1002.w);
                  }
                }
                let v_1004 = (v_999 * 4i);
                let v_1005 = textureSampleLevel(lightClusters, lightClustersSmp, ((vec2<f32>(vec2<i32>((v_1004 % 256i), (v_1004 / 256i))) + vec2<f32>(0.5f)) / v_979), 0.0f);
                let v_1006 = (v_1005.xyz - v_3);
                let v_1007 = length(v_1006);
                let v_1008 = v_1005.w;
                if ((v_1007 >= v_1008)) {
                  v_996 = v_998;
                  continue;
                }
                let v_1009 = max(v_1007, 0.00100000004749745131f);
                let v_1010 = (v_1006 / vec3<f32>(v_1009, v_1009, v_1009));
                let v_1011 = (v_1004 + 1i);
                let v_1012 = textureSampleLevel(lightClusters, lightClustersSmp, ((vec2<f32>(vec2<i32>((v_1011 % 256i), (v_1011 / 256i))) + vec2<f32>(0.5f)) / v_979), 0.0f);
                let v_1013 = (v_1004 + 3i);
                let v_1014 = textureSampleLevel(lightClusters, lightClustersSmp, ((vec2<f32>(vec2<i32>((v_1013 % 256i), (v_1013 / 256i))) + vec2<f32>(0.5f)) / v_979), 0.0f);
                let v_1015 = v_1014.y;
                var v_1016 : f32;
                if ((v_1015 >= 0.0f)) {
                  let v_1017 = (v_1004 + 2i);
                  v_1016 = smoothstep(v_1015, v_1014.x, dot(normalize(textureSampleLevel(lightClusters, lightClustersSmp, ((vec2<f32>(vec2<i32>((v_1017 % 256i), (v_1017 / 256i))) + vec2<f32>(0.5f)) / v_979), 0.0f).xyz), -(v_1010)));
                } else {
                  v_1016 = 1.0f;
                }
                let v_1018 = v_1016;
                let v_1019 = (1.0f - (v_1007 / v_1008));
                let v_1020 = pow(max(dot(v_992, v_1010), 0.0f), 48.0f);
                v_996 = (v_998 + (v_1012.xyz * ((((v_1012.w * v_1019) * v_1019) * v_1018) * ((0.15999999642372131348f * max(v_1010.y, 0.0f)) + (1.20000004768371582031f * v_1020)))));
                continue;
              } else {
                v_993 = v_998;
                break;
              }

              continuing {
                v_994 = v_996;
                v_995 = (v_997 + 1i);
              }
            }
          }
          v_973 = (v_993 * v_975);
          v_974 = v_975;
        }
      }
      let v_1021 = v_974;
      let v_1022 = v_973;
      if ((WaterFsUniforms.flagsA.w == 0i)) {
        let v_1023 = (0.55000001192092895508f * v_870);
        let v_1024 = mix(v_969, (vec3<f32>(0.64999997615814208984f, 0.77999997138977050781f, 0.80000001192092895508f) * v_43), vec3<f32>(v_1023, v_1023, v_1023));
        var v_1025 : vec3<f32>;
        switch(0u) {
          default: {
            var v_1026 : f32;
            switch(0u) {
              default: {
                if ((WaterFsUniforms.flagsB.w == 0i)) {
                  v_1026 = -1.0f;
                  break;
                }
                let v_1027 = textureSampleLevel(sceneDepth, sceneDepthSmp, (v_1.xy * WaterFsUniforms.sceneDepthParams.zw), 0.0f).x;
                if ((v_1027 >= 1.0f)) {
                  v_1026 = -1.0f;
                  break;
                }
                let v_1028 = WaterFsUniforms.sceneDepthParams.x;
                let v_1029 = WaterFsUniforms.sceneDepthParams.y;
                let v_1030 = (v_1028 * v_1029);
                let v_1031 = (v_1029 - v_1028);
                let v_1032 = ((v_1030 / max((v_1029 - (v_1027 * v_1031)), 0.00000099999999747524f)) - (v_1030 / max((v_1029 - (v_1.z * v_1031)), 0.00000099999999747524f)));
                v_1026 = select(v_1032, -1.0f, (v_1032 < 0.0f));
              }
            }
            let v_1033 = v_1026;
            if ((v_1033 < 0.0f)) {
              v_1025 = v_1024;
              break;
            }
            let v_1034 = length(v_971);
            let v_1035 = ((1.0f - smoothstep(0.20000000298023223877f, (2.0f + (0.01499999966472387314f * v_1034)), v_1033)) * (1.0f - smoothstep(250.0f, 400.0f, v_1034)));
            let v_1036 = v_3.x;
            let v_1037 = v_3.z;
            let v_1038 = (v_1035 * smoothstep(0.25f, 0.69999998807907104492f, (0.5f + (0.5f * sin(((((v_1036 * 1.89999997615814208984f) + (v_1037 * 1.29999995231628417969f)) + (1.5f * sin(((v_1037 * 0.69999998807907104492f) - (v_1036 * 0.40000000596046447754f))))) + WaterFsUniforms.detailPhase_wakeAmp_surfScale.x))))));
            var v_1039 : f32;
            var v_1040 : f32;
            if ((WaterFsUniforms.wakeOffset_presScale_histGain.z > 1.0f)) {
              let v_1041 = (floor(((v_1035 * 3.0f) + 0.5f)) * 0.3333333432674407959f);
              v_1039 = (floor(((v_1038 * 3.0f) + 0.5f)) * 0.3333333432674407959f);
              v_1040 = v_1041;
            } else {
              v_1039 = v_1038;
              v_1040 = v_1035;
            }
            let v_1042 = v_1040;
            let v_1043 = (0.55000001192092895508f * v_1039);
            v_1025 = mix((v_1024 * (1.0f + (0.10000000149011611938f * v_1042))), (vec3<f32>(0.69999998807907104492f, 0.81999999284744262695f, 0.83999997377395629883f) * v_43), vec3<f32>(v_1043, v_1043, v_1043));
          }
        }
        let v_1044 = v_1025;
        var v_1045 : vec2<f32>;
        switch(0u) {
          default: {
            var v_1046 : bool;
            if ((v_55 != 0i)) {
              v_1046 = (WaterFsUniforms.shoreFoam_gustOffset.x <= 0.0f);
            } else {
              v_1046 = true;
            }
            var v_1047 : bool;
            if (!(v_1046)) {
              v_1047 = (v_57 <= 0.0f);
            } else {
              v_1047 = true;
            }
            if (v_1047) {
              v_1045 = vec2<f32>();
              break;
            }
            let v_1048 = max((v_56.x - WaterFsUniforms.shoreFoam_gustOffset.y), 0.0f);
            let v_1049 = (1.0f - smoothstep(0.30000001192092895508f, 1.60000002384185791016f, v_1048));
            let v_1050 = (v_9 * 0.44999998807907104492f);
            let v_1051 = floor(v_1050);
            let v_1052 = fract(v_1050);
            let v_1053 = ((v_1052 * v_1052) * (vec2<f32>(3.0f) - (v_1052 * 2.0f)));
            let v_1054 = v_1053.x;
            let v_1055 = (0.64999997615814208984f * mix(mix(fract((sin(dot(v_1051, vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_1051 + vec2<f32>(1.0f, 0.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_1054), mix(fract((sin(dot((v_1051 + vec2<f32>(0.0f, 1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_1051 + vec2<f32>(1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_1054), v_1053.y));
            let v_1056 = ((v_9 * 1.29999995231628417969f) + vec2<f32>(17.0f));
            let v_1057 = floor(v_1056);
            let v_1058 = fract(v_1056);
            let v_1059 = ((v_1058 * v_1058) * (vec2<f32>(3.0f) - (v_1058 * 2.0f)));
            let v_1060 = v_1059.x;
            let v_1061 = (v_1055 + (0.34999999403953552246f * mix(mix(fract((sin(dot(v_1057, vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_1057 + vec2<f32>(1.0f, 0.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_1060), mix(fract((sin(dot((v_1057 + vec2<f32>(0.0f, 1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_1057 + vec2<f32>(1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_1060), v_1059.y)));
            v_1045 = ((vec2<f32>(v_1049, (((1.0f - smoothstep(0.05000000074505805969f, 0.40000000596046447754f, v_1048)) * smoothstep(0.44999998807907104492f, 0.69999998807907104492f, v_1061)) * (1.0f - smoothstep(150.0f, 350.0f, length(v_971))))) * v_57) * WaterFsUniforms.shoreFoam_gustOffset.x);
          }
        }
        let v_1062 = v_1045;
        let v_1063 = (0.40000000596046447754f * v_1062.y);
        let v_1064 = mix((v_1044 * (1.0f - (0.11999999731779098511f * v_1062.x))), (vec3<f32>(0.66000002622604370117f, 0.80000001192092895508f, 0.81999999284744262695f) * v_43), vec3<f32>(v_1063, v_1063, v_1063));
        var v_1065 : f32;
        switch(0u) {
          default: {
            if ((WaterFsUniforms.flagsB.x == 0i)) {
              v_1065 = 1.0f;
              break;
            }
            let v_1066 = WaterFsUniforms.sunDirection_waterShadowFloor.w;
            var v_1067 : f32;
            switch(0u) {
              default: {
                let v_1068 = vec4<f32>(v_60, v_3.y, v_59, 1.0f);
                let v_1069 = (v_1068 * transpose(WaterFsUniforms.lightViewProjection));
                let v_1070 = v_1069.w;
                let v_1071 = (v_1069.xyz / vec3<f32>(v_1070, v_1070, v_1070));
                let v_1072 = v_1071.x;
                let v_1073 = ((v_1072 * 0.5f) + 0.5f);
                let v_1074 = v_1071.y;
                let v_1075 = (0.5f - (v_1074 * 0.5f));
                let v_1076 = v_1071.z;
                let v_1077 = max(abs(v_1072), abs(v_1074));
                var v_1078 : bool;
                if ((v_1073 > 0.0f)) {
                  v_1078 = (v_1073 < 1.0f);
                } else {
                  v_1078 = false;
                }
                var v_1079 : bool;
                if (v_1078) {
                  v_1079 = (v_1075 > 0.0f);
                } else {
                  v_1079 = false;
                }
                var v_1080 : bool;
                if (v_1079) {
                  v_1080 = (v_1075 < 1.0f);
                } else {
                  v_1080 = false;
                }
                var v_1081 : bool;
                if (v_1080) {
                  v_1081 = (v_1076 > 0.0f);
                } else {
                  v_1081 = false;
                }
                var v_1082 : bool;
                if (v_1081) {
                  v_1082 = (v_1076 < 1.0f);
                } else {
                  v_1082 = false;
                }
                var v_1083 : f32;
                if (v_1082) {
                  v_1083 = select(1.0f, 0.0f, ((v_1076 - 0.00018000000272877514f) > textureSampleLevel(shadowMap, shadowSmp, vec2<f32>(v_1073, v_1075), 0.0f).x));
                } else {
                  v_1083 = 1.0f;
                }
                let v_1084 = v_1083;
                if ((WaterFsUniforms.flagsB.y == 0i)) {
                  v_1067 = v_1084;
                  break;
                }
                let v_1085 = (1.0f - smoothstep(0.69999998807907104492f, 0.94999998807907104492f, v_1077));
                if ((v_1085 >= 1.0f)) {
                  v_1067 = v_1084;
                  break;
                }
                let v_1086 = (v_1068 * transpose(WaterFsUniforms.farLightViewProjection));
                let v_1087 = v_1086.w;
                let v_1088 = (v_1086.xyz / vec3<f32>(v_1087, v_1087, v_1087));
                let v_1089 = v_1088.x;
                let v_1090 = ((v_1089 * 0.5f) + 0.5f);
                let v_1091 = v_1088.y;
                let v_1092 = (0.5f - (v_1091 * 0.5f));
                let v_1093 = v_1088.z;
                var v_1094 : bool;
                if ((v_1090 > 0.0f)) {
                  v_1094 = (v_1090 < 1.0f);
                } else {
                  v_1094 = false;
                }
                var v_1095 : bool;
                if (v_1094) {
                  v_1095 = (v_1092 > 0.0f);
                } else {
                  v_1095 = false;
                }
                var v_1096 : bool;
                if (v_1095) {
                  v_1096 = (v_1092 < 1.0f);
                } else {
                  v_1096 = false;
                }
                var v_1097 : bool;
                if (v_1096) {
                  v_1097 = (v_1093 > 0.0f);
                } else {
                  v_1097 = false;
                }
                var v_1098 : bool;
                if (v_1097) {
                  v_1098 = (v_1093 < 1.0f);
                } else {
                  v_1098 = false;
                }
                var v_1099 : f32;
                if (v_1098) {
                  v_1099 = mix(select(1.0f, 0.0f, ((v_1093 - 0.00011454545165179297f) > textureSampleLevel(farShadowMap, farShadowSmp, vec2<f32>(v_1090, v_1092), 0.0f).x)), 1.0f, smoothstep(0.80000001192092895508f, 0.98000001907348632812f, max(abs(v_1089), abs(v_1091))));
                } else {
                  v_1099 = 1.0f;
                }
                v_1067 = mix(v_1099, v_1084, v_1085);
              }
            }
            v_1065 = mix(v_1066, 1.0f, v_1067);
          }
        }
        let v_1100 = ((v_1064 * v_1065) + v_1022);
        v_8 = vec4<f32>(v_1100.x, v_1100.y, v_1100.z, 1.0f);
        break;
      }
      let v_1101 = vec4<f32>(v_60, v_3.y, v_59, 1.0f);
      let v_1102 = (v_1101 * transpose(WaterFsUniforms.reflectionViewProjection));
      let v_1103 = v_1102.w;
      let v_1104 = max(v_1103, 0.00009999999747378752f);
      let v_1105 = (v_1102.xy / vec2<f32>(v_1104, v_1104));
      let v_1106 = v_3.x;
      let v_1107 = v_3.z;
      let v_1108 = (vec2<f32>((sin(((v_1106 * 0.09000000357627868652f) + WaterFsUniforms.reflectionRipplePhase.x)) + sin(((v_1107 * 0.05000000074505805969f) - WaterFsUniforms.reflectionRipplePhase.y))), (sin(((v_1107 * 0.07999999821186065674f) + WaterFsUniforms.reflectionRipplePhase.z)) + sin(((v_1106 * 0.03999999910593032837f) + WaterFsUniforms.reflectionRipplePhase.w)))) * 0.00249999994412064552f);
      var v_1109 : vec2<f32>;
      if (v_218) {
        v_1109 = (v_970.xz * 0.07999999821186065674f);
      } else {
        v_1109 = v_1108;
      }
      let v_1110 = v_1109;
      var v_1111 : bool;
      if (v_787) {
        v_1111 = (v_13 == 0i);
      } else {
        v_1111 = false;
      }
      var v_1112 : vec2<f32>;
      if (v_1111) {
        v_1112 = ((v_970.xz * 0.05999999865889549255f) + (v_1110 * mix(0.25f, 0.75f, v_62)));
      } else {
        v_1112 = v_1110;
      }
      let v_1113 = v_1112;
      var v_1114 : vec2<f32>;
      var v_1115 : f32;
      if (v_880) {
        var v_1116 : f32;
        if (v_787) {
          v_1116 = (1.0f - smoothstep(0.10000000149011611938f, 0.30000001192092895508f, v_972.y));
        } else {
          v_1116 = 0.0f;
        }
        let v_1117 = v_1116;
        let v_1118 = v_970.xz;
        let v_1119 = (v_1118 * vec2<f32>(-0.09000000357627868652f, -0.23999999463558197021f));
        let v_1120 = (v_1118 * vec2<f32>(-28.8000011444091796875f, -48.0f));
        let v_1121 = vec2<f32>(v_1117, v_1117);
        let v_1122 = mix(((round((v_1120 * 0.5f)) * 2.0f) * vec2<f32>(0.00312500004656612873f, 0.00499999988824129105f)), v_1119, v_1121);
        let v_1123 = WaterFsUniforms.nordicOptions.w;
        var v_1124 : vec2<f32>;
        if ((v_1123 == 1.0f)) {
          v_1124 = mix((round(v_1120) * vec2<f32>(0.00312500004656612873f, 0.00499999988824129105f)), v_1119, v_1121);
        } else {
          v_1124 = v_1122;
        }
        let v_1125 = (v_1123 == 2.0f);
        v_1114 = select(v_1124, v_1119, vec2<bool>(v_1125, v_1125));
        v_1115 = v_1117;
      } else {
        v_1114 = v_1113;
        v_1115 = 0.0f;
      }
      let v_1126 = v_1115;
      let v_1127 = v_1114;
      let v_1128 = (vec2<f32>(((v_1105.x * 0.5f) + 0.5f), (0.5f - (v_1105.y * 0.5f))) + vec2<f32>(v_1127.x, -(v_1127.y)));
      let v_1129 = min(v_1128, (vec2<f32>(1.0f) - v_1128));
      let v_1130 = select(smoothstep(0.0f, 0.02500000037252902985f, min(v_1129.x, v_1129.y)), 0.0f, (v_1103 <= 0.0f));
      let v_1131 = clamp(v_1128, vec2<f32>(0.00400000018998980522f), vec2<f32>(0.99599999189376831055f));
      let v_1132 = textureSampleLevel(reflectionTexture, reflectionSmp, v_1131, 0.0f);
      let v_1133 = v_1132.xyz;
      let v_1134 = dot(v_970, v_972);
      let v_1135 = max(0.0f, v_1134);
      let v_1136 = (1.0f - v_1135);
      let v_1137 = (v_1136 * v_1136);
      let v_1138 = mix(0.10000000149011611938f, select(0.41999998688697814941f, 0.29999998211860656738f, v_218), v_1137);
      var v_1139 : f32;
      if (v_787) {
        v_1139 = mix(0.12999999523162841797f, mix(0.37999999523162841797f, 0.25f, v_62), v_1137);
      } else {
        v_1139 = v_1138;
      }
      let v_1140 = ((v_1139 * (1.0f - (0.5f * v_81))) * v_1130);
      let v_1141 = mix(v_969, (v_1133 * vec3<f32>(0.95999997854232788086f, 0.99000000953674316406f, 1.0f)), vec3<f32>(v_1140, v_1140, v_1140));
      let v_1142 = WaterFsUniforms.glintColor_glintSparkle.xyz;
      var v_1143 : f32;
      if (any((v_1142 > vec3<f32>()))) {
        var v_1144 : f32;
        switch(0u) {
          default: {
            var v_1145 : bool;
            if (v_80) {
              v_1145 = (v_217 == 0i);
            } else {
              v_1145 = true;
            }
            if (v_1145) {
              v_1144 = 0.0f;
              break;
            }
            let v_1146 = normalize(WaterFsUniforms.sunDirection_waterShadowFloor.xyz);
            let v_1147 = -(v_972);
            let v_1148 = smoothstep(0.89999997615814208984f, 0.98500001430511474609f, dot(reflect(v_1147, v_970), v_1146));
            if ((v_1148 <= 0.0f)) {
              v_1144 = 0.0f;
              break;
            }
            let v_1149 = (v_9 + (vec2<f32>(sin(((v_59 * 0.82999998331069946289f) + (2.0f * sin((v_60 * 0.31000000238418579102f))))), sin(((v_60 * 0.70999997854232788086f) + (2.0f * sin((v_59 * 0.37000000476837158203f)))))) * 0.89999997615814208984f));
            var v_1150 : vec2<f32>;
            {
              var v_1151 : vec2<f32>;
              v_1151 = vec2<f32>();
              var v_1152 : i32;
              v_1152 = 0i;
              loop {
                let v_1153 = v_1152;
                let v_1154 = v_1151;
                if ((v_1153 < 5i)) {
                  continue;
                } else {
                  v_1150 = v_1154;
                  break;
                }

                continuing {
                  let v_1155 = WaterFsUniforms.glitterWaves[v_1153].xy;
                  let v_1156 = length(v_1155);
                  v_1151 = (v_1154 + ((v_1155 / vec2<f32>(v_1156, v_1156)) * cos((dot(v_1155, v_1149) - WaterFsUniforms.glitterWaves[v_1153].z))));
                  v_1152 = (v_1153 + 1i);
                }
              }
            }
            let v_1157 = v_1150;
            let v_1158 = dot(reflect(v_1147, normalize(vec3<f32>((v_970.x - (0.10999999940395355225f * v_1157.x)), v_970.y, (v_970.z - (0.10999999940395355225f * v_1157.y))))), v_1146);
            let v_1159 = (1.0f - (0.00120000005699694157f * (1.0f + (3.0f * min(v_10, 4.0f)))));
            let v_1160 = length(v_971);
            let v_1161 = ((((v_1148 * step(v_1159, v_1158)) * mix(0.34999999403953552246f, 1.0f, v_62)) * smoothstep(10.0f, 35.0f, v_1160)) * (1.0f - (0.89999997615814208984f * WaterFsUniforms.squallWater.w)));
            let v_1162 = WaterFsUniforms.glintColor_glintSparkle.w;
            if ((v_1162 >= 1.0f)) {
              v_1144 = v_1161;
              break;
            }
            v_1144 = ((v_1161 * step(fract((dot(floor((v_1149 * 1.70000004768371582031f)), vec2<f32>(0.61799997091293334961f, 0.38190001249313354492f)) * 7.30999994277954101562f)), v_1162)) * (1.0f - smoothstep(1.5f, 4.5f, v_10)));
          }
        }
        let v_1163 = (0.75f * v_1144);
        var v_1164 : f32;
        switch(0u) {
          default: {
            let v_1165 = WaterFsUniforms.waterLight_glintSheen.w;
            var v_1166 : bool;
            if (!((v_1165 <= 0.0f))) {
              v_1166 = (v_79 == 0i);
            } else {
              v_1166 = true;
            }
            var v_1167 : bool;
            if (!(v_1166)) {
              v_1167 = (v_217 == 0i);
            } else {
              v_1167 = true;
            }
            if (v_1167) {
              v_1164 = 0.0f;
              break;
            }
            let v_1168 = normalize(WaterFsUniforms.sunDirection_waterShadowFloor.xyz);
            let v_1169 = reflect(-(v_972), normalize(mix(v_970, vec3<f32>(0.0f, 1.0f, 0.0f), vec3<f32>(0.34999999403953552246f))));
            let v_1170 = normalize(v_1169.xz);
            let v_1171 = normalize(v_1168.xz);
            let v_1172 = v_1171.y;
            let v_1173 = v_1171.x;
            let v_1174 = abs(atan2(((v_1170.x * v_1172) - (v_1170.y * v_1173)), dot(v_1170, v_1171)));
            let v_1175 = abs((asin(clamp(v_1169.y, -1.0f, 1.0f)) - asin(clamp(v_1168.y, -1.0f, 1.0f))));
            let v_1176 = ((1.0f - smoothstep(0.03500000014901161194f, 0.09000000357627868652f, v_1174)) * (1.0f - smoothstep(0.05999999865889549255f, 0.40000000596046447754f, v_1175)));
            let v_1177 = length(v_971);
            v_1164 = ((v_1165 * floor(((((v_1176 * mix(0.40000000596046447754f, 1.0f, step(-0.25f, sin((((dot(v_9, v_1171) * 1.29999995231628417969f) + (1.60000002384185791016f * sin((dot(v_9, vec2<f32>(-(v_1172), v_1173)) * 0.44999998807907104492f)))) + WaterFsUniforms.detailPhase_wakeAmp_surfScale.x))))) * ((mix(0.60000002384185791016f, 1.0f, v_62) * smoothstep(10.0f, 35.0f, v_1177)) * (1.0f - (0.89999997615814208984f * WaterFsUniforms.squallWater.w)))) * 3.0f) + 0.34999999403953552246f))) * 0.3333333432674407959f);
          }
        }
        v_1143 = max(v_1163, v_1164);
      } else {
        v_1143 = 0.0f;
      }
      let v_1178 = v_1143;
      var v_1179 : vec3<f32>;
      var v_1180 : vec3<f32>;
      var v_1181 : f32;
      if (v_880) {
        let v_1182 = (0.03999999910593032837f + (0.95999997854232788086f * pow((1.0f - clamp(v_1134, 0.0f, 1.0f)), 3.79999995231628417969f)));
        var v_1183 : vec3<f32> = v_1133;
        v_1183.y = max(v_1132.y, (0.83999997377395629883f * v_1132.z));
        let v_1184 = v_1183;
        let v_1185 = (v_1130 * v_1182);
        let v_1186 = sqrt(mix((v_969 * v_969), (v_1184 * v_1184), vec3<f32>(v_1185, v_1185, v_1185)));
        let v_1187 = dot(v_1186, vec3<f32>(0.23999999463558197021f, 0.66000002622604370117f, 0.10000000149011611938f));
        let v_1188 = mix((round((v_1187 * 13.0f)) * 0.07692307978868484497f), v_1187, v_1126);
        let v_1189 = WaterFsUniforms.nordicOptions.w;
        var v_1190 : f32;
        if ((v_1189 == 1.0f)) {
          v_1190 = mix((round((v_1187 * 26.0f)) * 0.03846153989434242249f), v_1187, v_1126);
        } else {
          v_1190 = v_1188;
        }
        let v_1191 = select(v_1190, v_1187, (v_1189 == 2.0f));
        let v_1192 = vec3<f32>(v_1191, v_1191, v_1191);
        let v_1193 = mix(((v_1186 + v_1192) - vec3<f32>(v_1187, v_1187, v_1187)), mix(vec3<f32>(0.01600000075995922089f, 0.09000000357627868652f, 0.18999999761581420898f), vec3<f32>(0.61000001430511474609f, 0.86000001430511474609f, 0.91000002622604370117f), v_1192), vec3<f32>(0.18000000715255737305f));
        let v_1194 = min(1.0f, (round((pow(max(0.0f, dot(v_970, normalize((v_972 + normalize(WaterFsUniforms.sunDirection_waterShadowFloor.xyz))))), 940.0f) * 4.0f)) * 0.375f));
        let v_1195 = WaterFsUniforms.nordicOptions.y;
        var v_1196 : f32;
        if ((v_1195 == 1.0f)) {
          v_1196 = (v_1194 * 0.40000000596046447754f);
        } else {
          v_1196 = v_1194;
        }
        let v_1197 = select(v_1196, 0.0f, (v_1195 == 2.0f));
        v_1179 = v_1193;
        v_1180 = vec3<f32>();
        v_1181 = v_1197;
      } else {
        var v_1198 : vec3<f32>;
        var v_1199 : f32;
        if (v_218) {
          let v_1200 = normalize((v_972 + normalize(WaterFsUniforms.sunDirection_waterShadowFloor.xyz)));
          var v_1201 : vec3<f32>;
          if (v_787) {
            v_1201 = (vec3<f32>(0.09000000357627868652f, 0.10000000149011611938f, 0.08500000089406967163f) * mix(0.25f, 1.0f, v_62));
          } else {
            v_1201 = vec3<f32>(0.28000000119209289551f, 0.25f, 0.17000000178813934326f);
          }
          let v_1202 = v_1201;
          let v_1203 = pow(max(dot(v_970, v_1200), 0.0f), 96.0f);
          v_1198 = v_1202;
          v_1199 = v_1203;
        } else {
          v_1198 = vec3<f32>();
          v_1199 = 0.0f;
        }
        let v_1204 = v_1199;
        let v_1205 = v_1198;
        v_1179 = v_1141;
        v_1180 = v_1205;
        v_1181 = v_1204;
      }
      let v_1206 = v_1181;
      let v_1207 = v_1180;
      let v_1208 = v_1179;
      let v_1209 = max(v_1178, v_1206);
      var v_1210 : f32;
      switch(0u) {
        default: {
          var v_1211 : bool;
          if (!((WaterFsUniforms.terrainRect.z == 0.0f))) {
            v_1211 = (v_1209 < 0.00100000004749745131f);
          } else {
            v_1211 = true;
          }
          if (v_1211) {
            v_1210 = 1.0f;
            break;
          }
          let v_1212 = WaterFsUniforms.sunDirection_waterShadowFloor;
          let v_1213 = WaterFsUniforms.terrainRect;
          let v_1214 = v_1213.zw;
          let v_1215 = (normalize(vec2<f32>(-(v_1212.x), v_1212.z)) * v_1214);
          let v_1216 = asin(v_1212.y);
          let v_1217 = tan((v_1216 - 0.04699999839067459106f));
          let v_1218 = tan((v_1216 + 0.04699999839067459106f));
          var v_1219 : f32;
          var v_1220 : f32;
          var v_1221 : bool;
          {
            var v_1222 : f32;
            v_1222 = v_1217;
            var v_1223 : f32;
            v_1223 = 32.0f;
            var v_1224 : i32;
            v_1224 = 0i;
            loop {
              var v_1225 : f32;
              var v_1226 : f32;
              let v_1227 = v_1224;
              let v_1228 = v_1223;
              let v_1229 = v_1222;
              if ((v_1227 < 48i)) {
                let v_1230 = v_3.y;
                if (((v_1228 * v_1229) > (655.3499755859375f - v_1230))) {
                  v_1219 = 0.0f;
                  v_1220 = v_1229;
                  v_1221 = false;
                  break;
                }
                let v_1231 = (((vec2<f32>(-(v_1106), v_1107) - v_1213.xy) * v_1214) + (v_1215 * v_1228));
                var v_1232 : bool;
                if (!(any((v_1231 < vec2<f32>())))) {
                  v_1232 = any((v_1231 > vec2<f32>(1.0f)));
                } else {
                  v_1232 = true;
                }
                if (v_1232) {
                  v_1219 = 0.0f;
                  v_1220 = v_1229;
                  v_1221 = false;
                  break;
                }
                let v_1233 = dot(textureSampleLevel(terrainHeights, terrainSmp, v_1231, 0.0f).xy, vec2<f32>(652.79998779296875f, 2.54999995231628417969f));
                var v_1234 : f32;
                if ((v_1233 > 0.0f)) {
                  let v_1235 = max(v_1229, ((v_1233 - v_1230) / v_1228));
                  if ((v_1235 >= v_1218)) {
                    v_1219 = 0.0f;
                    v_1220 = v_1235;
                    v_1221 = true;
                    break;
                  }
                  v_1234 = v_1235;
                } else {
                  v_1234 = v_1229;
                }
                let v_1236 = v_1234;
                let v_1237 = (v_1228 + max(32.0f, (v_1228 * 0.10999999940395355225f)));
                v_1225 = v_1236;
                v_1226 = v_1237;
                continue;
              } else {
                v_1219 = 0.0f;
                v_1220 = v_1229;
                v_1221 = false;
                break;
              }

              continuing {
                let v_1238 = v_1226;
                v_1222 = v_1225;
                v_1223 = v_1238;
                v_1224 = (v_1227 + 1i);
              }
            }
          }
          let v_1239 = v_1221;
          let v_1240 = v_1220;
          let v_1241 = v_1219;
          if (v_1239) {
            v_1210 = v_1241;
            break;
          }
          v_1210 = (1.0f - smoothstep(v_1217, v_1218, v_1240));
        }
      }
      let v_1242 = v_1210;
      let v_1243 = (WaterFsUniforms.highlightTint_windowLight.xyz * (v_1206 * v_1242));
      var v_1244 : vec3<f32>;
      if (v_880) {
        v_1244 = (mix(v_1208, vec3<f32>(0.94999998807907104492f, 0.99000000953674316406f, 1.0f), v_1243) + ((vec3<f32>(0.11999999731779098511f, 0.21999999880790710449f, 0.18000000715255737305f) * clamp(v_786.x, 0.0f, 1.0f)) * v_43));
      } else {
        v_1244 = (v_1208 + (v_1207 * v_1243));
      }
      let v_1245 = v_1244;
      var v_1246 : bool;
      if (!((WaterFsUniforms.detailPhase_wakeAmp_surfScale.z > 0.0f))) {
        v_1246 = (WaterFsUniforms.flagsD.y > 0i);
      } else {
        v_1246 = true;
      }
      var v_1247 : bool;
      if (!(v_1246)) {
        v_1247 = (WaterFsUniforms.vesselMotion.y > 0.0f);
      } else {
        v_1247 = true;
      }
      var v_1248 : bool;
      if (!(v_1247)) {
        v_1248 = (WaterFsUniforms.stormArea.w > 0.0f);
      } else {
        v_1248 = true;
      }
      var v_1249 : bool;
      if (!(v_1248)) {
        v_1249 = (v_213 > 0.0f);
      } else {
        v_1249 = true;
      }
      var v_1250 : vec3<f32>;
      if (v_1249) {
        let v_1251 = ((v_786.x - v_202) - v_208);
        var v_1252 : f32;
        if ((WaterFsUniforms.flagsD.x != 0i)) {
          v_1252 = (clamp(v_783, 0.0f, 1.0f) * clamp((v_1251 * 3.33333325386047363281f), 0.0f, 1.0f));
        } else {
          v_1252 = clamp((v_1251 * 2.63157892227172851562f), 0.0f, 1.0f);
        }
        let v_1253 = (v_1252 * 0.64999997615814208984f);
        let v_1254 = ((6.28318548202514648438f / max(WaterFsUniforms.vesselShape.y, 0.00100000004749745131f)) * v_202);
        let v_1255 = length(vec3<f32>(v_1254, v_205, v_206));
        let v_1256 = max(v_1253, (0.37999999523162841797f * (smoothstep(0.89999997615814208984f, 0.99000000953674316406f, (v_1254 / max(v_1255, 0.00009999999747378752f))) * smoothstep(0.11999999731779098511f, 0.5f, v_1255))));
        let v_1257 = (0.41999998688697814941f * v_208);
        let v_1258 = length(vec3<f32>(v_1257, v_210, v_211));
        let v_1259 = max(v_1256, (0.28000000119209289551f * (smoothstep(0.89999997615814208984f, 0.99000000953674316406f, (v_1257 / max(v_1258, 0.00009999999747378752f))) * smoothstep(0.11999999731779098511f, 0.5f, v_1258))));
        let v_1260 = (0.40000000596046447754f * v_213);
        let v_1261 = length(vec3<f32>(v_1260, v_215, v_216));
        let v_1262 = max(v_1259, (0.80000001192092895508f * (smoothstep(0.89999997615814208984f, 0.99000000953674316406f, (v_1260 / max(v_1261, 0.00009999999747378752f))) * smoothstep(0.11999999731779098511f, 0.5f, v_1261))));
        let v_1263 = (v_9 - WaterFsUniforms.stormArea.xy);
        let v_1264 = max(v_180, 1.0f);
        let v_1265 = (v_1263 / vec2<f32>(v_1264, v_1264));
        let v_1266 = max(0.0f, (1.0f - dot(v_1265, v_1265)));
        var v_1267 : vec3<f32>;
        if ((WaterFsUniforms.stormArea.w > 0.0f)) {
          v_1267 = (v_1245 * (1.0f - (0.31999999284744262695f * (v_1266 * v_1266))));
        } else {
          v_1267 = v_1245;
        }
        v_1250 = mix(v_1267, (vec3<f32>(0.64999997615814208984f, 0.77999997138977050781f, 0.80000001192092895508f) * v_43), vec3<f32>(v_1262, v_1262, v_1262));
      } else {
        v_1250 = v_1245;
      }
      let v_1268 = v_1250;
      var v_1269 : vec3<f32>;
      if (v_36) {
        let v_1270 = smoothstep(0.34999999403953552246f, 0.85000002384185791016f, v_870);
        v_1269 = mix(vec3<f32>(0.68000000715255737305f, 0.81999999284744262695f, 0.85000002384185791016f), vec3<f32>(0.89999997615814208984f, 0.98000001907348632812f, 1.0f), vec3<f32>(v_1270, v_1270, v_1270));
      } else {
        v_1269 = vec3<f32>(0.64999997615814208984f, 0.77999997138977050781f, 0.80000001192092895508f);
      }
      let v_1271 = v_1269;
      var v_1272 : f32;
      if (v_36) {
        v_1272 = mix(0.55000001192092895508f, 0.81999999284744262695f, v_870);
      } else {
        v_1272 = 0.55000001192092895508f;
      }
      let v_1273 = (v_1272 * v_870);
      let v_1274 = mix(v_1268, (v_1271 * v_43), vec3<f32>(v_1273, v_1273, v_1273));
      var v_1275 : vec3<f32>;
      if (v_36) {
        v_1275 = mix(v_1274, (vec3<f32>(0.89999997615814208984f, 0.98000001907348632812f, 1.0f) * v_43), vec3<f32>(v_784, v_784, v_784));
      } else {
        v_1275 = v_1274;
      }
      let v_1276 = v_1275;
      var v_1277 : vec3<f32>;
      switch(0u) {
        default: {
          var v_1278 : f32;
          switch(0u) {
            default: {
              if ((WaterFsUniforms.flagsB.w == 0i)) {
                v_1278 = -1.0f;
                break;
              }
              let v_1279 = textureSampleLevel(sceneDepth, sceneDepthSmp, (v_1.xy * WaterFsUniforms.sceneDepthParams.zw), 0.0f).x;
              if ((v_1279 >= 1.0f)) {
                v_1278 = -1.0f;
                break;
              }
              let v_1280 = WaterFsUniforms.sceneDepthParams.x;
              let v_1281 = WaterFsUniforms.sceneDepthParams.y;
              let v_1282 = (v_1280 * v_1281);
              let v_1283 = (v_1281 - v_1280);
              let v_1284 = ((v_1282 / max((v_1281 - (v_1279 * v_1283)), 0.00000099999999747524f)) - (v_1282 / max((v_1281 - (v_1.z * v_1283)), 0.00000099999999747524f)));
              v_1278 = select(v_1284, -1.0f, (v_1284 < 0.0f));
            }
          }
          let v_1285 = v_1278;
          if ((v_1285 < 0.0f)) {
            v_1277 = v_1276;
            break;
          }
          let v_1286 = length(v_971);
          let v_1287 = ((1.0f - smoothstep(0.20000000298023223877f, (2.0f + (0.01499999966472387314f * v_1286)), v_1285)) * (1.0f - smoothstep(250.0f, 400.0f, v_1286)));
          let v_1288 = (v_1287 * smoothstep(0.25f, 0.69999998807907104492f, (0.5f + (0.5f * sin(((((v_1106 * 1.89999997615814208984f) + (v_1107 * 1.29999995231628417969f)) + (1.5f * sin(((v_1107 * 0.69999998807907104492f) - (v_1106 * 0.40000000596046447754f))))) + WaterFsUniforms.detailPhase_wakeAmp_surfScale.x))))));
          var v_1289 : f32;
          var v_1290 : f32;
          if ((WaterFsUniforms.wakeOffset_presScale_histGain.z > 1.0f)) {
            let v_1291 = (floor(((v_1287 * 3.0f) + 0.5f)) * 0.3333333432674407959f);
            v_1289 = (floor(((v_1288 * 3.0f) + 0.5f)) * 0.3333333432674407959f);
            v_1290 = v_1291;
          } else {
            v_1289 = v_1288;
            v_1290 = v_1287;
          }
          let v_1292 = v_1290;
          let v_1293 = (0.55000001192092895508f * v_1289);
          v_1277 = mix((v_1276 * (1.0f + (0.10000000149011611938f * v_1292))), (vec3<f32>(0.69999998807907104492f, 0.81999999284744262695f, 0.83999997377395629883f) * v_43), vec3<f32>(v_1293, v_1293, v_1293));
        }
      }
      let v_1294 = v_1277;
      var v_1295 : vec2<f32>;
      switch(0u) {
        default: {
          var v_1296 : bool;
          if ((v_55 != 0i)) {
            v_1296 = (WaterFsUniforms.shoreFoam_gustOffset.x <= 0.0f);
          } else {
            v_1296 = true;
          }
          var v_1297 : bool;
          if (!(v_1296)) {
            v_1297 = (v_57 <= 0.0f);
          } else {
            v_1297 = true;
          }
          if (v_1297) {
            v_1295 = vec2<f32>();
            break;
          }
          let v_1298 = max((v_56.x - WaterFsUniforms.shoreFoam_gustOffset.y), 0.0f);
          let v_1299 = (1.0f - smoothstep(0.30000001192092895508f, 1.60000002384185791016f, v_1298));
          let v_1300 = (v_9 * 0.44999998807907104492f);
          let v_1301 = floor(v_1300);
          let v_1302 = fract(v_1300);
          let v_1303 = ((v_1302 * v_1302) * (vec2<f32>(3.0f) - (v_1302 * 2.0f)));
          let v_1304 = v_1303.x;
          let v_1305 = (0.64999997615814208984f * mix(mix(fract((sin(dot(v_1301, vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_1301 + vec2<f32>(1.0f, 0.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_1304), mix(fract((sin(dot((v_1301 + vec2<f32>(0.0f, 1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_1301 + vec2<f32>(1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_1304), v_1303.y));
          let v_1306 = ((v_9 * 1.29999995231628417969f) + vec2<f32>(17.0f));
          let v_1307 = floor(v_1306);
          let v_1308 = fract(v_1306);
          let v_1309 = ((v_1308 * v_1308) * (vec2<f32>(3.0f) - (v_1308 * 2.0f)));
          let v_1310 = v_1309.x;
          let v_1311 = (v_1305 + (0.34999999403953552246f * mix(mix(fract((sin(dot(v_1307, vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_1307 + vec2<f32>(1.0f, 0.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_1310), mix(fract((sin(dot((v_1307 + vec2<f32>(0.0f, 1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_1307 + vec2<f32>(1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_1310), v_1309.y)));
          v_1295 = ((vec2<f32>(v_1299, (((1.0f - smoothstep(0.05000000074505805969f, 0.40000000596046447754f, v_1298)) * smoothstep(0.44999998807907104492f, 0.69999998807907104492f, v_1311)) * (1.0f - smoothstep(150.0f, 350.0f, length(v_971))))) * v_57) * WaterFsUniforms.shoreFoam_gustOffset.x);
        }
      }
      let v_1312 = v_1295;
      let v_1313 = (0.40000000596046447754f * v_1312.y);
      let v_1314 = (v_1178 * v_1242);
      let v_1315 = mix(mix((v_1294 * (1.0f - (0.11999999731779098511f * v_1312.x))), (vec3<f32>(0.66000002622604370117f, 0.80000001192092895508f, 0.81999999284744262695f) * v_43), vec3<f32>(v_1313, v_1313, v_1313)), v_1142, vec3<f32>(v_1314, v_1314, v_1314));
      var v_1316 : vec4<f32>;
      switch(0u) {
        default: {
          let v_1317 = smoothstep(0.5f, 1.0f, v_1021);
          if ((v_1317 <= 0.0f)) {
            v_1316 = vec4<f32>();
            break;
          }
          var v_1318 : f32;
          var v_1319 : vec3<f32>;
          {
            var v_1320 : vec3<f32>;
            v_1320 = vec3<f32>();
            var v_1321 : f32;
            v_1321 = 0.0f;
            var v_1322 : i32;
            v_1322 = -4i;
            loop {
              var v_1323 : vec3<f32>;
              var v_1324 : f32;
              let v_1325 = v_1322;
              let v_1326 = v_1321;
              let v_1327 = v_1320;
              if ((v_1325 <= 10i)) {
                let v_1328 = f32(v_1325);
                let v_1329 = (v_1131.y - ((v_1328 * 2.0f) * WaterFsUniforms.objectLives_reflTexel.w));
                var v_1330 : bool;
                if (!((v_1329 < 0.0f))) {
                  v_1330 = (v_1329 > 1.0f);
                } else {
                  v_1330 = true;
                }
                if (v_1330) {
                  v_1323 = v_1327;
                  v_1324 = v_1326;
                  continue;
                }
                let v_1331 = textureSampleLevel(reflectionTexture, reflectionSmp, vec2<f32>(v_1131.x, v_1329), 0.0f);
                let v_1332 = ((smoothstep(0.20000000298023223877f, 0.36000001430511474609f, (v_1331.x - v_1331.z)) * smoothstep(0.51999998092651367188f, 0.69999998807907104492f, v_1331.y)) * (1.0f - (abs(v_1328) / select(12.0f, 6.0f, (v_1325 < 0i)))));
                let v_1333 = (v_1332 > v_1326);
                let v_1334 = select(v_1327, v_1331.xyz, vec3<bool>(v_1333, v_1333, v_1333));
                let v_1335 = select(v_1326, v_1332, v_1333);
                v_1323 = v_1334;
                v_1324 = v_1335;
                continue;
              } else {
                v_1318 = v_1326;
                v_1319 = v_1327;
                break;
              }

              continuing {
                let v_1336 = v_1324;
                v_1320 = v_1323;
                v_1321 = v_1336;
                v_1322 = (v_1325 + 1i);
              }
            }
          }
          let v_1337 = v_1319;
          v_1316 = vec4<f32>(v_1337.x, v_1337.y, v_1337.z, ((floor((((v_1318 * (mix(0.25f, 1.0f, step(-0.34999999403953552246f, (sin((((v_59 * 1.89999997615814208984f) + (1.39999997615814208984f * sin((v_60 * 0.55000001192092895508f)))) + WaterFsUniforms.detailPhase_wakeAmp_surfScale.x)) + (0.60000002384185791016f * sin((((v_60 * 2.70000004768371582031f) - (v_59 * 0.80000001192092895508f)) + WaterFsUniforms.detailPhase_wakeAmp_surfScale.y)))))) * mix(1.0f, 0.75f, v_62))) * 3.0f) + 0.30000001192092895508f)) * 0.3333333432674407959f) * v_1317));
        }
      }
      let v_1338 = v_1316;
      let v_1339 = (v_1338.w * v_1130);
      let v_1340 = mix(v_1315, v_1338.xyz, vec3<f32>(v_1339, v_1339, v_1339));
      var v_1341 : f32;
      switch(0u) {
        default: {
          if ((WaterFsUniforms.flagsB.x == 0i)) {
            v_1341 = 1.0f;
            break;
          }
          let v_1342 = WaterFsUniforms.sunDirection_waterShadowFloor.w;
          var v_1343 : f32;
          switch(0u) {
            default: {
              let v_1344 = (v_1101 * transpose(WaterFsUniforms.lightViewProjection));
              let v_1345 = v_1344.w;
              let v_1346 = (v_1344.xyz / vec3<f32>(v_1345, v_1345, v_1345));
              let v_1347 = v_1346.x;
              let v_1348 = ((v_1347 * 0.5f) + 0.5f);
              let v_1349 = v_1346.y;
              let v_1350 = (0.5f - (v_1349 * 0.5f));
              let v_1351 = v_1346.z;
              let v_1352 = max(abs(v_1347), abs(v_1349));
              var v_1353 : bool;
              if ((v_1348 > 0.0f)) {
                v_1353 = (v_1348 < 1.0f);
              } else {
                v_1353 = false;
              }
              var v_1354 : bool;
              if (v_1353) {
                v_1354 = (v_1350 > 0.0f);
              } else {
                v_1354 = false;
              }
              var v_1355 : bool;
              if (v_1354) {
                v_1355 = (v_1350 < 1.0f);
              } else {
                v_1355 = false;
              }
              var v_1356 : bool;
              if (v_1355) {
                v_1356 = (v_1351 > 0.0f);
              } else {
                v_1356 = false;
              }
              var v_1357 : bool;
              if (v_1356) {
                v_1357 = (v_1351 < 1.0f);
              } else {
                v_1357 = false;
              }
              var v_1358 : f32;
              if (v_1357) {
                v_1358 = select(1.0f, 0.0f, ((v_1351 - 0.00018000000272877514f) > textureSampleLevel(shadowMap, shadowSmp, vec2<f32>(v_1348, v_1350), 0.0f).x));
              } else {
                v_1358 = 1.0f;
              }
              let v_1359 = v_1358;
              if ((WaterFsUniforms.flagsB.y == 0i)) {
                v_1343 = v_1359;
                break;
              }
              let v_1360 = (1.0f - smoothstep(0.69999998807907104492f, 0.94999998807907104492f, v_1352));
              if ((v_1360 >= 1.0f)) {
                v_1343 = v_1359;
                break;
              }
              let v_1361 = (v_1101 * transpose(WaterFsUniforms.farLightViewProjection));
              let v_1362 = v_1361.w;
              let v_1363 = (v_1361.xyz / vec3<f32>(v_1362, v_1362, v_1362));
              let v_1364 = v_1363.x;
              let v_1365 = ((v_1364 * 0.5f) + 0.5f);
              let v_1366 = v_1363.y;
              let v_1367 = (0.5f - (v_1366 * 0.5f));
              let v_1368 = v_1363.z;
              var v_1369 : bool;
              if ((v_1365 > 0.0f)) {
                v_1369 = (v_1365 < 1.0f);
              } else {
                v_1369 = false;
              }
              var v_1370 : bool;
              if (v_1369) {
                v_1370 = (v_1367 > 0.0f);
              } else {
                v_1370 = false;
              }
              var v_1371 : bool;
              if (v_1370) {
                v_1371 = (v_1367 < 1.0f);
              } else {
                v_1371 = false;
              }
              var v_1372 : bool;
              if (v_1371) {
                v_1372 = (v_1368 > 0.0f);
              } else {
                v_1372 = false;
              }
              var v_1373 : bool;
              if (v_1372) {
                v_1373 = (v_1368 < 1.0f);
              } else {
                v_1373 = false;
              }
              var v_1374 : f32;
              if (v_1373) {
                v_1374 = mix(select(1.0f, 0.0f, ((v_1368 - 0.00011454545165179297f) > textureSampleLevel(farShadowMap, farShadowSmp, vec2<f32>(v_1365, v_1367), 0.0f).x)), 1.0f, smoothstep(0.80000001192092895508f, 0.98000001907348632812f, max(abs(v_1364), abs(v_1366))));
              } else {
                v_1374 = 1.0f;
              }
              v_1343 = mix(v_1374, v_1359, v_1360);
            }
          }
          v_1341 = mix(v_1342, 1.0f, v_1343);
        }
      }
      let v_1375 = ((v_1340 * v_1341) + v_1022);
      v_8 = vec4<f32>(v_1375.x, v_1375.y, v_1375.z, 1.0f);
    }
  }
  v = v_8;
}

@fragment
fn main(@builtin(position) v_1376 : vec4<f32>, @location(1u) v_1377 : vec4<f32>, @location(2u) v_1378 : vec3<f32>, @location(3u) v_1379 : vec3<f32>) -> @location(0u) vec4<f32> {
  main_inner(v_1376, v_1377, v_1378, v_1379);
  return v;
}
