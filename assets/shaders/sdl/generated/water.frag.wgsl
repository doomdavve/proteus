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
      let v_13 = WaterFsUniforms.flagsA.y;
      var v_14 : bool;
      if ((v_13 == 1i)) {
        v_14 = (v_12 < WaterFsUniforms.wavePatch.w);
      } else {
        v_14 = false;
      }
      if (v_14) {
        discard;
        return;
      }
      var v_15 : bool;
      if ((v_13 == 2i)) {
        v_15 = (v_12 >= WaterFsUniforms.wavePatch.w);
      } else {
        v_15 = false;
      }
      if (v_15) {
        discard;
        return;
      }
      let v_16 = WaterFsUniforms.waterLight_glintSheen.xyz;
      let v_17 = ((WaterFsUniforms.objectColor.xyz * v_2.xyz) * v_16);
      let v_18 = normalize(v_4);
      var v_19 : f32;
      var v_20 : vec4<f32>;
      var v_21 : i32;
      switch(0u) {
        default: {
          let v_22 = WaterFsUniforms.flagsB.z;
          if ((v_22 == 0i)) {
            v_19 = 0.0f;
            v_20 = vec4<f32>(64.0f, 25.0f, 0.0f, 1.0f);
            v_21 = v_22;
            break;
          }
          let v_23 = WaterFsUniforms.atlasRect;
          let v_24 = ((v_9 - v_23.xy) * v_23.zw);
          let v_25 = min(v_24, (vec2<f32>(1.0f) - v_24));
          let v_26 = smoothstep(0.0f, 0.00999999977648258209f, min(v_25.x, v_25.y));
          let v_27 = textureSampleLevel(waterAtlas, waterAtlasSmp, clamp(v_24, vec2<f32>(), vec2<f32>(1.0f)), 0.0f);
          v_19 = v_26;
          v_20 = vec4<f32>((v_27.x * 63.75f), (v_27.y * 25.5f), v_27.z, v_27.w);
          v_21 = v_22;
        }
      }
      let v_28 = v_21;
      let v_29 = v_20;
      let v_30 = v_19;
      let v_31 = (0.18000000715255737305f + ((0.81999999284744262695f * smoothstep(0.10000000149011611938f, 0.64999997615814208984f, v_29.w)) * (1.0f - (0.40000000596046447754f * smoothstep(0.30000001192092895508f, 0.80000001192092895508f, v_29.z)))));
      let v_32 = v_3.z;
      let v_33 = v_3.x;
      let v_34 = (1.0f - smoothstep(28.0f, 100.0f, abs((v_33 - (12.0f - (0.09000000357627868652f * v_32))))));
      let v_35 = mix((1.0f - ((0.81999999284744262695f * v_34) * smoothstep(-190.0f, -55.0f, v_32))), v_31, v_30);
      var v_36 : f32;
      var v_37 : bool;
      var v_38 : i32;
      switch(0u) {
        default: {
          let v_39 = WaterFsUniforms.flagsC.x;
          let v_40 = (v_39 != 0i);
          var v_41 : bool;
          if (v_40) {
            v_41 = (WaterFsUniforms.flagsA.z == 0i);
          } else {
            v_41 = true;
          }
          if (v_41) {
            v_36 = 0.0f;
            v_37 = v_40;
            v_38 = v_39;
            break;
          }
          let v_42 = ((v_9 + (vec2<f32>(sin(((v_32 * 0.06100000068545341492f) + 1.29999995231628417969f)), sin(((v_33 * 0.05299999937415122986f) + 0.40000000596046447754f))) * 9.0f)) + (vec2<f32>(sin(((v_32 * 0.23000000417232513428f) + (v_33 * 0.07000000029802322388f))), sin(((v_33 * 0.18999999761581420898f) - (v_32 * 0.05000000074505805969f)))) * 3.0f));
          var v_43 : f32;
          {
            var v_44 : f32;
            v_44 = 0.0f;
            var v_45 : i32;
            v_45 = 0i;
            loop {
              let v_46 = v_45;
              let v_47 = v_44;
              if ((v_46 < 4i)) {
                continue;
              } else {
                v_43 = v_47;
                break;
              }

              continuing {
                v_44 = (v_47 + sin((dot(WaterFsUniforms.gustWaves[v_46].xy, v_42) - WaterFsUniforms.gustWaves[v_46].z)));
                v_45 = (v_46 + 1i);
              }
            }
          }
          let v_48 = (smoothstep(1.29999995231628417969f, 2.5f, v_43) * smoothstep(0.34999999403953552246f, 0.80000001192092895508f, v_35));
          let v_49 = WaterFsUniforms.squallWater.w;
          var v_50 : bool;
          if ((v_49 > 0.0f)) {
            v_50 = (WaterFsUniforms.squallWater.z > 0.0f);
          } else {
            v_50 = false;
          }
          var v_51 : f32;
          if (v_50) {
            v_51 = max(v_48, ((0.5f * v_49) * (1.0f - smoothstep(0.80000001192092895508f, 1.70000004768371582031f, (length((v_9 - WaterFsUniforms.squallWater.xy)) / WaterFsUniforms.squallWater.z)))));
          } else {
            v_51 = v_48;
          }
          v_36 = v_51;
          v_37 = v_40;
          v_38 = v_39;
        }
      }
      let v_52 = v_38;
      let v_53 = v_37;
      let v_54 = v_36;
      var v_55 : vec4<f32>;
      switch(0u) {
        default: {
          let v_56 = WaterFsUniforms.vesselShape.x;
          var v_57 : bool;
          if (!((v_56 < 0.0f))) {
            v_57 = (WaterFsUniforms.vesselMotion.y <= 0.0f);
          } else {
            v_57 = true;
          }
          if (v_57) {
            v_55 = vec4<f32>();
            break;
          }
          let v_58 = WaterFsUniforms.vesselOrigin;
          let v_59 = (v_9 - v_58.xy);
          let v_60 = vec2<f32>(-(WaterFsUniforms.vesselOrigin.w), WaterFsUniforms.vesselOrigin.z);
          let v_61 = v_58.zw;
          let v_62 = dot(v_59, v_61);
          let v_63 = WaterFsUniforms.vesselMotion.x;
          let v_64 = (v_62 / v_63);
          let v_65 = (v_56 - v_64);
          var v_66 : bool;
          if (!((v_64 <= 0.0f))) {
            v_66 = (v_64 >= WaterFsUniforms.vesselMotion.z);
          } else {
            v_66 = true;
          }
          var v_67 : bool;
          if (!(v_66)) {
            v_67 = (v_65 <= 0.0f);
          } else {
            v_67 = true;
          }
          var v_68 : bool;
          if (!(v_67)) {
            v_68 = (v_65 >= WaterFsUniforms.vesselMotion.w);
          } else {
            v_68 = true;
          }
          if (v_68) {
            v_55 = vec4<f32>();
            break;
          }
          let v_69 = dot(v_59, v_60);
          let v_70 = sqrt(((v_69 * v_69) + 4.0f));
          let v_71 = WaterFsUniforms.vesselShape.z;
          let v_72 = (v_70 - (v_71 * v_65));
          let v_73 = abs(v_72);
          let v_74 = WaterFsUniforms.vesselShape.w;
          if ((v_73 >= v_74)) {
            v_55 = vec4<f32>();
            break;
          }
          let v_75 = WaterFsUniforms.vesselShape.y;
          let v_76 = (v_74 * v_74);
          let v_77 = (1.0f - ((v_72 * v_72) / v_76));
          let v_78 = ((6.28318548202514648438f / v_75) * v_72);
          let v_79 = cos(v_78);
          let v_80 = (((v_79 * v_77) * v_77) * v_77);
          let v_81 = (v_77 * (v_77 * ((((-6.28318548202514648438f / v_75) * sin(v_78)) * v_77) - (((v_79 * 6.0f) * v_72) / v_76))));
          let v_82 = WaterFsUniforms.vesselMotion.z;
          let v_83 = sin(((3.14159274101257324219f * v_64) / v_82));
          let v_84 = WaterFsUniforms.vesselMotion.w;
          let v_85 = sin(((3.14159274101257324219f * v_65) / v_84));
          let v_86 = (v_83 * v_83);
          let v_87 = (v_85 * v_85);
          let v_88 = ((3.14159274101257324219f / v_82) * sin(((6.28318548202514648438f * v_64) / v_82)));
          let v_89 = (v_86 * v_87);
          let v_90 = (v_89 * v_81);
          let v_91 = ((v_61 * (((((v_88 * v_87) - (v_86 * ((3.14159274101257324219f / v_84) * sin(((6.28318548202514648438f * v_65) / v_84))))) * v_80) + (v_90 * v_71)) / v_63)) + (v_60 * ((v_90 * v_69) / v_70)));
          v_55 = (vec4<f32>((v_89 * v_80), v_91.x, v_91.y, 0.0f) * WaterFsUniforms.vesselMotion.y);
        }
      }
      let v_92 = v_55;
      var v_93 : vec4<f32>;
      var v_94 : f32;
      switch(0u) {
        default: {
          let v_95 = WaterFsUniforms.stormArea.z;
          var v_96 : bool;
          if (!((v_95 <= 0.0f))) {
            v_96 = (WaterFsUniforms.stormArea.w <= 0.0f);
          } else {
            v_96 = true;
          }
          if (v_96) {
            v_93 = vec4<f32>();
            v_94 = v_95;
            break;
          }
          let v_97 = (v_9 - WaterFsUniforms.stormArea.xy);
          let v_98 = (v_95 * v_95);
          let v_99 = (dot(v_97, v_97) / v_98);
          if ((v_99 >= 1.0f)) {
            v_93 = vec4<f32>();
            v_94 = v_95;
            break;
          }
          let v_100 = (1.0f - v_99);
          let v_101 = ((v_100 * v_100) * v_100);
          v_5 = array<vec2<f32>, 4u>(vec2<f32>(-0.27000001072883605957f, -0.31999999284744262695f), vec2<f32>(-0.37999999523162841797f, -0.25999999046325683594f), vec2<f32>(-0.15999999642372131348f, -0.30000001192092895508f), vec2<f32>(-0.46999999880790710449f, -0.18000000715255737305f));
          v_6 = array<f32, 4u>(0.80000001192092895508f, 0.40000000596046447754f, 0.21999999880790710449f, 0.11999999731779098511f);
          v_7 = array<f32, 4u>(0.0f, 1.10000002384185791016f, 2.70000004768371582031f, 4.19999980926513671875f);
          let v_102 = (dot(v_97, vec2<f32>(-0.01300000026822090149f, 0.01700000092387199402f)) - WaterFsUniforms.stormMotion.z);
          var v_103 : vec4<f32>;
          {
            var v_104 : vec4<f32>;
            v_104 = vec4<f32>();
            var v_105 : i32;
            v_105 = 0i;
            loop {
              let v_106 = v_105;
              let v_107 = v_104;
              if ((v_106 < 4i)) {
                continue;
              } else {
                v_103 = v_107;
                break;
              }

              continuing {
                let v_108 = &(v_7[v_106]);
                let v_109 = (v_102 + (*(v_108) * 0.73000001907348632812f));
                let v_110 = (0.85000002384185791016f * cos(v_109));
                let v_111 = &(v_5[v_106]);
                let v_112 = (((dot(v_97, *(v_111)) + (0.85000002384185791016f * sin(v_109))) + *(v_108)) - WaterFsUniforms.stormPhase[v_106]);
                let v_113 = (WaterFsUniforms.stormArea.w * v_6[v_106]);
                let v_114 = ((2.0f * v_112) + 0.40000000596046447754f);
                let v_115 = (v_113 * (sin(v_112) + (0.11999999731779098511f * sin(v_114))));
                let v_116 = (v_113 * (cos(v_112) + (0.23999999463558197021f * cos(v_114))));
                let v_117 = ((((v_97 * ((-6.0f * v_100) * v_100)) / vec2<f32>(v_98, v_98)) * v_115) + ((*(v_111) + (vec2<f32>(-0.01300000026822090149f, 0.01700000092387199402f) * v_110)) * (v_101 * v_116)));
                v_104 = (v_107 + vec4<f32>((v_101 * v_115), v_117.x, v_117.y, 0.0f));
                v_105 = (v_106 + 1i);
              }
            }
          }
          v_93 = v_103;
          v_94 = v_95;
        }
      }
      let v_118 = v_94;
      let v_119 = v_93;
      var v_120 : vec4<f32>;
      {
        var v_121 : vec4<f32>;
        v_121 = vec4<f32>();
        var v_122 : i32;
        v_122 = 0i;
        loop {
          var v_123 : vec4<f32>;
          let v_124 = v_122;
          let v_125 = v_121;
          if ((v_124 < 4i)) {
            let v_126 = WaterFsUniforms.radialOrigin[v_124];
            let v_127 = v_126.w;
            if ((v_127 <= 0.0f)) {
              v_123 = v_125;
              continue;
            }
            let v_128 = (v_9 - v_126.xy);
            let v_129 = length(v_128);
            let v_130 = v_126.z;
            let v_131 = (v_129 - v_130);
            let v_132 = (v_131 * 0.5f);
            if ((abs(v_132) >= 1.0f)) {
              v_123 = v_125;
              continue;
            }
            let v_133 = (1.0f - (0.25f * (v_131 * v_131)));
            let v_134 = (1.0f - (v_130 / WaterFsUniforms.radialMotion[v_124].y));
            var v_135 : vec2<f32>;
            if ((v_129 > 0.00000999999974737875f)) {
              v_135 = ((v_128 * (((((-2.0f * v_127) * v_134) * v_134) * v_132) * v_133)) / vec2<f32>(v_129, v_129));
            } else {
              v_135 = vec2<f32>();
            }
            let v_136 = v_135;
            v_123 = (v_125 + vec4<f32>(((((v_127 * v_134) * v_134) * v_133) * v_133), v_136.x, v_136.y, 0.0f));
            continue;
          } else {
            v_120 = v_125;
            break;
          }

          continuing {
            v_121 = v_123;
            v_122 = (v_124 + 1i);
          }
        }
      }
      let v_137 = v_120;
      let v_138 = WaterFsUniforms.flagsA.x;
      let v_139 = WaterFsUniforms.flagsA.z;
      let v_140 = (v_138 != 0i);
      var v_141 : vec3<f32>;
      var v_142 : vec3<f32>;
      var v_143 : f32;
      var v_144 : f32;
      var v_145 : vec3<f32>;
      if (v_140) {
        var v_146 : vec3<f32>;
        var v_147 : bool;
        switch(0u) {
          default: {
            let v_148 = (v_138 == 2i);
            if (v_148) {
              let v_149 = normalize(WaterFsUniforms.waveParameters[0i].xy);
              let v_150 = WaterFsUniforms.coastRect.z;
              var v_151 : vec2<f32>;
              var v_152 : vec2<f32>;
              var v_153 : vec2<f32>;
              var v_154 : vec2<f32>;
              if ((v_150 > 0.0f)) {
                let v_155 = clamp(((v_9 - WaterFsUniforms.coastRect.xy) * v_150), vec2<f32>(), vec2<f32>(46.99900054931640625f));
                let v_156 = vec2<u32>(v_155);
                let v_157 = fract(v_155);
                let v_158 = ((v_156.y * 48u) + v_156.x);
                let v_159 = (WaterFsUniforms.coastNodes[(v_158 / 8u)][((v_158 / 2u) % 4u)] >> ((16u * (v_158 % 2u)) & 31u));
                let v_160 = (vec2<f32>(f32((v_159 & 255u)), f32(((v_159 >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                let v_161 = (v_156 + vec2<u32>(1u, 0u));
                let v_162 = ((v_161.y * 48u) + v_161.x);
                let v_163 = (WaterFsUniforms.coastNodes[(v_162 / 8u)][((v_162 / 2u) % 4u)] >> ((16u * (v_162 % 2u)) & 31u));
                let v_164 = (vec2<f32>(f32((v_163 & 255u)), f32(((v_163 >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                let v_165 = (v_156 + vec2<u32>(0u, 1u));
                let v_166 = ((v_165.y * 48u) + v_165.x);
                let v_167 = (WaterFsUniforms.coastNodes[(v_166 / 8u)][((v_166 / 2u) % 4u)] >> ((16u * (v_166 % 2u)) & 31u));
                let v_168 = (vec2<f32>(f32((v_167 & 255u)), f32(((v_167 >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                let v_169 = (v_156 + vec2<u32>(1u));
                let v_170 = ((v_169.y * 48u) + v_169.x);
                let v_171 = (WaterFsUniforms.coastNodes[(v_170 / 8u)][((v_170 / 2u) % 4u)] >> ((16u * (v_170 % 2u)) & 31u));
                let v_172 = (vec2<f32>(f32((v_171 & 255u)), f32(((v_171 >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                let v_173 = v_157.x;
                let v_174 = vec2<f32>(v_173, v_173);
                let v_175 = v_157.y;
                let v_176 = vec2<f32>(v_175, v_175);
                let v_177 = mix(mix(v_160, v_164, v_174), mix(v_168, v_172, v_174), v_176);
                let v_178 = (mix((v_164 - v_160), (v_172 - v_168), v_176) * v_150);
                let v_179 = (mix((v_168 - v_160), (v_172 - v_164), v_174) * v_150);
                v_151 = v_177;
                v_152 = v_179;
                v_153 = v_178;
                v_154 = (v_9 + (v_149 * v_177.y));
              } else {
                v_151 = vec2<f32>(1.0f, 0.0f);
                v_152 = vec2<f32>();
                v_153 = vec2<f32>();
                v_154 = v_9;
              }
              let v_180 = v_154;
              let v_181 = v_153;
              let v_182 = v_152;
              let v_183 = v_151;
              var v_184 : vec3<f32>;
              {
                var v_185 : vec3<f32>;
                v_185 = vec3<f32>();
                var v_186 : i32;
                v_186 = 0i;
                loop {
                  let v_187 = v_186;
                  let v_188 = v_185;
                  if ((v_187 < 10i)) {
                    continue;
                  } else {
                    v_184 = v_188;
                    break;
                  }

                  continuing {
                    let v_189 = WaterFsUniforms.waveParameters[v_187];
                    let v_190 = v_189.xy;
                    let v_191 = (dot(v_190, v_180) - v_189.w);
                    let v_192 = sin(v_191);
                    let v_193 = v_189.z;
                    let v_194 = (length(v_190) * v_193);
                    let v_195 = (v_190 * ((v_193 * cos(v_191)) * (1.0f + ((2.0f * v_194) * v_192))));
                    v_185 = (v_188 + vec3<f32>((v_193 * (v_192 + (v_194 * ((v_192 * v_192) - 0.5f)))), v_195.x, v_195.y));
                    v_186 = (v_187 + 1i);
                  }
                }
              }
              let v_196 = v_184;
              let v_197 = v_196.yz;
              let v_198 = v_183.x;
              let v_199 = v_196.x;
              var v_200 : vec3<f32> = vec3<f32>(v_196.x, (((((v_197 + (vec2<f32>(v_181.y, v_182.y) * dot(v_197, v_149)))).xy * v_198) + (vec2<f32>(v_181.x, v_182.x) * v_199))).xy);
              v_200.x = (v_199 * v_198);
              v_146 = v_200;
              v_147 = v_148;
              break;
            }
            var v_201 : vec3<f32>;
            {
              var v_202 : vec3<f32>;
              v_202 = vec3<f32>();
              var v_203 : i32;
              v_203 = 0i;
              loop {
                var v_204 : vec3<f32>;
                let v_205 = v_203;
                let v_206 = v_202;
                if ((v_205 < 3i)) {
                  let v_207 = WaterFsUniforms.waveParameters[v_205];
                  var v_208 : f32;
                  if ((v_139 != 0i)) {
                    v_208 = (1.0f - smoothstep(0.64999997615814208984f, 2.5f, (length(v_207.xy) * v_10)));
                  } else {
                    v_208 = 1.0f;
                  }
                  let v_209 = v_208;
                  let v_210 = v_207.xy;
                  let v_211 = (dot(v_210, v_9) - v_207.w);
                  let v_212 = v_207.z;
                  let v_213 = (v_210 * ((v_212 * cos(v_211)) * v_209));
                  v_204 = (v_206 + vec3<f32>((v_212 * sin(v_211)), v_213.x, v_213.y));
                  continue;
                } else {
                  v_201 = v_206;
                  break;
                }

                continuing {
                  v_202 = v_204;
                  v_203 = (v_205 + 1i);
                }
              }
            }
            v_146 = v_201;
            v_147 = v_148;
          }
        }
        let v_214 = v_147;
        let v_215 = v_146;
        var v_216 : f32;
        if (v_214) {
          let v_217 = normalize(WaterFsUniforms.waveParameters[0i].xy);
          let v_218 = dot(v_215.yz, v_217);
          let v_219 = vec2<f32>(dot(v_9, v_217), dot(v_9, vec2<f32>(-(v_217.y), v_217.x)));
          let v_220 = (v_219 * vec2<f32>(0.69999998807907104492f, 0.37000000476837158203f));
          let v_221 = floor(v_220);
          let v_222 = fract(v_220);
          let v_223 = ((v_222 * v_222) * (vec2<f32>(3.0f) - (v_222 * 2.0f)));
          let v_224 = v_223.x;
          let v_225 = mix(mix(fract((sin(dot(v_221, vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_221 + vec2<f32>(1.0f, 0.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_224), mix(fract((sin(dot((v_221 + vec2<f32>(0.0f, 1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_221 + vec2<f32>(1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_224), v_223.y);
          let v_226 = (v_219 * vec2<f32>(3.09999990463256835938f, 1.79999995231628417969f));
          let v_227 = floor(v_226);
          let v_228 = fract(v_226);
          let v_229 = ((v_228 * v_228) * (vec2<f32>(3.0f) - (v_228 * 2.0f)));
          let v_230 = v_229.x;
          let v_231 = mix(mix(fract((sin(dot(v_227, vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_227 + vec2<f32>(1.0f, 0.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_230), mix(fract((sin(dot((v_227 + vec2<f32>(0.0f, 1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_227 + vec2<f32>(1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_230), v_229.y);
          let v_232 = smoothstep(0.17000000178813934326f, 0.38999998569488525391f, ((0.18000000715255737305f * (v_225 - 0.5f)) - v_218));
          let v_233 = smoothstep(0.30000001192092895508f, 0.77999997138977050781f, ((0.55000001192092895508f * v_225) + (0.44999998807907104492f * v_231)));
          v_216 = (((smoothstep(0.60000002384185791016f, 1.70000004768371582031f, v_215.x) * v_232) * v_233) * (1.0f - smoothstep(WaterFsUniforms.wavePatch.z, WaterFsUniforms.wavePatch.w, v_12)));
        } else {
          v_216 = 0.0f;
        }
        let v_234 = v_216;
        let v_235 = WaterFsUniforms.cameraPosition_crossingTime.w;
        var v_236 : vec3<f32>;
        switch(0u) {
          default: {
            let v_237 = (v_9 - WaterFsUniforms.wakeOffset_presScale_histGain.xy);
            let v_238 = (24.0f - v_237.x);
            let v_239 = (v_238 * 0.25f);
            let v_240 = (v_235 - v_239);
            let v_241 = WaterFsUniforms.detailPhase_wakeAmp_surfScale.z;
            var v_242 : bool;
            if (!((v_241 == 0.0f))) {
              v_242 = (v_239 <= 0.0f);
            } else {
              v_242 = true;
            }
            var v_243 : bool;
            if (!(v_242)) {
              v_243 = (v_239 >= 12.0f);
            } else {
              v_243 = true;
            }
            var v_244 : bool;
            if (!(v_243)) {
              v_244 = (v_240 <= 0.0f);
            } else {
              v_244 = true;
            }
            var v_245 : bool;
            if (!(v_244)) {
              v_245 = (v_240 >= 12.0f);
            } else {
              v_245 = true;
            }
            if (v_245) {
              v_236 = vec3<f32>();
              break;
            }
            let v_246 = (v_237.y + 8.0f);
            let v_247 = sqrt(((v_246 * v_246) + 0.25f));
            let v_248 = (v_247 - (2.40000009536743164062f * v_240));
            if ((abs(v_248) >= 5.0f)) {
              v_236 = vec3<f32>();
              break;
            }
            let v_249 = (1.0f - ((v_248 * v_248) * 0.03999999910593032837f));
            let v_250 = (1.04719758033752441406f * v_248);
            let v_251 = sin(v_250);
            let v_252 = (((v_251 * v_249) * v_249) * v_249);
            let v_253 = (v_249 * (v_249 * (((1.04719758033752441406f * cos(v_250)) * v_249) - (((v_251 * 6.0f) * v_248) * 0.03999999910593032837f))));
            let v_254 = sin((v_238 * 0.06544984877109527588f));
            let v_255 = sin((v_240 * 0.26179939508438110352f));
            let v_256 = (v_254 * v_254);
            let v_257 = (v_255 * v_255);
            let v_258 = (0.26179939508438110352f * sin((v_238 * 0.13089969754219055176f)));
            let v_259 = (v_256 * v_257);
            let v_260 = (v_259 * v_253);
            v_236 = (vec3<f32>((v_259 * v_252), (((((v_258 * v_257) - (v_256 * (0.26179939508438110352f * sin((v_240 * 0.52359879016876220703f))))) * v_252) + (v_260 * 2.40000009536743164062f)) * -0.25f), ((v_260 * v_246) / v_247)) * v_241);
          }
        }
        let v_261 = v_236;
        var v_262 : f32;
        var v_263 : vec3<f32>;
        var v_264 : i32;
        switch(0u) {
          default: {
            let v_265 = WaterFsUniforms.flagsD.x;
            if ((v_265 != 0i)) {
              var v_266 : f32;
              var v_267 : vec3<f32>;
              switch(0u) {
                default: {
                  let v_268 = textureDimensions(objectWakeData, 0i);
                  let v_269 = vec2<f32>(f32(v_268.x), f32(v_268.y));
                  if ((WaterFsUniforms.flagsD.w != 0i)) {
                    let v_270 = ((v_9 - WaterFsUniforms.stampRect.xy) * WaterFsUniforms.stampRect.z);
                    let v_271 = v_270.x;
                    let v_272 = WaterFsUniforms.stampRect.w;
                    var v_273 : bool;
                    if ((v_271 >= v_272)) {
                      v_273 = (v_270.y >= v_272);
                    } else {
                      v_273 = false;
                    }
                    var v_274 : bool;
                    if (v_273) {
                      v_274 = (v_271 <= (1.0f - v_272));
                    } else {
                      v_274 = false;
                    }
                    var v_275 : bool;
                    if (v_274) {
                      v_275 = (v_270.y <= (1.0f - v_272));
                    } else {
                      v_275 = false;
                    }
                    if (v_275) {
                      let v_276 = textureSampleLevel(stampField, stampFieldSmp, v_270, 0.0f);
                      v_266 = v_276.w;
                      v_267 = v_276.xyz;
                      break;
                    }
                    let v_277 = WaterFsUniforms.flagsE.x;
                    var v_278 : f32;
                    var v_279 : vec3<f32>;
                    {
                      var v_280 : vec3<f32>;
                      v_280 = vec3<f32>();
                      var v_281 : f32;
                      v_281 = 0.0f;
                      var v_282 : i32;
                      v_282 = 0i;
                      loop {
                        var v_283 : vec3<f32>;
                        var v_284 : f32;
                        let v_285 = v_282;
                        let v_286 = v_281;
                        let v_287 = v_280;
                        if ((v_285 < 256i)) {
                          if ((v_285 >= v_277)) {
                            v_278 = v_286;
                            v_279 = v_287;
                            break;
                          }
                          let v_288 = i32((textureSampleLevel(objectWakeData, objectWakeSmp, ((vec2<f32>(f32(v_285), 2.0f) + vec2<f32>(0.5f)) / v_269), 0.0f).x + 0.5f));
                          let v_289 = f32(v_288);
                          let v_290 = textureSampleLevel(objectWakeData, objectWakeSmp, ((vec2<f32>(v_289, 0.0f) + vec2<f32>(0.5f)) / v_269), 0.0f);
                          let v_291 = textureSampleLevel(objectWakeData, objectWakeSmp, ((vec2<f32>(v_289, 1.0f) + vec2<f32>(0.5f)) / v_269), 0.0f);
                          var v_292 : bool;
                          if ((v_288 >= WaterFsUniforms.flagsD.z)) {
                            v_292 = (WaterFsUniforms.objectLives_reflTexel.y > 0.0f);
                          } else {
                            v_292 = false;
                          }
                          var v_293 : f32;
                          if (v_292) {
                            v_293 = WaterFsUniforms.objectLives_reflTexel.y;
                          } else {
                            v_293 = WaterFsUniforms.objectLives_reflTexel.x;
                          }
                          let v_294 = v_293;
                          var v_295 : f32;
                          var v_296 : vec3<f32>;
                          switch(0u) {
                            default: {
                              let v_297 = (v_9 - v_290.xy);
                              let v_298 = v_290.zw;
                              let v_299 = dot(v_297, v_298);
                              let v_300 = v_291.x;
                              if ((abs(v_299) >= v_300)) {
                                v_295 = v_286;
                                v_296 = vec3<f32>();
                                break;
                              }
                              let v_301 = vec2<f32>(-(v_290.w), v_290.z);
                              let v_302 = dot(v_297, v_301);
                              let v_303 = sqrt(((v_302 * v_302) + 0.25f));
                              let v_304 = v_291.y;
                              let v_305 = v_291.w;
                              let v_306 = (v_304 - (v_299 * v_305));
                              let v_307 = ((v_303 - 0.89999997615814208984f) - (2.40000009536743164062f * v_306));
                              var v_308 : bool;
                              if (!((v_307 <= -7.0f))) {
                                v_308 = (v_307 >= 2.0f);
                              } else {
                                v_308 = true;
                              }
                              if (v_308) {
                                v_295 = v_286;
                                v_296 = vec3<f32>();
                                break;
                              }
                              let v_309 = (0.25f + (0.25f * step(0.0f, v_307)));
                              let v_310 = (v_307 * v_307);
                              let v_311 = max(0.0f, (1.0f - ((v_310 * v_309) * v_309)));
                              let v_312 = (v_307 + 4.5f);
                              let v_313 = max(0.0f, (1.0f - ((v_312 * v_312) * 0.15999999642372131348f)));
                              let v_314 = (((v_311 * v_311) * v_311) - (((0.28000000119209289551f * v_313) * v_313) * v_313));
                              let v_315 = clamp((v_306 * 1.53846156597137451172f), 0.0f, 1.0f);
                              let v_316 = (0.25f * v_294);
                              let v_317 = clamp(((v_306 - ((0.75f * v_294) - (v_300 * v_305))) / v_316), 0.0f, 1.0f);
                              let v_318 = ((v_315 * v_315) * (3.0f - (2.0f * v_315)));
                              let v_319 = (1.0f - ((v_317 * v_317) * (3.0f - (2.0f * v_317))));
                              let v_320 = smoothstep(0.0f, 0.30000001192092895508f, v_304);
                              let v_321 = ((v_320 * v_318) * v_319);
                              let v_322 = (1.57079637050628662109f * (v_299 / v_300));
                              let v_323 = cos(v_322);
                              let v_324 = (v_323 * v_323);
                              let v_325 = ((((v_298 * ((((-3.14159274101257324219f / v_300) * v_323) * sin(v_322)) * v_314)) + (((v_301 * (v_302 / v_303)) + (v_298 * (2.40000009536743164062f * v_305))) * (v_324 * ((((((-6.0f * v_307) * v_309) * v_309) * v_311) * v_311) + (((v_312 * 0.26879999041557312012f) * v_313) * v_313))))) * v_321) - (v_298 * (((v_305 * v_324) * v_314) * (v_320 * (((((6.0f * v_315) * (1.0f - v_315)) * 1.53846156597137451172f) * v_319) - ((((v_318 * 6.0f) * v_317) * (1.0f - v_317)) / v_316))))));
                              let v_326 = max(0.0f, (1.0f - (v_310 * 4.93827152252197265625f)));
                              let v_327 = ((0.55000001192092895508f + (0.22499999403953552246f * sin(((2.29999995231628417969f * v_299) + (3.0f * v_306))))) + (0.22499999403953552246f * sin(((5.09999990463256835938f * v_299) - (4.19999980926513671875f * v_306)))));
                              let v_328 = v_291.z;
                              v_295 = (v_286 + ((((((clamp((v_328 * 0.55555558204650878906f), 0.0f, 1.0f) * v_324) * v_321) * v_326) * v_326) * v_326) * v_327));
                              v_296 = (vec3<f32>(((v_321 * v_324) * v_314), v_325.x, v_325.y) * v_328);
                            }
                          }
                          let v_329 = v_296;
                          let v_330 = v_295;
                          v_283 = (v_287 + v_329);
                          v_284 = v_330;
                          continue;
                        } else {
                          v_278 = v_286;
                          v_279 = v_287;
                          break;
                        }

                        continuing {
                          let v_331 = v_284;
                          v_280 = v_283;
                          v_281 = v_331;
                          v_282 = (v_285 + 1i);
                        }
                      }
                    }
                    let v_332 = v_279;
                    v_266 = v_278;
                    v_267 = v_332;
                    break;
                  }
                  let v_333 = WaterFsUniforms.flagsD.y;
                  var v_334 : f32;
                  var v_335 : vec3<f32>;
                  {
                    var v_336 : vec3<f32>;
                    v_336 = vec3<f32>();
                    var v_337 : f32;
                    v_337 = 0.0f;
                    var v_338 : i32;
                    v_338 = 0i;
                    loop {
                      var v_339 : vec3<f32>;
                      var v_340 : f32;
                      let v_341 = v_338;
                      let v_342 = v_337;
                      let v_343 = v_336;
                      if ((v_341 < 256i)) {
                        if ((v_341 >= v_333)) {
                          v_334 = v_342;
                          v_335 = v_343;
                          break;
                        }
                        let v_344 = f32(v_341);
                        let v_345 = textureSampleLevel(objectWakeData, objectWakeSmp, ((vec2<f32>(v_344, 0.0f) + vec2<f32>(0.5f)) / v_269), 0.0f);
                        let v_346 = textureSampleLevel(objectWakeData, objectWakeSmp, ((vec2<f32>(v_344, 1.0f) + vec2<f32>(0.5f)) / v_269), 0.0f);
                        var v_347 : bool;
                        if ((v_341 >= WaterFsUniforms.flagsD.z)) {
                          v_347 = (WaterFsUniforms.objectLives_reflTexel.y > 0.0f);
                        } else {
                          v_347 = false;
                        }
                        var v_348 : f32;
                        if (v_347) {
                          v_348 = WaterFsUniforms.objectLives_reflTexel.y;
                        } else {
                          v_348 = WaterFsUniforms.objectLives_reflTexel.x;
                        }
                        let v_349 = v_348;
                        var v_350 : f32;
                        var v_351 : vec3<f32>;
                        switch(0u) {
                          default: {
                            let v_352 = (v_9 - v_345.xy);
                            let v_353 = v_345.zw;
                            let v_354 = dot(v_352, v_353);
                            let v_355 = v_346.x;
                            if ((abs(v_354) >= v_355)) {
                              v_350 = v_342;
                              v_351 = vec3<f32>();
                              break;
                            }
                            let v_356 = vec2<f32>(-(v_345.w), v_345.z);
                            let v_357 = dot(v_352, v_356);
                            let v_358 = sqrt(((v_357 * v_357) + 0.25f));
                            let v_359 = v_346.y;
                            let v_360 = v_346.w;
                            let v_361 = (v_359 - (v_354 * v_360));
                            let v_362 = ((v_358 - 0.89999997615814208984f) - (2.40000009536743164062f * v_361));
                            var v_363 : bool;
                            if (!((v_362 <= -7.0f))) {
                              v_363 = (v_362 >= 2.0f);
                            } else {
                              v_363 = true;
                            }
                            if (v_363) {
                              v_350 = v_342;
                              v_351 = vec3<f32>();
                              break;
                            }
                            let v_364 = (0.25f + (0.25f * step(0.0f, v_362)));
                            let v_365 = (v_362 * v_362);
                            let v_366 = max(0.0f, (1.0f - ((v_365 * v_364) * v_364)));
                            let v_367 = (v_362 + 4.5f);
                            let v_368 = max(0.0f, (1.0f - ((v_367 * v_367) * 0.15999999642372131348f)));
                            let v_369 = (((v_366 * v_366) * v_366) - (((0.28000000119209289551f * v_368) * v_368) * v_368));
                            let v_370 = clamp((v_361 * 1.53846156597137451172f), 0.0f, 1.0f);
                            let v_371 = (0.25f * v_349);
                            let v_372 = clamp(((v_361 - ((0.75f * v_349) - (v_355 * v_360))) / v_371), 0.0f, 1.0f);
                            let v_373 = ((v_370 * v_370) * (3.0f - (2.0f * v_370)));
                            let v_374 = (1.0f - ((v_372 * v_372) * (3.0f - (2.0f * v_372))));
                            let v_375 = smoothstep(0.0f, 0.30000001192092895508f, v_359);
                            let v_376 = ((v_375 * v_373) * v_374);
                            let v_377 = (1.57079637050628662109f * (v_354 / v_355));
                            let v_378 = cos(v_377);
                            let v_379 = (v_378 * v_378);
                            let v_380 = ((((v_353 * ((((-3.14159274101257324219f / v_355) * v_378) * sin(v_377)) * v_369)) + (((v_356 * (v_357 / v_358)) + (v_353 * (2.40000009536743164062f * v_360))) * (v_379 * ((((((-6.0f * v_362) * v_364) * v_364) * v_366) * v_366) + (((v_367 * 0.26879999041557312012f) * v_368) * v_368))))) * v_376) - (v_353 * (((v_360 * v_379) * v_369) * (v_375 * (((((6.0f * v_370) * (1.0f - v_370)) * 1.53846156597137451172f) * v_374) - ((((v_373 * 6.0f) * v_372) * (1.0f - v_372)) / v_371))))));
                            let v_381 = max(0.0f, (1.0f - (v_365 * 4.93827152252197265625f)));
                            let v_382 = ((0.55000001192092895508f + (0.22499999403953552246f * sin(((2.29999995231628417969f * v_354) + (3.0f * v_361))))) + (0.22499999403953552246f * sin(((5.09999990463256835938f * v_354) - (4.19999980926513671875f * v_361)))));
                            let v_383 = v_346.z;
                            v_350 = (v_342 + ((((((clamp((v_383 * 0.55555558204650878906f), 0.0f, 1.0f) * v_379) * v_376) * v_381) * v_381) * v_381) * v_382));
                            v_351 = (vec3<f32>(((v_376 * v_379) * v_369), v_380.x, v_380.y) * v_383);
                          }
                        }
                        let v_384 = v_351;
                        let v_385 = v_350;
                        v_339 = (v_343 + v_384);
                        v_340 = v_385;
                        continue;
                      } else {
                        v_334 = v_342;
                        v_335 = v_343;
                        break;
                      }

                      continuing {
                        let v_386 = v_340;
                        v_336 = v_339;
                        v_337 = v_386;
                        v_338 = (v_341 + 1i);
                      }
                    }
                  }
                  let v_387 = v_335;
                  v_266 = v_334;
                  v_267 = v_387;
                }
              }
              let v_388 = v_267;
              v_262 = v_266;
              v_263 = v_388;
              v_264 = v_265;
              break;
            }
            let v_389 = min(WaterFsUniforms.flagsD.y, 64i);
            var v_390 : f32;
            var v_391 : f32;
            var v_392 : vec2<f32>;
            var v_393 : vec2<f32>;
            {
              var v_394 : f32;
              v_394 = 0.0f;
              var v_395 : vec2<f32>;
              v_395 = vec2<f32>();
              var v_396 : vec2<f32>;
              v_396 = vec2<f32>();
              var v_397 : f32;
              v_397 = 0.0f;
              var v_398 : i32;
              v_398 = 0i;
              loop {
                var v_399 : f32;
                var v_400 : vec2<f32>;
                var v_401 : vec2<f32>;
                var v_402 : f32;
                let v_403 = v_398;
                let v_404 = v_397;
                let v_405 = v_396;
                let v_406 = v_395;
                let v_407 = v_394;
                if ((v_403 < v_389)) {
                  let v_408 = WaterFsLegacyWakes.playerWakeOrigins[v_403];
                  let v_409 = WaterFsLegacyWakes.playerWakeParameters[v_403];
                  let v_410 = (v_9 - v_408.xy);
                  let v_411 = v_408.zw;
                  let v_412 = vec2<f32>(-(v_408.w), v_408.z);
                  let v_413 = dot(v_410, v_411);
                  let v_414 = v_409.x;
                  if ((abs(v_413) >= v_414)) {
                    v_399 = v_407;
                    v_400 = v_406;
                    v_401 = v_405;
                    v_402 = v_404;
                    continue;
                  }
                  let v_415 = v_409.w;
                  let v_416 = (v_409.y - (v_413 * v_415));
                  var v_417 : bool;
                  if (!((v_416 <= 0.40000000596046447754f))) {
                    v_417 = (v_416 >= 20.0f);
                  } else {
                    v_417 = true;
                  }
                  if (v_417) {
                    v_399 = v_407;
                    v_400 = v_406;
                    v_401 = v_405;
                    v_402 = v_404;
                    continue;
                  }
                  let v_418 = dot(v_410, v_412);
                  let v_419 = sqrt(((v_418 * v_418) + 0.25f));
                  let v_420 = ((v_419 - 0.89999997615814208984f) - (1.60000002384185791016f * v_416));
                  if ((abs(v_420) >= 4.5f)) {
                    v_399 = v_407;
                    v_400 = v_406;
                    v_401 = v_405;
                    v_402 = v_404;
                    continue;
                  }
                  let v_421 = (v_414 * v_414);
                  let v_422 = (1.0f - ((v_413 * v_413) / v_421));
                  let v_423 = (1.0f - ((v_420 * v_420) * 0.04938271641731262207f));
                  let v_424 = ((v_422 * v_422) * v_422);
                  let v_425 = ((v_423 * v_423) * v_423);
                  let v_426 = (-(v_411) * v_415);
                  let v_427 = ((v_412 * (v_418 / v_419)) - (v_426 * 1.60000002384185791016f));
                  let v_428 = (v_424 * v_425);
                  let v_429 = ((v_411 * (((((-6.0f * v_413) / v_421) * v_422) * v_422) * v_425)) + (v_427 * (v_424 * (((v_420 * -0.29629629850387573242f) * v_423) * v_423))));
                  let v_430 = clamp((v_416 - 0.40000000596046447754f), 0.0f, 1.0f);
                  let v_431 = clamp(((v_416 - 14.0f) * 0.16666667163372039795f), 0.0f, 1.0f);
                  let v_432 = ((v_430 * v_430) * (3.0f - (2.0f * v_430)));
                  let v_433 = (1.0f - ((v_431 * v_431) * (3.0f - (2.0f * v_431))));
                  let v_434 = (v_432 * v_433);
                  let v_435 = (1.04719758033752441406f * (v_420 - (1.39999997615814208984f * v_416)));
                  let v_436 = sin(v_435);
                  let v_437 = v_409.z;
                  let v_438 = ((v_437 * v_434) * v_436);
                  let v_439 = (v_405 + ((v_429 * v_438) + ((((v_426 * (((((6.0f * v_430) * (1.0f - v_430)) * v_433) - ((v_432 * v_431) * (1.0f - v_431))) * v_436)) + ((v_427 - (v_426 * 1.39999997615814208984f)) * (v_434 * (1.04719758033752441406f * cos(v_435))))) * v_437) * v_428)));
                  v_399 = (v_407 + (v_428 * v_438));
                  v_400 = (v_406 + v_429);
                  v_401 = v_439;
                  v_402 = (v_404 + v_428);
                  continue;
                } else {
                  v_390 = v_404;
                  v_391 = v_407;
                  v_392 = v_406;
                  v_393 = v_405;
                  break;
                }

                continuing {
                  let v_440 = v_402;
                  let v_441 = v_401;
                  let v_442 = v_400;
                  v_394 = v_399;
                  v_395 = v_442;
                  v_396 = v_441;
                  v_397 = v_440;
                  v_398 = (v_403 + 1i);
                }
              }
            }
            let v_443 = v_393;
            let v_444 = v_392;
            let v_445 = v_391;
            let v_446 = v_390;
            let v_447 = (1.0f + (v_446 * v_446));
            let v_448 = sqrt(v_447);
            let v_449 = (v_443 - (v_444 * ((v_445 * v_446) / v_447)));
            v_262 = 0.0f;
            v_263 = (vec3<f32>(v_445, v_449.x, v_449.y) / vec3<f32>(v_448, v_448, v_448));
            v_264 = v_265;
          }
        }
        let v_450 = v_264;
        let v_451 = v_263;
        let v_452 = v_262;
        let v_453 = ((((v_261 + v_451) + v_92.xyz) + v_119.xyz) + v_137.xyz);
        let v_454 = (v_215.yz + v_453.yz);
        var v_455 : vec2<f32>;
        if ((v_13 != 0i)) {
          let v_456 = WaterFsUniforms.wavePatch.w;
          let v_457 = WaterFsUniforms.wavePatch.z;
          let v_458 = (v_456 - v_457);
          let v_459 = clamp(((v_12 - v_457) / v_458), 0.0f, 1.0f);
          let v_460 = max(v_12, 0.00100000004749745131f);
          v_455 = ((v_454 * (1.0f - ((v_459 * v_459) * (3.0f - (2.0f * v_459))))) + (((v_11 * (((-6.0f * v_459) * (1.0f - v_459)) / v_458)) / vec2<f32>(v_460, v_460)) * (v_215.x + v_453.x)));
        } else {
          v_455 = v_454;
        }
        let v_461 = v_455;
        var v_462 : bool;
        if ((v_139 != 0i)) {
          v_462 = (v_450 == 0i);
        } else {
          v_462 = false;
        }
        var v_463 : vec2<f32>;
        if (v_462) {
          v_463 = (v_461 * mix(0.55000001192092895508f, 1.0f, v_35));
        } else {
          v_463 = v_461;
        }
        let v_464 = v_463;
        let v_465 = normalize(vec3<f32>(-(v_464.x), 1.0f, -(v_464.y)));
        let v_466 = (v_17 * (vec3<f32>(0.77999997138977050781f, 0.93999999761581420898f, 1.0f) * (0.94999998807907104492f + (0.34999999403953552246f * dot(v_465.xz, vec2<f32>(0.69999998807907104492f))))));
        v_141 = v_453;
        v_142 = v_465;
        v_143 = v_234;
        v_144 = v_452;
        v_145 = v_466;
      } else {
        v_141 = vec3<f32>();
        v_142 = v_18;
        v_143 = 0.0f;
        v_144 = 0.0f;
        v_145 = (v_17 * vec3<f32>(0.72000002861022949219f, 0.89999997615814208984f, 1.0f));
      }
      let v_467 = v_145;
      let v_468 = v_144;
      let v_469 = v_143;
      let v_470 = v_142;
      let v_471 = v_141;
      let v_472 = (v_139 != 0i);
      var v_473 : vec3<f32>;
      var v_474 : vec3<f32>;
      if (v_472) {
        var v_475 : vec2<f32>;
        var v_476 : vec2<f32>;
        if ((v_138 == 2i)) {
          let v_477 = normalize(WaterFsUniforms.waveParameters[0i].xy);
          let v_478 = normalize((v_477 + (vec2<f32>(v_477.y, -(v_477.x)) * 0.15999999642372131348f)));
          v_475 = v_477;
          v_476 = v_478;
        } else {
          v_475 = vec2<f32>(-0.60000002384185791016f, -0.80000001192092895508f);
          v_476 = vec2<f32>(0.80000001192092895508f, -0.60000002384185791016f);
        }
        let v_479 = v_476;
        let v_480 = v_475;
        let v_481 = ((dot(v_480, v_9) * 1.64999997615814208984f) - WaterFsUniforms.detailPhase_wakeAmp_surfScale.x);
        let v_482 = ((dot(v_479, v_9) * 3.70000004768371582031f) - WaterFsUniforms.detailPhase_wakeAmp_surfScale.y);
        let v_483 = (v_470.xz + (((((v_480 * cos(v_481)) * (1.0f - smoothstep(0.64999997615814208984f, 2.5f, (1.64999997615814208984f * v_10)))) + (((v_479 * cos(v_482)) * 0.44999998807907104492f) * (1.0f - smoothstep(0.64999997615814208984f, 2.5f, (3.70000004768371582031f * v_10))))) * mix(0.00400000018998980522f, 0.03500000014901161194f, v_35)) * (1.0f + (1.20000004768371582031f * v_54))));
        let v_484 = normalize(vec3<f32>(v_483.x, v_470.y, v_483.y));
        let v_485 = (v_467 * mix(vec3<f32>(0.97000002861022949219f, 1.00999999046325683594f, 1.0f), vec3<f32>(1.03999996185302734375f, 1.07000005245208740234f, 0.98000001907348632812f), vec3<f32>(v_35, v_35, v_35)));
        let v_486 = ((1.0f - smoothstep(0.80000001192092895508f, 2.0f, v_29.y)) * v_30);
        let v_487 = ((1.0f - smoothstep(0.5f, 4.0f, v_29.x)) * v_30);
        let v_488 = (0.34999999403953552246f * v_486);
        let v_489 = ((mix(v_485, ((v_485 * vec3<f32>(1.05999994277954101562f, 1.10000002384185791016f, 1.0f)) + vec3<f32>(0.01999999955296516418f, 0.02999999932944774628f, 0.00999999977648258209f)), vec3<f32>(v_488, v_488, v_488)) * (1.0f + (0.05999999865889549255f * v_487))) * (1.0f - (0.14000000059604644775f * v_54)));
        v_473 = v_484;
        v_474 = v_489;
      } else {
        v_473 = v_470;
        v_474 = v_467;
      }
      let v_490 = v_474;
      let v_491 = v_473;
      var v_492 : f32;
      var v_493 : vec2<f32>;
      var v_494 : i32;
      switch(0u) {
        default: {
          let v_495 = WaterFsUniforms.flagsE.y;
          if ((v_495 == 0i)) {
            v_492 = 0.0f;
            v_493 = vec2<f32>();
            v_494 = v_495;
            break;
          }
          let v_496 = (v_9 - WaterFsUniforms.historyRect.xy);
          let v_497 = WaterFsUniforms.historyRect.z;
          let v_498 = (v_496 * v_497);
          let v_499 = (min(v_498, (vec2<f32>(1.0f) - v_498)) * (1.0f / v_497));
          let v_500 = smoothstep(0.0f, WaterFsUniforms.historyRect.w, min(v_499.x, v_499.y));
          if ((v_500 <= 0.0f)) {
            v_492 = 0.0f;
            v_493 = vec2<f32>();
            v_494 = v_495;
            break;
          }
          let v_501 = max(f32(textureDimensions(historyField, 0i).x), 1.0f);
          let v_502 = (1.0f / v_501);
          let v_503 = textureSampleLevel(historyField, historyFieldSmp, v_498, 0.0f);
          let v_504 = vec2<f32>(v_502, 0.0f);
          let v_505 = textureSampleLevel(historyField, historyFieldSmp, (v_498 + v_504), 0.0f).y;
          let v_506 = WaterFsUniforms.historyDecode.x;
          let v_507 = WaterFsUniforms.historyDecode.y;
          let v_508 = (textureSampleLevel(historyField, historyFieldSmp, (v_498 - v_504), 0.0f).y - v_506);
          let v_509 = vec2<f32>(0.0f, v_502);
          let v_510 = (textureSampleLevel(historyField, historyFieldSmp, (v_498 + v_509), 0.0f).y - v_506);
          let v_511 = (textureSampleLevel(historyField, historyFieldSmp, (v_498 - v_509), 0.0f).y - v_506);
          let v_512 = dot(v_9, vec2<f32>(-0.60000002384185791016f, -0.80000001192092895508f));
          let v_513 = dot(v_9, vec2<f32>(0.80000001192092895508f, -0.60000002384185791016f));
          let v_514 = ((0.25f * sin((((v_513 * 3.40000009536743164062f) + (1.60000002384185791016f * sin((v_512 * 0.44999998807907104492f)))) + (0.80000001192092895508f * sin(((v_512 * 1.29999995231628417969f) + (v_513 * 0.69999998807907104492f))))))) * (0.60000002384185791016f + (0.40000000596046447754f * sin(((v_512 * 0.89999997615814208984f) + (2.0f * sin((v_513 * 1.10000002384185791016f))))))));
          let v_515 = (v_500 * smoothstep((v_514 + 0.30000001192092895508f), (v_514 + 0.64999997615814208984f), v_503.x));
          let v_516 = (1.0f - smoothstep(0.34999999403953552246f, 0.89999997615814208984f, v_10));
          let v_517 = (2.0f / (v_501 * v_497));
          let v_518 = ((((vec2<f32>((v_507 * ((v_505 - v_506) - v_508)), (v_507 * (v_510 - v_511))) / vec2<f32>(v_517, v_517)) * WaterFsUniforms.wakeOffset_presScale_histGain.w) * v_500) * v_516);
          v_492 = v_515;
          v_493 = v_518;
          v_494 = v_495;
        }
      }
      let v_519 = v_494;
      let v_520 = v_493;
      let v_521 = v_492;
      var v_522 : f32;
      if (v_472) {
        v_522 = mix(1.25f, 0.85000002384185791016f, v_35);
      } else {
        v_522 = 1.0f;
      }
      let v_523 = (v_520 * v_522);
      var v_524 : vec3<f32>;
      var v_525 : vec3<f32>;
      if ((v_519 != 0i)) {
        let v_526 = v_491.y;
        let v_527 = normalize(vec3<f32>((v_491.x - (v_523.x * v_526)), v_526, (v_491.z - (v_523.y * v_526))));
        let v_528 = (v_490 * (1.0f + (0.34999999403953552246f * dot(v_523, vec2<f32>(0.69999998807907104492f)))));
        v_524 = v_527;
        v_525 = v_528;
      } else {
        v_524 = v_491;
        v_525 = v_490;
      }
      let v_529 = v_525;
      let v_530 = v_524;
      let v_531 = (WaterFsUniforms.flagsC.y != 0i);
      var v_532 : vec3<f32>;
      var v_533 : vec3<f32>;
      if (v_531) {
        let v_534 = max(f32(textureDimensions(nordicTile, 0i).x), 1.0f);
        let v_535 = vec2<f32>(v_534, v_534);
        let v_536 = (((v_9 * vec2<f32>(0.28000000119209289551f, 0.18000000715255737305f)) - WaterFsUniforms.shoreFoam_gustOffset.zw) / v_535);
        let v_537 = smoothstep(0.20000000298023223877f, 0.69999998807907104492f, textureSampleLevel(nordicTile, nordicTileSmp, v_536, 0.0f).z);
        var v_538 : vec2<f32>;
        var v_539 : vec2<f32>;
        var v_540 : vec2<f32>;
        var v_541 : vec2<f32>;
        if ((v_138 == 2i)) {
          let v_542 = normalize(WaterFsUniforms.waveParameters[0i].xy);
          let v_543 = vec2<f32>(-(v_542.y), v_542.x);
          let v_544 = normalize((v_542 + (v_543 * 0.14000000059604644775f)));
          let v_545 = normalize((v_542 - (v_543 * 0.18000000715255737305f)));
          v_538 = v_542;
          v_539 = v_542;
          v_540 = v_545;
          v_541 = v_544;
        } else {
          v_538 = vec2<f32>(0.28000000119209289551f, 0.95999997854232788086f);
          v_539 = vec2<f32>(0.05999999865889549255f, 0.99800002574920654297f);
          v_540 = vec2<f32>(0.70999997854232788086f, 0.70399999618530273438f);
          v_541 = vec2<f32>(-0.81999999284744262695f, 0.57200002670288085938f);
        }
        let v_546 = v_541;
        let v_547 = v_540;
        let v_548 = v_539;
        let v_549 = v_538;
        let v_550 = WaterFsUniforms.nordicPhase.x;
        let v_551 = vec2<f32>(v_549.y, -(v_549.x));
        let v_552 = ((vec2<f32>((0.63999998569488525391f * dot(v_9, v_551)), dot(v_9, v_549)) * 4.0f) - vec2<f32>(0.0f, v_550));
        let v_553 = log2(max(1.0f, (v_10 * 4.0f)));
        let v_554 = (textureSampleLevel(nordicTile, nordicTileSmp, (v_552 / v_535), v_553).xy - vec2<f32>(0.50196081399917602539f));
        let v_555 = WaterFsUniforms.nordicPhase.y;
        let v_556 = vec2<f32>(v_546.y, -(v_546.x));
        let v_557 = ((vec2<f32>((0.63999998569488525391f * dot(v_9, v_556)), dot(v_9, v_546)) * 10.0f) - vec2<f32>(0.0f, v_555));
        let v_558 = log2(max(1.0f, (v_10 * 10.0f)));
        let v_559 = (textureSampleLevel(nordicTile, nordicTileSmp, (v_557 / v_535), v_558).xy - vec2<f32>(0.50196081399917602539f));
        let v_560 = WaterFsUniforms.nordicPhase.z;
        let v_561 = vec2<f32>(v_547.y, -(v_547.x));
        let v_562 = ((vec2<f32>((0.63999998569488525391f * dot(v_9, v_561)), dot(v_9, v_547)) * 17.0f) - vec2<f32>(0.0f, v_560));
        let v_563 = log2(max(1.0f, (v_10 * 17.0f)));
        let v_564 = (textureSampleLevel(nordicTile, nordicTileSmp, (v_562 / v_535), v_563).xy - vec2<f32>(0.50196081399917602539f));
        let v_565 = WaterFsUniforms.nordicPhase.w;
        let v_566 = vec2<f32>(v_548.y, -(v_548.x));
        let v_567 = ((vec2<f32>((0.63999998569488525391f * dot(v_9, v_566)), dot(v_9, v_548)) * 32.0f) - vec2<f32>(0.0f, v_565));
        let v_568 = log2(max(1.0f, (v_10 * 32.0f)));
        let v_569 = (textureSampleLevel(nordicTile, nordicTileSmp, (v_567 / v_535), v_568).xy - vec2<f32>(0.50196081399917602539f));
        let v_570 = (((((v_551 * (0.63999998569488525391f * v_554.x)) + (v_549 * v_554.y)) + ((((v_556 * (0.63999998569488525391f * v_559.x)) + (v_546 * v_559.y)) + ((v_561 * (0.63999998569488525391f * v_564.x)) + (v_547 * v_564.y))) * 0.87000000476837158203f)) + (((v_566 * (0.63999998569488525391f * v_569.x)) + (v_548 * v_569.y)) * 0.55000001192092895508f)) * (0.31999999284744262695f + (0.75999999046325683594f * v_537)));
        let v_571 = WaterFsUniforms.nordicOptions.x;
        var v_572 : vec2<f32>;
        if ((v_571 == 1.0f)) {
          v_572 = (v_570 * 0.5f);
        } else {
          v_572 = v_570;
        }
        let v_573 = v_572;
        var v_574 : vec2<f32>;
        if ((v_571 == 2.0f)) {
          v_574 = (v_573 * 1.5f);
        } else {
          v_574 = v_573;
        }
        let v_575 = v_574;
        var v_576 : vec2<f32>;
        if (v_472) {
          v_576 = (v_575 * mix(0.44999998807907104492f, 1.0f, v_35));
        } else {
          v_576 = v_575;
        }
        let v_577 = v_576;
        let v_578 = normalize((v_530 - (vec3<f32>(v_577.x, 0.0f, v_577.y) * v_530.y)));
        let v_579 = WaterFsUniforms.nordicOptions.z;
        let v_580 = (v_579 == 1.0f);
        let v_581 = (v_579 == 2.0f);
        let v_582 = select(select(vec3<f32>(0.02500000037252902985f, 0.28999999165534973145f, 0.36000001430511474609f), vec3<f32>(0.04500000178813934326f, 0.25f, 0.43999999761581420898f), vec3<bool>(v_580, v_580, v_580)), vec3<f32>(0.05000000074505805969f, 0.33000001311302185059f, 0.28999999165534973145f), vec3<bool>(v_581, v_581, v_581));
        var v_583 : bool;
        if (v_472) {
          v_583 = (v_28 != 0i);
        } else {
          v_583 = false;
        }
        var v_584 : vec3<f32>;
        if (v_583) {
          v_584 = (v_582 + ((vec3<f32>(0.15999999642372131348f, 0.15000000596046447754f, 0.03999999910593032837f) * exp((vec3<f32>(-1.12999999523162841797f, -0.41999998688697814941f, -0.28999999165534973145f) * v_29.y))) * v_30));
        } else {
          v_584 = v_582;
        }
        let v_585 = ((v_584 * v_16) * (1.0f + clamp(dot(v_577, vec2<f32>(0.64999997615814208984f, 1.14999997615814208984f)), -0.36000001430511474609f, 0.43999999761581420898f)));
        v_532 = v_578;
        v_533 = v_585;
      } else {
        v_532 = v_530;
        v_533 = v_529;
      }
      let v_586 = v_533;
      let v_587 = v_532;
      let v_588 = (WaterFsUniforms.cameraPosition_crossingTime.xyz - v_3);
      let v_589 = normalize(v_588);
      var v_590 : vec3<f32>;
      var v_591 : f32;
      switch(0u) {
        default: {
          let v_592 = WaterFsUniforms.highlightTint_windowLight.w;
          let v_593 = WaterFsUniforms.flagsC.z;
          var v_594 : bool;
          if ((v_593 != 0i)) {
            v_594 = (v_592 <= 0.0f);
          } else {
            v_594 = true;
          }
          if (v_594) {
            v_590 = vec3<f32>();
            v_591 = v_592;
            break;
          }
          let v_595 = textureDimensions(lightClusters, 0i);
          let v_596 = vec2<f32>(f32(v_595.x), f32(v_595.y));
          var v_597 : vec2<i32>;
          var v_598 : bool;
          switch(0u) {
            default: {
              let v_599 = (v_593 == 2i);
              if (v_599) {
                v_597 = vec2<i32>(0i, WaterFsUniforms.flagsC.w);
                v_598 = v_599;
                break;
              }
              let v_600 = WaterFsUniforms.lightClusterLayout.x;
              let v_601 = floor((v_9 / vec2<f32>(v_600, v_600)));
              let v_602 = WaterFsUniforms.lightClusterLayout.y;
              let v_603 = vec2<f32>(v_602, v_602);
              let v_604 = (v_601 - (v_603 * floor((v_601 / v_603))));
              let v_605 = (i32(WaterFsUniforms.lightClusterLayout.z) + ((i32(v_604.y) * i32(v_602)) + i32(v_604.x)));
              let v_606 = textureSampleLevel(lightClusters, lightClustersSmp, ((vec2<f32>(vec2<i32>((v_605 % 256i), (v_605 / 256i))) + vec2<f32>(0.5f)) / v_596), 0.0f);
              v_597 = vec2<i32>(i32(v_606.x), i32(v_606.y));
              v_598 = v_599;
            }
          }
          let v_607 = v_598;
          let v_608 = v_597;
          let v_609 = reflect(-(v_589), v_587);
          var v_610 : vec3<f32>;
          {
            var v_611 : vec3<f32>;
            v_611 = vec3<f32>();
            var v_612 : i32;
            v_612 = 0i;
            loop {
              var v_613 : vec3<f32>;
              let v_614 = v_612;
              let v_615 = v_611;
              if ((v_614 < v_608.y)) {
                var v_616 : i32;
                switch(0u) {
                  default: {
                    if (v_607) {
                      v_616 = v_614;
                      break;
                    }
                    let v_617 = (v_608.x + v_614);
                    let v_618 = (i32(WaterFsUniforms.lightClusterLayout.w) + (v_617 / 4i));
                    let v_619 = textureSampleLevel(lightClusters, lightClustersSmp, ((vec2<f32>(vec2<i32>((v_618 % 256i), (v_618 / 256i))) + vec2<f32>(0.5f)) / v_596), 0.0f);
                    let v_620 = (v_617 % 4i);
                    if ((v_620 == 0i)) {
                      v_616 = i32(v_619.x);
                      break;
                    }
                    if ((v_620 == 1i)) {
                      v_616 = i32(v_619.y);
                      break;
                    }
                    if ((v_620 == 2i)) {
                      v_616 = i32(v_619.z);
                      break;
                    }
                    v_616 = i32(v_619.w);
                  }
                }
                let v_621 = (v_616 * 4i);
                let v_622 = textureSampleLevel(lightClusters, lightClustersSmp, ((vec2<f32>(vec2<i32>((v_621 % 256i), (v_621 / 256i))) + vec2<f32>(0.5f)) / v_596), 0.0f);
                let v_623 = (v_622.xyz - v_3);
                let v_624 = length(v_623);
                let v_625 = v_622.w;
                if ((v_624 >= v_625)) {
                  v_613 = v_615;
                  continue;
                }
                let v_626 = max(v_624, 0.00100000004749745131f);
                let v_627 = (v_623 / vec3<f32>(v_626, v_626, v_626));
                let v_628 = (v_621 + 1i);
                let v_629 = textureSampleLevel(lightClusters, lightClustersSmp, ((vec2<f32>(vec2<i32>((v_628 % 256i), (v_628 / 256i))) + vec2<f32>(0.5f)) / v_596), 0.0f);
                let v_630 = (v_621 + 3i);
                let v_631 = textureSampleLevel(lightClusters, lightClustersSmp, ((vec2<f32>(vec2<i32>((v_630 % 256i), (v_630 / 256i))) + vec2<f32>(0.5f)) / v_596), 0.0f);
                let v_632 = v_631.y;
                var v_633 : f32;
                if ((v_632 >= 0.0f)) {
                  let v_634 = (v_621 + 2i);
                  v_633 = smoothstep(v_632, v_631.x, dot(normalize(textureSampleLevel(lightClusters, lightClustersSmp, ((vec2<f32>(vec2<i32>((v_634 % 256i), (v_634 / 256i))) + vec2<f32>(0.5f)) / v_596), 0.0f).xyz), -(v_627)));
                } else {
                  v_633 = 1.0f;
                }
                let v_635 = v_633;
                let v_636 = (1.0f - (v_624 / v_625));
                let v_637 = pow(max(dot(v_609, v_627), 0.0f), 48.0f);
                v_613 = (v_615 + (v_629.xyz * ((((v_629.w * v_636) * v_636) * v_635) * ((0.15999999642372131348f * max(v_627.y, 0.0f)) + (1.20000004768371582031f * v_637)))));
                continue;
              } else {
                v_610 = v_615;
                break;
              }

              continuing {
                v_611 = v_613;
                v_612 = (v_614 + 1i);
              }
            }
          }
          v_590 = (v_610 * v_592);
          v_591 = v_592;
        }
      }
      let v_638 = v_591;
      let v_639 = v_590;
      if ((WaterFsUniforms.flagsA.w == 0i)) {
        let v_640 = (0.55000001192092895508f * v_521);
        let v_641 = mix(v_586, (vec3<f32>(0.64999997615814208984f, 0.77999997138977050781f, 0.80000001192092895508f) * v_16), vec3<f32>(v_640, v_640, v_640));
        var v_642 : vec3<f32>;
        switch(0u) {
          default: {
            var v_643 : f32;
            switch(0u) {
              default: {
                if ((WaterFsUniforms.flagsB.w == 0i)) {
                  v_643 = -1.0f;
                  break;
                }
                let v_644 = textureSampleLevel(sceneDepth, sceneDepthSmp, (v_1.xy * WaterFsUniforms.sceneDepthParams.zw), 0.0f).x;
                if ((v_644 >= 1.0f)) {
                  v_643 = -1.0f;
                  break;
                }
                let v_645 = WaterFsUniforms.sceneDepthParams.x;
                let v_646 = WaterFsUniforms.sceneDepthParams.y;
                let v_647 = (v_645 * v_646);
                let v_648 = (v_646 - v_645);
                let v_649 = ((v_647 / max((v_646 - (v_644 * v_648)), 0.00000099999999747524f)) - (v_647 / max((v_646 - (v_1.z * v_648)), 0.00000099999999747524f)));
                v_643 = select(v_649, -1.0f, (v_649 < 0.0f));
              }
            }
            let v_650 = v_643;
            if ((v_650 < 0.0f)) {
              v_642 = v_641;
              break;
            }
            let v_651 = length(v_588);
            let v_652 = ((1.0f - smoothstep(0.20000000298023223877f, (2.0f + (0.01499999966472387314f * v_651)), v_650)) * (1.0f - smoothstep(250.0f, 400.0f, v_651)));
            let v_653 = v_3.x;
            let v_654 = v_3.z;
            let v_655 = (v_652 * smoothstep(0.25f, 0.69999998807907104492f, (0.5f + (0.5f * sin(((((v_653 * 1.89999997615814208984f) + (v_654 * 1.29999995231628417969f)) + (1.5f * sin(((v_654 * 0.69999998807907104492f) - (v_653 * 0.40000000596046447754f))))) + WaterFsUniforms.detailPhase_wakeAmp_surfScale.x))))));
            var v_656 : f32;
            var v_657 : f32;
            if ((WaterFsUniforms.wakeOffset_presScale_histGain.z > 1.0f)) {
              let v_658 = (floor(((v_652 * 3.0f) + 0.5f)) * 0.3333333432674407959f);
              v_656 = (floor(((v_655 * 3.0f) + 0.5f)) * 0.3333333432674407959f);
              v_657 = v_658;
            } else {
              v_656 = v_655;
              v_657 = v_652;
            }
            let v_659 = v_657;
            let v_660 = (0.55000001192092895508f * v_656);
            v_642 = mix((v_641 * (1.0f + (0.10000000149011611938f * v_659))), (vec3<f32>(0.69999998807907104492f, 0.81999999284744262695f, 0.83999997377395629883f) * v_16), vec3<f32>(v_660, v_660, v_660));
          }
        }
        let v_661 = v_642;
        var v_662 : vec2<f32>;
        switch(0u) {
          default: {
            var v_663 : bool;
            if ((v_28 != 0i)) {
              v_663 = (WaterFsUniforms.shoreFoam_gustOffset.x <= 0.0f);
            } else {
              v_663 = true;
            }
            var v_664 : bool;
            if (!(v_663)) {
              v_664 = (v_30 <= 0.0f);
            } else {
              v_664 = true;
            }
            if (v_664) {
              v_662 = vec2<f32>();
              break;
            }
            let v_665 = max((v_29.x - WaterFsUniforms.shoreFoam_gustOffset.y), 0.0f);
            let v_666 = (1.0f - smoothstep(0.30000001192092895508f, 1.60000002384185791016f, v_665));
            let v_667 = (v_9 * 0.44999998807907104492f);
            let v_668 = floor(v_667);
            let v_669 = fract(v_667);
            let v_670 = ((v_669 * v_669) * (vec2<f32>(3.0f) - (v_669 * 2.0f)));
            let v_671 = v_670.x;
            let v_672 = (0.64999997615814208984f * mix(mix(fract((sin(dot(v_668, vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_668 + vec2<f32>(1.0f, 0.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_671), mix(fract((sin(dot((v_668 + vec2<f32>(0.0f, 1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_668 + vec2<f32>(1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_671), v_670.y));
            let v_673 = ((v_9 * 1.29999995231628417969f) + vec2<f32>(17.0f));
            let v_674 = floor(v_673);
            let v_675 = fract(v_673);
            let v_676 = ((v_675 * v_675) * (vec2<f32>(3.0f) - (v_675 * 2.0f)));
            let v_677 = v_676.x;
            let v_678 = (v_672 + (0.34999999403953552246f * mix(mix(fract((sin(dot(v_674, vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_674 + vec2<f32>(1.0f, 0.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_677), mix(fract((sin(dot((v_674 + vec2<f32>(0.0f, 1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_674 + vec2<f32>(1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_677), v_676.y)));
            v_662 = ((vec2<f32>(v_666, (((1.0f - smoothstep(0.05000000074505805969f, 0.40000000596046447754f, v_665)) * smoothstep(0.44999998807907104492f, 0.69999998807907104492f, v_678)) * (1.0f - smoothstep(150.0f, 350.0f, length(v_588))))) * v_30) * WaterFsUniforms.shoreFoam_gustOffset.x);
          }
        }
        let v_679 = v_662;
        let v_680 = (0.40000000596046447754f * v_679.y);
        let v_681 = mix((v_661 * (1.0f - (0.11999999731779098511f * v_679.x))), (vec3<f32>(0.66000002622604370117f, 0.80000001192092895508f, 0.81999999284744262695f) * v_16), vec3<f32>(v_680, v_680, v_680));
        var v_682 : f32;
        switch(0u) {
          default: {
            if ((WaterFsUniforms.flagsB.x == 0i)) {
              v_682 = 1.0f;
              break;
            }
            let v_683 = WaterFsUniforms.sunDirection_waterShadowFloor.w;
            var v_684 : f32;
            switch(0u) {
              default: {
                let v_685 = vec4<f32>(v_33, v_3.y, v_32, 1.0f);
                let v_686 = (v_685 * transpose(WaterFsUniforms.lightViewProjection));
                let v_687 = v_686.w;
                let v_688 = (v_686.xyz / vec3<f32>(v_687, v_687, v_687));
                let v_689 = v_688.x;
                let v_690 = ((v_689 * 0.5f) + 0.5f);
                let v_691 = v_688.y;
                let v_692 = (0.5f - (v_691 * 0.5f));
                let v_693 = v_688.z;
                let v_694 = max(abs(v_689), abs(v_691));
                var v_695 : bool;
                if ((v_690 > 0.0f)) {
                  v_695 = (v_690 < 1.0f);
                } else {
                  v_695 = false;
                }
                var v_696 : bool;
                if (v_695) {
                  v_696 = (v_692 > 0.0f);
                } else {
                  v_696 = false;
                }
                var v_697 : bool;
                if (v_696) {
                  v_697 = (v_692 < 1.0f);
                } else {
                  v_697 = false;
                }
                var v_698 : bool;
                if (v_697) {
                  v_698 = (v_693 > 0.0f);
                } else {
                  v_698 = false;
                }
                var v_699 : bool;
                if (v_698) {
                  v_699 = (v_693 < 1.0f);
                } else {
                  v_699 = false;
                }
                var v_700 : f32;
                if (v_699) {
                  v_700 = select(1.0f, 0.0f, ((v_693 - 0.00018000000272877514f) > textureSampleLevel(shadowMap, shadowSmp, vec2<f32>(v_690, v_692), 0.0f).x));
                } else {
                  v_700 = 1.0f;
                }
                let v_701 = v_700;
                if ((WaterFsUniforms.flagsB.y == 0i)) {
                  v_684 = v_701;
                  break;
                }
                let v_702 = (1.0f - smoothstep(0.69999998807907104492f, 0.94999998807907104492f, v_694));
                if ((v_702 >= 1.0f)) {
                  v_684 = v_701;
                  break;
                }
                let v_703 = (v_685 * transpose(WaterFsUniforms.farLightViewProjection));
                let v_704 = v_703.w;
                let v_705 = (v_703.xyz / vec3<f32>(v_704, v_704, v_704));
                let v_706 = v_705.x;
                let v_707 = ((v_706 * 0.5f) + 0.5f);
                let v_708 = v_705.y;
                let v_709 = (0.5f - (v_708 * 0.5f));
                let v_710 = v_705.z;
                var v_711 : bool;
                if ((v_707 > 0.0f)) {
                  v_711 = (v_707 < 1.0f);
                } else {
                  v_711 = false;
                }
                var v_712 : bool;
                if (v_711) {
                  v_712 = (v_709 > 0.0f);
                } else {
                  v_712 = false;
                }
                var v_713 : bool;
                if (v_712) {
                  v_713 = (v_709 < 1.0f);
                } else {
                  v_713 = false;
                }
                var v_714 : bool;
                if (v_713) {
                  v_714 = (v_710 > 0.0f);
                } else {
                  v_714 = false;
                }
                var v_715 : bool;
                if (v_714) {
                  v_715 = (v_710 < 1.0f);
                } else {
                  v_715 = false;
                }
                var v_716 : f32;
                if (v_715) {
                  v_716 = mix(select(1.0f, 0.0f, ((v_710 - 0.00011454545165179297f) > textureSampleLevel(farShadowMap, farShadowSmp, vec2<f32>(v_707, v_709), 0.0f).x)), 1.0f, smoothstep(0.80000001192092895508f, 0.98000001907348632812f, max(abs(v_706), abs(v_708))));
                } else {
                  v_716 = 1.0f;
                }
                v_684 = mix(v_716, v_701, v_702);
              }
            }
            v_682 = mix(v_683, 1.0f, v_684);
          }
        }
        let v_717 = ((v_681 * v_682) + v_639);
        v_8 = vec4<f32>(v_717.x, v_717.y, v_717.z, 1.0f);
        break;
      }
      let v_718 = vec4<f32>(v_33, v_3.y, v_32, 1.0f);
      let v_719 = (v_718 * transpose(WaterFsUniforms.reflectionViewProjection));
      let v_720 = v_719.w;
      let v_721 = max(v_720, 0.00009999999747378752f);
      let v_722 = (v_719.xy / vec2<f32>(v_721, v_721));
      let v_723 = v_3.x;
      let v_724 = v_3.z;
      let v_725 = (vec2<f32>((sin(((v_723 * 0.09000000357627868652f) + WaterFsUniforms.reflectionRipplePhase.x)) + sin(((v_724 * 0.05000000074505805969f) - WaterFsUniforms.reflectionRipplePhase.y))), (sin(((v_724 * 0.07999999821186065674f) + WaterFsUniforms.reflectionRipplePhase.z)) + sin(((v_723 * 0.03999999910593032837f) + WaterFsUniforms.reflectionRipplePhase.w)))) * 0.00249999994412064552f);
      var v_726 : vec2<f32>;
      if (v_140) {
        v_726 = (v_587.xz * 0.07999999821186065674f);
      } else {
        v_726 = v_725;
      }
      let v_727 = v_726;
      var v_728 : bool;
      if (v_472) {
        v_728 = (v_138 == 0i);
      } else {
        v_728 = false;
      }
      var v_729 : vec2<f32>;
      if (v_728) {
        v_729 = ((v_587.xz * 0.05999999865889549255f) + (v_727 * mix(0.25f, 0.75f, v_35)));
      } else {
        v_729 = v_727;
      }
      let v_730 = v_729;
      var v_731 : vec2<f32>;
      var v_732 : f32;
      if (v_531) {
        var v_733 : f32;
        if (v_472) {
          v_733 = (1.0f - smoothstep(0.10000000149011611938f, 0.30000001192092895508f, v_589.y));
        } else {
          v_733 = 0.0f;
        }
        let v_734 = v_733;
        let v_735 = v_587.xz;
        let v_736 = (v_735 * vec2<f32>(-0.09000000357627868652f, -0.23999999463558197021f));
        let v_737 = (v_735 * vec2<f32>(-28.8000011444091796875f, -48.0f));
        let v_738 = vec2<f32>(v_734, v_734);
        let v_739 = mix(((round((v_737 * 0.5f)) * 2.0f) * vec2<f32>(0.00312500004656612873f, 0.00499999988824129105f)), v_736, v_738);
        let v_740 = WaterFsUniforms.nordicOptions.w;
        var v_741 : vec2<f32>;
        if ((v_740 == 1.0f)) {
          v_741 = mix((round(v_737) * vec2<f32>(0.00312500004656612873f, 0.00499999988824129105f)), v_736, v_738);
        } else {
          v_741 = v_739;
        }
        let v_742 = (v_740 == 2.0f);
        v_731 = select(v_741, v_736, vec2<bool>(v_742, v_742));
        v_732 = v_734;
      } else {
        v_731 = v_730;
        v_732 = 0.0f;
      }
      let v_743 = v_732;
      let v_744 = v_731;
      let v_745 = (vec2<f32>(((v_722.x * 0.5f) + 0.5f), (0.5f - (v_722.y * 0.5f))) + vec2<f32>(v_744.x, -(v_744.y)));
      let v_746 = min(v_745, (vec2<f32>(1.0f) - v_745));
      let v_747 = select(smoothstep(0.0f, 0.02500000037252902985f, min(v_746.x, v_746.y)), 0.0f, (v_720 <= 0.0f));
      let v_748 = clamp(v_745, vec2<f32>(0.00400000018998980522f), vec2<f32>(0.99599999189376831055f));
      let v_749 = textureSampleLevel(reflectionTexture, reflectionSmp, v_748, 0.0f);
      let v_750 = v_749.xyz;
      let v_751 = dot(v_587, v_589);
      let v_752 = max(0.0f, v_751);
      let v_753 = (1.0f - v_752);
      let v_754 = (v_753 * v_753);
      let v_755 = mix(0.10000000149011611938f, select(0.41999998688697814941f, 0.29999998211860656738f, v_140), v_754);
      var v_756 : f32;
      if (v_472) {
        v_756 = mix(0.12999999523162841797f, mix(0.37999999523162841797f, 0.25f, v_35), v_754);
      } else {
        v_756 = v_755;
      }
      let v_757 = ((v_756 * (1.0f - (0.5f * v_54))) * v_747);
      let v_758 = mix(v_586, (v_750 * vec3<f32>(0.95999997854232788086f, 0.99000000953674316406f, 1.0f)), vec3<f32>(v_757, v_757, v_757));
      let v_759 = WaterFsUniforms.glintColor_glintSparkle.xyz;
      var v_760 : f32;
      if (any((v_759 > vec3<f32>()))) {
        var v_761 : f32;
        switch(0u) {
          default: {
            var v_762 : bool;
            if (v_53) {
              v_762 = (v_139 == 0i);
            } else {
              v_762 = true;
            }
            if (v_762) {
              v_761 = 0.0f;
              break;
            }
            let v_763 = normalize(WaterFsUniforms.sunDirection_waterShadowFloor.xyz);
            let v_764 = -(v_589);
            let v_765 = smoothstep(0.89999997615814208984f, 0.98500001430511474609f, dot(reflect(v_764, v_587), v_763));
            if ((v_765 <= 0.0f)) {
              v_761 = 0.0f;
              break;
            }
            let v_766 = (v_9 + (vec2<f32>(sin(((v_32 * 0.82999998331069946289f) + (2.0f * sin((v_33 * 0.31000000238418579102f))))), sin(((v_33 * 0.70999997854232788086f) + (2.0f * sin((v_32 * 0.37000000476837158203f)))))) * 0.89999997615814208984f));
            var v_767 : vec2<f32>;
            {
              var v_768 : vec2<f32>;
              v_768 = vec2<f32>();
              var v_769 : i32;
              v_769 = 0i;
              loop {
                let v_770 = v_769;
                let v_771 = v_768;
                if ((v_770 < 5i)) {
                  continue;
                } else {
                  v_767 = v_771;
                  break;
                }

                continuing {
                  let v_772 = WaterFsUniforms.glitterWaves[v_770].xy;
                  let v_773 = length(v_772);
                  v_768 = (v_771 + ((v_772 / vec2<f32>(v_773, v_773)) * cos((dot(v_772, v_766) - WaterFsUniforms.glitterWaves[v_770].z))));
                  v_769 = (v_770 + 1i);
                }
              }
            }
            let v_774 = v_767;
            let v_775 = dot(reflect(v_764, normalize(vec3<f32>((v_587.x - (0.10999999940395355225f * v_774.x)), v_587.y, (v_587.z - (0.10999999940395355225f * v_774.y))))), v_763);
            let v_776 = (1.0f - (0.00120000005699694157f * (1.0f + (3.0f * min(v_10, 4.0f)))));
            let v_777 = length(v_588);
            let v_778 = ((((v_765 * step(v_776, v_775)) * mix(0.34999999403953552246f, 1.0f, v_35)) * smoothstep(10.0f, 35.0f, v_777)) * (1.0f - (0.89999997615814208984f * WaterFsUniforms.squallWater.w)));
            let v_779 = WaterFsUniforms.glintColor_glintSparkle.w;
            if ((v_779 >= 1.0f)) {
              v_761 = v_778;
              break;
            }
            v_761 = ((v_778 * step(fract((dot(floor((v_766 * 1.70000004768371582031f)), vec2<f32>(0.61799997091293334961f, 0.38190001249313354492f)) * 7.30999994277954101562f)), v_779)) * (1.0f - smoothstep(1.5f, 4.5f, v_10)));
          }
        }
        let v_780 = (0.75f * v_761);
        var v_781 : f32;
        switch(0u) {
          default: {
            let v_782 = WaterFsUniforms.waterLight_glintSheen.w;
            var v_783 : bool;
            if (!((v_782 <= 0.0f))) {
              v_783 = (v_52 == 0i);
            } else {
              v_783 = true;
            }
            var v_784 : bool;
            if (!(v_783)) {
              v_784 = (v_139 == 0i);
            } else {
              v_784 = true;
            }
            if (v_784) {
              v_781 = 0.0f;
              break;
            }
            let v_785 = normalize(WaterFsUniforms.sunDirection_waterShadowFloor.xyz);
            let v_786 = reflect(-(v_589), normalize(mix(v_587, vec3<f32>(0.0f, 1.0f, 0.0f), vec3<f32>(0.34999999403953552246f))));
            let v_787 = normalize(v_786.xz);
            let v_788 = normalize(v_785.xz);
            let v_789 = v_788.y;
            let v_790 = v_788.x;
            let v_791 = abs(atan2(((v_787.x * v_789) - (v_787.y * v_790)), dot(v_787, v_788)));
            let v_792 = abs((asin(clamp(v_786.y, -1.0f, 1.0f)) - asin(clamp(v_785.y, -1.0f, 1.0f))));
            let v_793 = ((1.0f - smoothstep(0.03500000014901161194f, 0.09000000357627868652f, v_791)) * (1.0f - smoothstep(0.05999999865889549255f, 0.40000000596046447754f, v_792)));
            let v_794 = length(v_588);
            v_781 = ((v_782 * floor(((((v_793 * mix(0.40000000596046447754f, 1.0f, step(-0.25f, sin((((dot(v_9, v_788) * 1.29999995231628417969f) + (1.60000002384185791016f * sin((dot(v_9, vec2<f32>(-(v_789), v_790)) * 0.44999998807907104492f)))) + WaterFsUniforms.detailPhase_wakeAmp_surfScale.x))))) * ((mix(0.60000002384185791016f, 1.0f, v_35) * smoothstep(10.0f, 35.0f, v_794)) * (1.0f - (0.89999997615814208984f * WaterFsUniforms.squallWater.w)))) * 3.0f) + 0.34999999403953552246f))) * 0.3333333432674407959f);
          }
        }
        v_760 = max(v_780, v_781);
      } else {
        v_760 = 0.0f;
      }
      let v_795 = v_760;
      var v_796 : vec3<f32>;
      var v_797 : vec3<f32>;
      var v_798 : f32;
      if (v_531) {
        let v_799 = (0.03999999910593032837f + (0.95999997854232788086f * pow((1.0f - clamp(v_751, 0.0f, 1.0f)), 3.79999995231628417969f)));
        var v_800 : vec3<f32> = v_750;
        v_800.y = max(v_749.y, (0.83999997377395629883f * v_749.z));
        let v_801 = v_800;
        let v_802 = (v_747 * v_799);
        let v_803 = sqrt(mix((v_586 * v_586), (v_801 * v_801), vec3<f32>(v_802, v_802, v_802)));
        let v_804 = dot(v_803, vec3<f32>(0.23999999463558197021f, 0.66000002622604370117f, 0.10000000149011611938f));
        let v_805 = mix((round((v_804 * 13.0f)) * 0.07692307978868484497f), v_804, v_743);
        let v_806 = WaterFsUniforms.nordicOptions.w;
        var v_807 : f32;
        if ((v_806 == 1.0f)) {
          v_807 = mix((round((v_804 * 26.0f)) * 0.03846153989434242249f), v_804, v_743);
        } else {
          v_807 = v_805;
        }
        let v_808 = select(v_807, v_804, (v_806 == 2.0f));
        let v_809 = vec3<f32>(v_808, v_808, v_808);
        let v_810 = mix(((v_803 + v_809) - vec3<f32>(v_804, v_804, v_804)), mix(vec3<f32>(0.01600000075995922089f, 0.09000000357627868652f, 0.18999999761581420898f), vec3<f32>(0.61000001430511474609f, 0.86000001430511474609f, 0.91000002622604370117f), v_809), vec3<f32>(0.18000000715255737305f));
        let v_811 = min(1.0f, (round((pow(max(0.0f, dot(v_587, normalize((v_589 + normalize(WaterFsUniforms.sunDirection_waterShadowFloor.xyz))))), 940.0f) * 4.0f)) * 0.375f));
        let v_812 = WaterFsUniforms.nordicOptions.y;
        var v_813 : f32;
        if ((v_812 == 1.0f)) {
          v_813 = (v_811 * 0.40000000596046447754f);
        } else {
          v_813 = v_811;
        }
        let v_814 = select(v_813, 0.0f, (v_812 == 2.0f));
        v_796 = v_810;
        v_797 = vec3<f32>();
        v_798 = v_814;
      } else {
        var v_815 : vec3<f32>;
        var v_816 : f32;
        if (v_140) {
          let v_817 = normalize((v_589 + normalize(WaterFsUniforms.sunDirection_waterShadowFloor.xyz)));
          var v_818 : vec3<f32>;
          if (v_472) {
            v_818 = (vec3<f32>(0.09000000357627868652f, 0.10000000149011611938f, 0.08500000089406967163f) * mix(0.25f, 1.0f, v_35));
          } else {
            v_818 = vec3<f32>(0.28000000119209289551f, 0.25f, 0.17000000178813934326f);
          }
          let v_819 = v_818;
          let v_820 = pow(max(dot(v_587, v_817), 0.0f), 96.0f);
          v_815 = v_819;
          v_816 = v_820;
        } else {
          v_815 = vec3<f32>();
          v_816 = 0.0f;
        }
        let v_821 = v_816;
        let v_822 = v_815;
        v_796 = v_758;
        v_797 = v_822;
        v_798 = v_821;
      }
      let v_823 = v_798;
      let v_824 = v_797;
      let v_825 = v_796;
      let v_826 = max(v_795, v_823);
      var v_827 : f32;
      switch(0u) {
        default: {
          var v_828 : bool;
          if (!((WaterFsUniforms.terrainRect.z == 0.0f))) {
            v_828 = (v_826 < 0.00100000004749745131f);
          } else {
            v_828 = true;
          }
          if (v_828) {
            v_827 = 1.0f;
            break;
          }
          let v_829 = WaterFsUniforms.sunDirection_waterShadowFloor;
          let v_830 = WaterFsUniforms.terrainRect;
          let v_831 = v_830.zw;
          let v_832 = (normalize(vec2<f32>(-(v_829.x), v_829.z)) * v_831);
          let v_833 = asin(v_829.y);
          let v_834 = tan((v_833 - 0.04699999839067459106f));
          let v_835 = tan((v_833 + 0.04699999839067459106f));
          var v_836 : f32;
          var v_837 : f32;
          var v_838 : bool;
          {
            var v_839 : f32;
            v_839 = v_834;
            var v_840 : f32;
            v_840 = 32.0f;
            var v_841 : i32;
            v_841 = 0i;
            loop {
              var v_842 : f32;
              var v_843 : f32;
              let v_844 = v_841;
              let v_845 = v_840;
              let v_846 = v_839;
              if ((v_844 < 48i)) {
                let v_847 = v_3.y;
                if (((v_845 * v_846) > (655.3499755859375f - v_847))) {
                  v_836 = 0.0f;
                  v_837 = v_846;
                  v_838 = false;
                  break;
                }
                let v_848 = (((vec2<f32>(-(v_723), v_724) - v_830.xy) * v_831) + (v_832 * v_845));
                var v_849 : bool;
                if (!(any((v_848 < vec2<f32>())))) {
                  v_849 = any((v_848 > vec2<f32>(1.0f)));
                } else {
                  v_849 = true;
                }
                if (v_849) {
                  v_836 = 0.0f;
                  v_837 = v_846;
                  v_838 = false;
                  break;
                }
                let v_850 = dot(textureSampleLevel(terrainHeights, terrainSmp, v_848, 0.0f).xy, vec2<f32>(652.79998779296875f, 2.54999995231628417969f));
                var v_851 : f32;
                if ((v_850 > 0.0f)) {
                  let v_852 = max(v_846, ((v_850 - v_847) / v_845));
                  if ((v_852 >= v_835)) {
                    v_836 = 0.0f;
                    v_837 = v_852;
                    v_838 = true;
                    break;
                  }
                  v_851 = v_852;
                } else {
                  v_851 = v_846;
                }
                let v_853 = v_851;
                let v_854 = (v_845 + max(32.0f, (v_845 * 0.10999999940395355225f)));
                v_842 = v_853;
                v_843 = v_854;
                continue;
              } else {
                v_836 = 0.0f;
                v_837 = v_846;
                v_838 = false;
                break;
              }

              continuing {
                let v_855 = v_843;
                v_839 = v_842;
                v_840 = v_855;
                v_841 = (v_844 + 1i);
              }
            }
          }
          let v_856 = v_838;
          let v_857 = v_837;
          let v_858 = v_836;
          if (v_856) {
            v_827 = v_858;
            break;
          }
          v_827 = (1.0f - smoothstep(v_834, v_835, v_857));
        }
      }
      let v_859 = v_827;
      let v_860 = (WaterFsUniforms.highlightTint_windowLight.xyz * (v_823 * v_859));
      var v_861 : vec3<f32>;
      if (v_531) {
        v_861 = (mix(v_825, vec3<f32>(0.94999998807907104492f, 0.99000000953674316406f, 1.0f), v_860) + ((vec3<f32>(0.11999999731779098511f, 0.21999999880790710449f, 0.18000000715255737305f) * clamp(v_471.x, 0.0f, 1.0f)) * v_16));
      } else {
        v_861 = (v_825 + (v_824 * v_860));
      }
      let v_862 = v_861;
      var v_863 : bool;
      if (!((WaterFsUniforms.detailPhase_wakeAmp_surfScale.z > 0.0f))) {
        v_863 = (WaterFsUniforms.flagsD.y > 0i);
      } else {
        v_863 = true;
      }
      var v_864 : bool;
      if (!(v_863)) {
        v_864 = (WaterFsUniforms.vesselMotion.y > 0.0f);
      } else {
        v_864 = true;
      }
      var v_865 : bool;
      if (!(v_864)) {
        v_865 = (WaterFsUniforms.stormArea.w > 0.0f);
      } else {
        v_865 = true;
      }
      var v_866 : bool;
      if (!(v_865)) {
        v_866 = (v_137.x > 0.0f);
      } else {
        v_866 = true;
      }
      var v_867 : vec3<f32>;
      if (v_866) {
        let v_868 = v_92.x;
        let v_869 = v_119.x;
        let v_870 = ((v_471.x - v_868) - v_869);
        var v_871 : f32;
        if ((WaterFsUniforms.flagsD.x != 0i)) {
          v_871 = (clamp(v_468, 0.0f, 1.0f) * clamp((v_870 * 3.33333325386047363281f), 0.0f, 1.0f));
        } else {
          v_871 = clamp((v_870 * 2.63157892227172851562f), 0.0f, 1.0f);
        }
        let v_872 = (v_871 * 0.64999997615814208984f);
        let v_873 = ((6.28318548202514648438f / max(WaterFsUniforms.vesselShape.y, 0.00100000004749745131f)) * v_868);
        let v_874 = length(vec3<f32>(v_873, v_92.y, v_92.z));
        let v_875 = max(v_872, (0.37999999523162841797f * (smoothstep(0.89999997615814208984f, 0.99000000953674316406f, (v_873 / max(v_874, 0.00009999999747378752f))) * smoothstep(0.11999999731779098511f, 0.5f, v_874))));
        let v_876 = (0.41999998688697814941f * v_869);
        let v_877 = length(vec3<f32>(v_876, v_119.y, v_119.z));
        let v_878 = max(v_875, (0.28000000119209289551f * (smoothstep(0.89999997615814208984f, 0.99000000953674316406f, (v_876 / max(v_877, 0.00009999999747378752f))) * smoothstep(0.11999999731779098511f, 0.5f, v_877))));
        let v_879 = (0.40000000596046447754f * v_137.x);
        let v_880 = length(vec3<f32>(v_879, v_137.y, v_137.z));
        let v_881 = max(v_878, (0.80000001192092895508f * (smoothstep(0.89999997615814208984f, 0.99000000953674316406f, (v_879 / max(v_880, 0.00009999999747378752f))) * smoothstep(0.11999999731779098511f, 0.5f, v_880))));
        let v_882 = (v_9 - WaterFsUniforms.stormArea.xy);
        let v_883 = max(v_118, 1.0f);
        let v_884 = (v_882 / vec2<f32>(v_883, v_883));
        let v_885 = max(0.0f, (1.0f - dot(v_884, v_884)));
        var v_886 : vec3<f32>;
        if ((WaterFsUniforms.stormArea.w > 0.0f)) {
          v_886 = (v_862 * (1.0f - (0.31999999284744262695f * (v_885 * v_885))));
        } else {
          v_886 = v_862;
        }
        v_867 = mix(v_886, (vec3<f32>(0.64999997615814208984f, 0.77999997138977050781f, 0.80000001192092895508f) * v_16), vec3<f32>(v_881, v_881, v_881));
      } else {
        v_867 = v_862;
      }
      let v_887 = (0.55000001192092895508f * v_521);
      let v_888 = mix(v_867, (vec3<f32>(0.64999997615814208984f, 0.77999997138977050781f, 0.80000001192092895508f) * v_16), vec3<f32>(v_887, v_887, v_887));
      var v_889 : vec3<f32>;
      if ((v_138 == 2i)) {
        v_889 = mix(v_888, (vec3<f32>(0.89999997615814208984f, 0.98000001907348632812f, 1.0f) * v_16), vec3<f32>(v_469, v_469, v_469));
      } else {
        v_889 = v_888;
      }
      let v_890 = v_889;
      var v_891 : vec3<f32>;
      switch(0u) {
        default: {
          var v_892 : f32;
          switch(0u) {
            default: {
              if ((WaterFsUniforms.flagsB.w == 0i)) {
                v_892 = -1.0f;
                break;
              }
              let v_893 = textureSampleLevel(sceneDepth, sceneDepthSmp, (v_1.xy * WaterFsUniforms.sceneDepthParams.zw), 0.0f).x;
              if ((v_893 >= 1.0f)) {
                v_892 = -1.0f;
                break;
              }
              let v_894 = WaterFsUniforms.sceneDepthParams.x;
              let v_895 = WaterFsUniforms.sceneDepthParams.y;
              let v_896 = (v_894 * v_895);
              let v_897 = (v_895 - v_894);
              let v_898 = ((v_896 / max((v_895 - (v_893 * v_897)), 0.00000099999999747524f)) - (v_896 / max((v_895 - (v_1.z * v_897)), 0.00000099999999747524f)));
              v_892 = select(v_898, -1.0f, (v_898 < 0.0f));
            }
          }
          let v_899 = v_892;
          if ((v_899 < 0.0f)) {
            v_891 = v_890;
            break;
          }
          let v_900 = length(v_588);
          let v_901 = ((1.0f - smoothstep(0.20000000298023223877f, (2.0f + (0.01499999966472387314f * v_900)), v_899)) * (1.0f - smoothstep(250.0f, 400.0f, v_900)));
          let v_902 = (v_901 * smoothstep(0.25f, 0.69999998807907104492f, (0.5f + (0.5f * sin(((((v_723 * 1.89999997615814208984f) + (v_724 * 1.29999995231628417969f)) + (1.5f * sin(((v_724 * 0.69999998807907104492f) - (v_723 * 0.40000000596046447754f))))) + WaterFsUniforms.detailPhase_wakeAmp_surfScale.x))))));
          var v_903 : f32;
          var v_904 : f32;
          if ((WaterFsUniforms.wakeOffset_presScale_histGain.z > 1.0f)) {
            let v_905 = (floor(((v_901 * 3.0f) + 0.5f)) * 0.3333333432674407959f);
            v_903 = (floor(((v_902 * 3.0f) + 0.5f)) * 0.3333333432674407959f);
            v_904 = v_905;
          } else {
            v_903 = v_902;
            v_904 = v_901;
          }
          let v_906 = v_904;
          let v_907 = (0.55000001192092895508f * v_903);
          v_891 = mix((v_890 * (1.0f + (0.10000000149011611938f * v_906))), (vec3<f32>(0.69999998807907104492f, 0.81999999284744262695f, 0.83999997377395629883f) * v_16), vec3<f32>(v_907, v_907, v_907));
        }
      }
      let v_908 = v_891;
      var v_909 : vec2<f32>;
      switch(0u) {
        default: {
          var v_910 : bool;
          if ((v_28 != 0i)) {
            v_910 = (WaterFsUniforms.shoreFoam_gustOffset.x <= 0.0f);
          } else {
            v_910 = true;
          }
          var v_911 : bool;
          if (!(v_910)) {
            v_911 = (v_30 <= 0.0f);
          } else {
            v_911 = true;
          }
          if (v_911) {
            v_909 = vec2<f32>();
            break;
          }
          let v_912 = max((v_29.x - WaterFsUniforms.shoreFoam_gustOffset.y), 0.0f);
          let v_913 = (1.0f - smoothstep(0.30000001192092895508f, 1.60000002384185791016f, v_912));
          let v_914 = (v_9 * 0.44999998807907104492f);
          let v_915 = floor(v_914);
          let v_916 = fract(v_914);
          let v_917 = ((v_916 * v_916) * (vec2<f32>(3.0f) - (v_916 * 2.0f)));
          let v_918 = v_917.x;
          let v_919 = (0.64999997615814208984f * mix(mix(fract((sin(dot(v_915, vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_915 + vec2<f32>(1.0f, 0.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_918), mix(fract((sin(dot((v_915 + vec2<f32>(0.0f, 1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_915 + vec2<f32>(1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_918), v_917.y));
          let v_920 = ((v_9 * 1.29999995231628417969f) + vec2<f32>(17.0f));
          let v_921 = floor(v_920);
          let v_922 = fract(v_920);
          let v_923 = ((v_922 * v_922) * (vec2<f32>(3.0f) - (v_922 * 2.0f)));
          let v_924 = v_923.x;
          let v_925 = (v_919 + (0.34999999403953552246f * mix(mix(fract((sin(dot(v_921, vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_921 + vec2<f32>(1.0f, 0.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_924), mix(fract((sin(dot((v_921 + vec2<f32>(0.0f, 1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_921 + vec2<f32>(1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_924), v_923.y)));
          v_909 = ((vec2<f32>(v_913, (((1.0f - smoothstep(0.05000000074505805969f, 0.40000000596046447754f, v_912)) * smoothstep(0.44999998807907104492f, 0.69999998807907104492f, v_925)) * (1.0f - smoothstep(150.0f, 350.0f, length(v_588))))) * v_30) * WaterFsUniforms.shoreFoam_gustOffset.x);
        }
      }
      let v_926 = v_909;
      let v_927 = (0.40000000596046447754f * v_926.y);
      let v_928 = (v_795 * v_859);
      let v_929 = mix(mix((v_908 * (1.0f - (0.11999999731779098511f * v_926.x))), (vec3<f32>(0.66000002622604370117f, 0.80000001192092895508f, 0.81999999284744262695f) * v_16), vec3<f32>(v_927, v_927, v_927)), v_759, vec3<f32>(v_928, v_928, v_928));
      var v_930 : vec4<f32>;
      switch(0u) {
        default: {
          let v_931 = smoothstep(0.5f, 1.0f, v_638);
          if ((v_931 <= 0.0f)) {
            v_930 = vec4<f32>();
            break;
          }
          var v_932 : f32;
          var v_933 : vec3<f32>;
          {
            var v_934 : vec3<f32>;
            v_934 = vec3<f32>();
            var v_935 : f32;
            v_935 = 0.0f;
            var v_936 : i32;
            v_936 = -4i;
            loop {
              var v_937 : vec3<f32>;
              var v_938 : f32;
              let v_939 = v_936;
              let v_940 = v_935;
              let v_941 = v_934;
              if ((v_939 <= 10i)) {
                let v_942 = f32(v_939);
                let v_943 = (v_748.y - ((v_942 * 2.0f) * WaterFsUniforms.objectLives_reflTexel.w));
                var v_944 : bool;
                if (!((v_943 < 0.0f))) {
                  v_944 = (v_943 > 1.0f);
                } else {
                  v_944 = true;
                }
                if (v_944) {
                  v_937 = v_941;
                  v_938 = v_940;
                  continue;
                }
                let v_945 = textureSampleLevel(reflectionTexture, reflectionSmp, vec2<f32>(v_748.x, v_943), 0.0f);
                let v_946 = ((smoothstep(0.20000000298023223877f, 0.36000001430511474609f, (v_945.x - v_945.z)) * smoothstep(0.51999998092651367188f, 0.69999998807907104492f, v_945.y)) * (1.0f - (abs(v_942) / select(12.0f, 6.0f, (v_939 < 0i)))));
                let v_947 = (v_946 > v_940);
                let v_948 = select(v_941, v_945.xyz, vec3<bool>(v_947, v_947, v_947));
                let v_949 = select(v_940, v_946, v_947);
                v_937 = v_948;
                v_938 = v_949;
                continue;
              } else {
                v_932 = v_940;
                v_933 = v_941;
                break;
              }

              continuing {
                let v_950 = v_938;
                v_934 = v_937;
                v_935 = v_950;
                v_936 = (v_939 + 1i);
              }
            }
          }
          let v_951 = v_933;
          v_930 = vec4<f32>(v_951.x, v_951.y, v_951.z, ((floor((((v_932 * (mix(0.25f, 1.0f, step(-0.34999999403953552246f, (sin((((v_32 * 1.89999997615814208984f) + (1.39999997615814208984f * sin((v_33 * 0.55000001192092895508f)))) + WaterFsUniforms.detailPhase_wakeAmp_surfScale.x)) + (0.60000002384185791016f * sin((((v_33 * 2.70000004768371582031f) - (v_32 * 0.80000001192092895508f)) + WaterFsUniforms.detailPhase_wakeAmp_surfScale.y)))))) * mix(1.0f, 0.75f, v_35))) * 3.0f) + 0.30000001192092895508f)) * 0.3333333432674407959f) * v_931));
        }
      }
      let v_952 = v_930;
      let v_953 = (v_952.w * v_747);
      let v_954 = mix(v_929, v_952.xyz, vec3<f32>(v_953, v_953, v_953));
      var v_955 : f32;
      switch(0u) {
        default: {
          if ((WaterFsUniforms.flagsB.x == 0i)) {
            v_955 = 1.0f;
            break;
          }
          let v_956 = WaterFsUniforms.sunDirection_waterShadowFloor.w;
          var v_957 : f32;
          switch(0u) {
            default: {
              let v_958 = (v_718 * transpose(WaterFsUniforms.lightViewProjection));
              let v_959 = v_958.w;
              let v_960 = (v_958.xyz / vec3<f32>(v_959, v_959, v_959));
              let v_961 = v_960.x;
              let v_962 = ((v_961 * 0.5f) + 0.5f);
              let v_963 = v_960.y;
              let v_964 = (0.5f - (v_963 * 0.5f));
              let v_965 = v_960.z;
              let v_966 = max(abs(v_961), abs(v_963));
              var v_967 : bool;
              if ((v_962 > 0.0f)) {
                v_967 = (v_962 < 1.0f);
              } else {
                v_967 = false;
              }
              var v_968 : bool;
              if (v_967) {
                v_968 = (v_964 > 0.0f);
              } else {
                v_968 = false;
              }
              var v_969 : bool;
              if (v_968) {
                v_969 = (v_964 < 1.0f);
              } else {
                v_969 = false;
              }
              var v_970 : bool;
              if (v_969) {
                v_970 = (v_965 > 0.0f);
              } else {
                v_970 = false;
              }
              var v_971 : bool;
              if (v_970) {
                v_971 = (v_965 < 1.0f);
              } else {
                v_971 = false;
              }
              var v_972 : f32;
              if (v_971) {
                v_972 = select(1.0f, 0.0f, ((v_965 - 0.00018000000272877514f) > textureSampleLevel(shadowMap, shadowSmp, vec2<f32>(v_962, v_964), 0.0f).x));
              } else {
                v_972 = 1.0f;
              }
              let v_973 = v_972;
              if ((WaterFsUniforms.flagsB.y == 0i)) {
                v_957 = v_973;
                break;
              }
              let v_974 = (1.0f - smoothstep(0.69999998807907104492f, 0.94999998807907104492f, v_966));
              if ((v_974 >= 1.0f)) {
                v_957 = v_973;
                break;
              }
              let v_975 = (v_718 * transpose(WaterFsUniforms.farLightViewProjection));
              let v_976 = v_975.w;
              let v_977 = (v_975.xyz / vec3<f32>(v_976, v_976, v_976));
              let v_978 = v_977.x;
              let v_979 = ((v_978 * 0.5f) + 0.5f);
              let v_980 = v_977.y;
              let v_981 = (0.5f - (v_980 * 0.5f));
              let v_982 = v_977.z;
              var v_983 : bool;
              if ((v_979 > 0.0f)) {
                v_983 = (v_979 < 1.0f);
              } else {
                v_983 = false;
              }
              var v_984 : bool;
              if (v_983) {
                v_984 = (v_981 > 0.0f);
              } else {
                v_984 = false;
              }
              var v_985 : bool;
              if (v_984) {
                v_985 = (v_981 < 1.0f);
              } else {
                v_985 = false;
              }
              var v_986 : bool;
              if (v_985) {
                v_986 = (v_982 > 0.0f);
              } else {
                v_986 = false;
              }
              var v_987 : bool;
              if (v_986) {
                v_987 = (v_982 < 1.0f);
              } else {
                v_987 = false;
              }
              var v_988 : f32;
              if (v_987) {
                v_988 = mix(select(1.0f, 0.0f, ((v_982 - 0.00011454545165179297f) > textureSampleLevel(farShadowMap, farShadowSmp, vec2<f32>(v_979, v_981), 0.0f).x)), 1.0f, smoothstep(0.80000001192092895508f, 0.98000001907348632812f, max(abs(v_978), abs(v_980))));
              } else {
                v_988 = 1.0f;
              }
              v_957 = mix(v_988, v_973, v_974);
            }
          }
          v_955 = mix(v_956, 1.0f, v_957);
        }
      }
      let v_989 = ((v_954 * v_955) + v_639);
      v_8 = vec4<f32>(v_989.x, v_989.y, v_989.z, 1.0f);
    }
  }
  v = v_8;
}

@fragment
fn main(@builtin(position) v_990 : vec4<f32>, @location(1u) v_991 : vec4<f32>, @location(2u) v_992 : vec3<f32>, @location(3u) v_993 : vec3<f32>) -> @location(0u) vec4<f32> {
  main_inner(v_990, v_991, v_992, v_993);
  return v;
}
