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
  waveParameters : array<vec4<f32>, 3u>,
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
      var v_144 : vec3<f32>;
      if (v_140) {
        var v_145 : vec3<f32>;
        {
          var v_146 : vec3<f32>;
          v_146 = vec3<f32>();
          var v_147 : i32;
          v_147 = 0i;
          loop {
            var v_148 : vec3<f32>;
            let v_149 = v_147;
            let v_150 = v_146;
            if ((v_149 < 3i)) {
              let v_151 = WaterFsUniforms.waveParameters[v_149];
              var v_152 : f32;
              if ((v_139 != 0i)) {
                v_152 = (1.0f - smoothstep(0.64999997615814208984f, 2.5f, (length(v_151.xy) * v_10)));
              } else {
                v_152 = 1.0f;
              }
              let v_153 = v_152;
              let v_154 = v_151.xy;
              let v_155 = (dot(v_154, v_9) - v_151.w);
              let v_156 = v_151.z;
              let v_157 = (v_154 * ((v_156 * cos(v_155)) * v_153));
              v_148 = (v_150 + vec3<f32>((v_156 * sin(v_155)), v_157.x, v_157.y));
              continue;
            } else {
              v_145 = v_150;
              break;
            }

            continuing {
              v_146 = v_148;
              v_147 = (v_149 + 1i);
            }
          }
        }
        let v_158 = v_145;
        let v_159 = WaterFsUniforms.cameraPosition_crossingTime.w;
        var v_160 : vec3<f32>;
        switch(0u) {
          default: {
            let v_161 = (v_9 - WaterFsUniforms.wakeOffset_presScale_histGain.xy);
            let v_162 = (24.0f - v_161.x);
            let v_163 = (v_162 * 0.25f);
            let v_164 = (v_159 - v_163);
            let v_165 = WaterFsUniforms.detailPhase_wakeAmp_surfScale.z;
            var v_166 : bool;
            if (!((v_165 == 0.0f))) {
              v_166 = (v_163 <= 0.0f);
            } else {
              v_166 = true;
            }
            var v_167 : bool;
            if (!(v_166)) {
              v_167 = (v_163 >= 12.0f);
            } else {
              v_167 = true;
            }
            var v_168 : bool;
            if (!(v_167)) {
              v_168 = (v_164 <= 0.0f);
            } else {
              v_168 = true;
            }
            var v_169 : bool;
            if (!(v_168)) {
              v_169 = (v_164 >= 12.0f);
            } else {
              v_169 = true;
            }
            if (v_169) {
              v_160 = vec3<f32>();
              break;
            }
            let v_170 = (v_161.y + 8.0f);
            let v_171 = sqrt(((v_170 * v_170) + 0.25f));
            let v_172 = (v_171 - (2.40000009536743164062f * v_164));
            if ((abs(v_172) >= 5.0f)) {
              v_160 = vec3<f32>();
              break;
            }
            let v_173 = (1.0f - ((v_172 * v_172) * 0.03999999910593032837f));
            let v_174 = (1.04719758033752441406f * v_172);
            let v_175 = sin(v_174);
            let v_176 = (((v_175 * v_173) * v_173) * v_173);
            let v_177 = (v_173 * (v_173 * (((1.04719758033752441406f * cos(v_174)) * v_173) - (((v_175 * 6.0f) * v_172) * 0.03999999910593032837f))));
            let v_178 = sin((v_162 * 0.06544984877109527588f));
            let v_179 = sin((v_164 * 0.26179939508438110352f));
            let v_180 = (v_178 * v_178);
            let v_181 = (v_179 * v_179);
            let v_182 = (0.26179939508438110352f * sin((v_162 * 0.13089969754219055176f)));
            let v_183 = (v_180 * v_181);
            let v_184 = (v_183 * v_177);
            v_160 = (vec3<f32>((v_183 * v_176), (((((v_182 * v_181) - (v_180 * (0.26179939508438110352f * sin((v_164 * 0.52359879016876220703f))))) * v_176) + (v_184 * 2.40000009536743164062f)) * -0.25f), ((v_184 * v_170) / v_171)) * v_165);
          }
        }
        let v_185 = v_160;
        var v_186 : f32;
        var v_187 : vec3<f32>;
        var v_188 : i32;
        switch(0u) {
          default: {
            let v_189 = WaterFsUniforms.flagsD.x;
            if ((v_189 != 0i)) {
              var v_190 : f32;
              var v_191 : vec3<f32>;
              switch(0u) {
                default: {
                  let v_192 = textureDimensions(objectWakeData, 0i);
                  let v_193 = vec2<f32>(f32(v_192.x), f32(v_192.y));
                  if ((WaterFsUniforms.flagsD.w != 0i)) {
                    let v_194 = ((v_9 - WaterFsUniforms.stampRect.xy) * WaterFsUniforms.stampRect.z);
                    let v_195 = v_194.x;
                    let v_196 = WaterFsUniforms.stampRect.w;
                    var v_197 : bool;
                    if ((v_195 >= v_196)) {
                      v_197 = (v_194.y >= v_196);
                    } else {
                      v_197 = false;
                    }
                    var v_198 : bool;
                    if (v_197) {
                      v_198 = (v_195 <= (1.0f - v_196));
                    } else {
                      v_198 = false;
                    }
                    var v_199 : bool;
                    if (v_198) {
                      v_199 = (v_194.y <= (1.0f - v_196));
                    } else {
                      v_199 = false;
                    }
                    if (v_199) {
                      let v_200 = textureSampleLevel(stampField, stampFieldSmp, v_194, 0.0f);
                      v_190 = v_200.w;
                      v_191 = v_200.xyz;
                      break;
                    }
                    let v_201 = WaterFsUniforms.flagsE.x;
                    var v_202 : f32;
                    var v_203 : vec3<f32>;
                    {
                      var v_204 : vec3<f32>;
                      v_204 = vec3<f32>();
                      var v_205 : f32;
                      v_205 = 0.0f;
                      var v_206 : i32;
                      v_206 = 0i;
                      loop {
                        var v_207 : vec3<f32>;
                        var v_208 : f32;
                        let v_209 = v_206;
                        let v_210 = v_205;
                        let v_211 = v_204;
                        if ((v_209 < 256i)) {
                          if ((v_209 >= v_201)) {
                            v_202 = v_210;
                            v_203 = v_211;
                            break;
                          }
                          let v_212 = i32((textureSampleLevel(objectWakeData, objectWakeSmp, ((vec2<f32>(f32(v_209), 2.0f) + vec2<f32>(0.5f)) / v_193), 0.0f).x + 0.5f));
                          let v_213 = f32(v_212);
                          let v_214 = textureSampleLevel(objectWakeData, objectWakeSmp, ((vec2<f32>(v_213, 0.0f) + vec2<f32>(0.5f)) / v_193), 0.0f);
                          let v_215 = textureSampleLevel(objectWakeData, objectWakeSmp, ((vec2<f32>(v_213, 1.0f) + vec2<f32>(0.5f)) / v_193), 0.0f);
                          var v_216 : bool;
                          if ((v_212 >= WaterFsUniforms.flagsD.z)) {
                            v_216 = (WaterFsUniforms.objectLives_reflTexel.y > 0.0f);
                          } else {
                            v_216 = false;
                          }
                          var v_217 : f32;
                          if (v_216) {
                            v_217 = WaterFsUniforms.objectLives_reflTexel.y;
                          } else {
                            v_217 = WaterFsUniforms.objectLives_reflTexel.x;
                          }
                          let v_218 = v_217;
                          var v_219 : f32;
                          var v_220 : vec3<f32>;
                          switch(0u) {
                            default: {
                              let v_221 = (v_9 - v_214.xy);
                              let v_222 = v_214.zw;
                              let v_223 = dot(v_221, v_222);
                              let v_224 = v_215.x;
                              if ((abs(v_223) >= v_224)) {
                                v_219 = v_210;
                                v_220 = vec3<f32>();
                                break;
                              }
                              let v_225 = vec2<f32>(-(v_214.w), v_214.z);
                              let v_226 = dot(v_221, v_225);
                              let v_227 = sqrt(((v_226 * v_226) + 0.25f));
                              let v_228 = v_215.y;
                              let v_229 = v_215.w;
                              let v_230 = (v_228 - (v_223 * v_229));
                              let v_231 = ((v_227 - 0.89999997615814208984f) - (2.40000009536743164062f * v_230));
                              var v_232 : bool;
                              if (!((v_231 <= -7.0f))) {
                                v_232 = (v_231 >= 2.0f);
                              } else {
                                v_232 = true;
                              }
                              if (v_232) {
                                v_219 = v_210;
                                v_220 = vec3<f32>();
                                break;
                              }
                              let v_233 = (0.25f + (0.25f * step(0.0f, v_231)));
                              let v_234 = (v_231 * v_231);
                              let v_235 = max(0.0f, (1.0f - ((v_234 * v_233) * v_233)));
                              let v_236 = (v_231 + 4.5f);
                              let v_237 = max(0.0f, (1.0f - ((v_236 * v_236) * 0.15999999642372131348f)));
                              let v_238 = (((v_235 * v_235) * v_235) - (((0.28000000119209289551f * v_237) * v_237) * v_237));
                              let v_239 = clamp((v_230 * 1.53846156597137451172f), 0.0f, 1.0f);
                              let v_240 = (0.25f * v_218);
                              let v_241 = clamp(((v_230 - ((0.75f * v_218) - (v_224 * v_229))) / v_240), 0.0f, 1.0f);
                              let v_242 = ((v_239 * v_239) * (3.0f - (2.0f * v_239)));
                              let v_243 = (1.0f - ((v_241 * v_241) * (3.0f - (2.0f * v_241))));
                              let v_244 = smoothstep(0.0f, 0.30000001192092895508f, v_228);
                              let v_245 = ((v_244 * v_242) * v_243);
                              let v_246 = (1.57079637050628662109f * (v_223 / v_224));
                              let v_247 = cos(v_246);
                              let v_248 = (v_247 * v_247);
                              let v_249 = ((((v_222 * ((((-3.14159274101257324219f / v_224) * v_247) * sin(v_246)) * v_238)) + (((v_225 * (v_226 / v_227)) + (v_222 * (2.40000009536743164062f * v_229))) * (v_248 * ((((((-6.0f * v_231) * v_233) * v_233) * v_235) * v_235) + (((v_236 * 0.26879999041557312012f) * v_237) * v_237))))) * v_245) - (v_222 * (((v_229 * v_248) * v_238) * (v_244 * (((((6.0f * v_239) * (1.0f - v_239)) * 1.53846156597137451172f) * v_243) - ((((v_242 * 6.0f) * v_241) * (1.0f - v_241)) / v_240))))));
                              let v_250 = max(0.0f, (1.0f - (v_234 * 4.93827152252197265625f)));
                              let v_251 = ((0.55000001192092895508f + (0.22499999403953552246f * sin(((2.29999995231628417969f * v_223) + (3.0f * v_230))))) + (0.22499999403953552246f * sin(((5.09999990463256835938f * v_223) - (4.19999980926513671875f * v_230)))));
                              let v_252 = v_215.z;
                              v_219 = (v_210 + ((((((clamp((v_252 * 0.55555558204650878906f), 0.0f, 1.0f) * v_248) * v_245) * v_250) * v_250) * v_250) * v_251));
                              v_220 = (vec3<f32>(((v_245 * v_248) * v_238), v_249.x, v_249.y) * v_252);
                            }
                          }
                          let v_253 = v_220;
                          let v_254 = v_219;
                          v_207 = (v_211 + v_253);
                          v_208 = v_254;
                          continue;
                        } else {
                          v_202 = v_210;
                          v_203 = v_211;
                          break;
                        }

                        continuing {
                          let v_255 = v_208;
                          v_204 = v_207;
                          v_205 = v_255;
                          v_206 = (v_209 + 1i);
                        }
                      }
                    }
                    let v_256 = v_203;
                    v_190 = v_202;
                    v_191 = v_256;
                    break;
                  }
                  let v_257 = WaterFsUniforms.flagsD.y;
                  var v_258 : f32;
                  var v_259 : vec3<f32>;
                  {
                    var v_260 : vec3<f32>;
                    v_260 = vec3<f32>();
                    var v_261 : f32;
                    v_261 = 0.0f;
                    var v_262 : i32;
                    v_262 = 0i;
                    loop {
                      var v_263 : vec3<f32>;
                      var v_264 : f32;
                      let v_265 = v_262;
                      let v_266 = v_261;
                      let v_267 = v_260;
                      if ((v_265 < 256i)) {
                        if ((v_265 >= v_257)) {
                          v_258 = v_266;
                          v_259 = v_267;
                          break;
                        }
                        let v_268 = f32(v_265);
                        let v_269 = textureSampleLevel(objectWakeData, objectWakeSmp, ((vec2<f32>(v_268, 0.0f) + vec2<f32>(0.5f)) / v_193), 0.0f);
                        let v_270 = textureSampleLevel(objectWakeData, objectWakeSmp, ((vec2<f32>(v_268, 1.0f) + vec2<f32>(0.5f)) / v_193), 0.0f);
                        var v_271 : bool;
                        if ((v_265 >= WaterFsUniforms.flagsD.z)) {
                          v_271 = (WaterFsUniforms.objectLives_reflTexel.y > 0.0f);
                        } else {
                          v_271 = false;
                        }
                        var v_272 : f32;
                        if (v_271) {
                          v_272 = WaterFsUniforms.objectLives_reflTexel.y;
                        } else {
                          v_272 = WaterFsUniforms.objectLives_reflTexel.x;
                        }
                        let v_273 = v_272;
                        var v_274 : f32;
                        var v_275 : vec3<f32>;
                        switch(0u) {
                          default: {
                            let v_276 = (v_9 - v_269.xy);
                            let v_277 = v_269.zw;
                            let v_278 = dot(v_276, v_277);
                            let v_279 = v_270.x;
                            if ((abs(v_278) >= v_279)) {
                              v_274 = v_266;
                              v_275 = vec3<f32>();
                              break;
                            }
                            let v_280 = vec2<f32>(-(v_269.w), v_269.z);
                            let v_281 = dot(v_276, v_280);
                            let v_282 = sqrt(((v_281 * v_281) + 0.25f));
                            let v_283 = v_270.y;
                            let v_284 = v_270.w;
                            let v_285 = (v_283 - (v_278 * v_284));
                            let v_286 = ((v_282 - 0.89999997615814208984f) - (2.40000009536743164062f * v_285));
                            var v_287 : bool;
                            if (!((v_286 <= -7.0f))) {
                              v_287 = (v_286 >= 2.0f);
                            } else {
                              v_287 = true;
                            }
                            if (v_287) {
                              v_274 = v_266;
                              v_275 = vec3<f32>();
                              break;
                            }
                            let v_288 = (0.25f + (0.25f * step(0.0f, v_286)));
                            let v_289 = (v_286 * v_286);
                            let v_290 = max(0.0f, (1.0f - ((v_289 * v_288) * v_288)));
                            let v_291 = (v_286 + 4.5f);
                            let v_292 = max(0.0f, (1.0f - ((v_291 * v_291) * 0.15999999642372131348f)));
                            let v_293 = (((v_290 * v_290) * v_290) - (((0.28000000119209289551f * v_292) * v_292) * v_292));
                            let v_294 = clamp((v_285 * 1.53846156597137451172f), 0.0f, 1.0f);
                            let v_295 = (0.25f * v_273);
                            let v_296 = clamp(((v_285 - ((0.75f * v_273) - (v_279 * v_284))) / v_295), 0.0f, 1.0f);
                            let v_297 = ((v_294 * v_294) * (3.0f - (2.0f * v_294)));
                            let v_298 = (1.0f - ((v_296 * v_296) * (3.0f - (2.0f * v_296))));
                            let v_299 = smoothstep(0.0f, 0.30000001192092895508f, v_283);
                            let v_300 = ((v_299 * v_297) * v_298);
                            let v_301 = (1.57079637050628662109f * (v_278 / v_279));
                            let v_302 = cos(v_301);
                            let v_303 = (v_302 * v_302);
                            let v_304 = ((((v_277 * ((((-3.14159274101257324219f / v_279) * v_302) * sin(v_301)) * v_293)) + (((v_280 * (v_281 / v_282)) + (v_277 * (2.40000009536743164062f * v_284))) * (v_303 * ((((((-6.0f * v_286) * v_288) * v_288) * v_290) * v_290) + (((v_291 * 0.26879999041557312012f) * v_292) * v_292))))) * v_300) - (v_277 * (((v_284 * v_303) * v_293) * (v_299 * (((((6.0f * v_294) * (1.0f - v_294)) * 1.53846156597137451172f) * v_298) - ((((v_297 * 6.0f) * v_296) * (1.0f - v_296)) / v_295))))));
                            let v_305 = max(0.0f, (1.0f - (v_289 * 4.93827152252197265625f)));
                            let v_306 = ((0.55000001192092895508f + (0.22499999403953552246f * sin(((2.29999995231628417969f * v_278) + (3.0f * v_285))))) + (0.22499999403953552246f * sin(((5.09999990463256835938f * v_278) - (4.19999980926513671875f * v_285)))));
                            let v_307 = v_270.z;
                            v_274 = (v_266 + ((((((clamp((v_307 * 0.55555558204650878906f), 0.0f, 1.0f) * v_303) * v_300) * v_305) * v_305) * v_305) * v_306));
                            v_275 = (vec3<f32>(((v_300 * v_303) * v_293), v_304.x, v_304.y) * v_307);
                          }
                        }
                        let v_308 = v_275;
                        let v_309 = v_274;
                        v_263 = (v_267 + v_308);
                        v_264 = v_309;
                        continue;
                      } else {
                        v_258 = v_266;
                        v_259 = v_267;
                        break;
                      }

                      continuing {
                        let v_310 = v_264;
                        v_260 = v_263;
                        v_261 = v_310;
                        v_262 = (v_265 + 1i);
                      }
                    }
                  }
                  let v_311 = v_259;
                  v_190 = v_258;
                  v_191 = v_311;
                }
              }
              let v_312 = v_191;
              v_186 = v_190;
              v_187 = v_312;
              v_188 = v_189;
              break;
            }
            let v_313 = min(WaterFsUniforms.flagsD.y, 64i);
            var v_314 : f32;
            var v_315 : f32;
            var v_316 : vec2<f32>;
            var v_317 : vec2<f32>;
            {
              var v_318 : f32;
              v_318 = 0.0f;
              var v_319 : vec2<f32>;
              v_319 = vec2<f32>();
              var v_320 : vec2<f32>;
              v_320 = vec2<f32>();
              var v_321 : f32;
              v_321 = 0.0f;
              var v_322 : i32;
              v_322 = 0i;
              loop {
                var v_323 : f32;
                var v_324 : vec2<f32>;
                var v_325 : vec2<f32>;
                var v_326 : f32;
                let v_327 = v_322;
                let v_328 = v_321;
                let v_329 = v_320;
                let v_330 = v_319;
                let v_331 = v_318;
                if ((v_327 < v_313)) {
                  let v_332 = WaterFsLegacyWakes.playerWakeOrigins[v_327];
                  let v_333 = WaterFsLegacyWakes.playerWakeParameters[v_327];
                  let v_334 = (v_9 - v_332.xy);
                  let v_335 = v_332.zw;
                  let v_336 = vec2<f32>(-(v_332.w), v_332.z);
                  let v_337 = dot(v_334, v_335);
                  let v_338 = v_333.x;
                  if ((abs(v_337) >= v_338)) {
                    v_323 = v_331;
                    v_324 = v_330;
                    v_325 = v_329;
                    v_326 = v_328;
                    continue;
                  }
                  let v_339 = v_333.w;
                  let v_340 = (v_333.y - (v_337 * v_339));
                  var v_341 : bool;
                  if (!((v_340 <= 0.40000000596046447754f))) {
                    v_341 = (v_340 >= 20.0f);
                  } else {
                    v_341 = true;
                  }
                  if (v_341) {
                    v_323 = v_331;
                    v_324 = v_330;
                    v_325 = v_329;
                    v_326 = v_328;
                    continue;
                  }
                  let v_342 = dot(v_334, v_336);
                  let v_343 = sqrt(((v_342 * v_342) + 0.25f));
                  let v_344 = ((v_343 - 0.89999997615814208984f) - (1.60000002384185791016f * v_340));
                  if ((abs(v_344) >= 4.5f)) {
                    v_323 = v_331;
                    v_324 = v_330;
                    v_325 = v_329;
                    v_326 = v_328;
                    continue;
                  }
                  let v_345 = (v_338 * v_338);
                  let v_346 = (1.0f - ((v_337 * v_337) / v_345));
                  let v_347 = (1.0f - ((v_344 * v_344) * 0.04938271641731262207f));
                  let v_348 = ((v_346 * v_346) * v_346);
                  let v_349 = ((v_347 * v_347) * v_347);
                  let v_350 = (-(v_335) * v_339);
                  let v_351 = ((v_336 * (v_342 / v_343)) - (v_350 * 1.60000002384185791016f));
                  let v_352 = (v_348 * v_349);
                  let v_353 = ((v_335 * (((((-6.0f * v_337) / v_345) * v_346) * v_346) * v_349)) + (v_351 * (v_348 * (((v_344 * -0.29629629850387573242f) * v_347) * v_347))));
                  let v_354 = clamp((v_340 - 0.40000000596046447754f), 0.0f, 1.0f);
                  let v_355 = clamp(((v_340 - 14.0f) * 0.16666667163372039795f), 0.0f, 1.0f);
                  let v_356 = ((v_354 * v_354) * (3.0f - (2.0f * v_354)));
                  let v_357 = (1.0f - ((v_355 * v_355) * (3.0f - (2.0f * v_355))));
                  let v_358 = (v_356 * v_357);
                  let v_359 = (1.04719758033752441406f * (v_344 - (1.39999997615814208984f * v_340)));
                  let v_360 = sin(v_359);
                  let v_361 = v_333.z;
                  let v_362 = ((v_361 * v_358) * v_360);
                  let v_363 = (v_329 + ((v_353 * v_362) + ((((v_350 * (((((6.0f * v_354) * (1.0f - v_354)) * v_357) - ((v_356 * v_355) * (1.0f - v_355))) * v_360)) + ((v_351 - (v_350 * 1.39999997615814208984f)) * (v_358 * (1.04719758033752441406f * cos(v_359))))) * v_361) * v_352)));
                  v_323 = (v_331 + (v_352 * v_362));
                  v_324 = (v_330 + v_353);
                  v_325 = v_363;
                  v_326 = (v_328 + v_352);
                  continue;
                } else {
                  v_314 = v_328;
                  v_315 = v_331;
                  v_316 = v_330;
                  v_317 = v_329;
                  break;
                }

                continuing {
                  let v_364 = v_326;
                  let v_365 = v_325;
                  let v_366 = v_324;
                  v_318 = v_323;
                  v_319 = v_366;
                  v_320 = v_365;
                  v_321 = v_364;
                  v_322 = (v_327 + 1i);
                }
              }
            }
            let v_367 = v_317;
            let v_368 = v_316;
            let v_369 = v_315;
            let v_370 = v_314;
            let v_371 = (1.0f + (v_370 * v_370));
            let v_372 = sqrt(v_371);
            let v_373 = (v_367 - (v_368 * ((v_369 * v_370) / v_371)));
            v_186 = 0.0f;
            v_187 = (vec3<f32>(v_369, v_373.x, v_373.y) / vec3<f32>(v_372, v_372, v_372));
            v_188 = v_189;
          }
        }
        let v_374 = v_188;
        let v_375 = v_187;
        let v_376 = v_186;
        let v_377 = ((((v_185 + v_375) + v_92.xyz) + v_119.xyz) + v_137.xyz);
        let v_378 = (v_158.yz + v_377.yz);
        var v_379 : vec2<f32>;
        if ((v_13 != 0i)) {
          let v_380 = WaterFsUniforms.wavePatch.w;
          let v_381 = WaterFsUniforms.wavePatch.z;
          let v_382 = (v_380 - v_381);
          let v_383 = clamp(((v_12 - v_381) / v_382), 0.0f, 1.0f);
          let v_384 = max(v_12, 0.00100000004749745131f);
          v_379 = ((v_378 * (1.0f - ((v_383 * v_383) * (3.0f - (2.0f * v_383))))) + (((v_11 * (((-6.0f * v_383) * (1.0f - v_383)) / v_382)) / vec2<f32>(v_384, v_384)) * (v_158.x + v_377.x)));
        } else {
          v_379 = v_378;
        }
        let v_385 = v_379;
        var v_386 : bool;
        if ((v_139 != 0i)) {
          v_386 = (v_374 == 0i);
        } else {
          v_386 = false;
        }
        var v_387 : vec2<f32>;
        if (v_386) {
          v_387 = (v_385 * mix(0.55000001192092895508f, 1.0f, v_35));
        } else {
          v_387 = v_385;
        }
        let v_388 = v_387;
        let v_389 = normalize(vec3<f32>(-(v_388.x), 1.0f, -(v_388.y)));
        let v_390 = (v_17 * (vec3<f32>(0.77999997138977050781f, 0.93999999761581420898f, 1.0f) * (0.94999998807907104492f + (0.34999999403953552246f * dot(v_389.xz, vec2<f32>(0.69999998807907104492f))))));
        v_141 = v_377;
        v_142 = v_389;
        v_143 = v_376;
        v_144 = v_390;
      } else {
        v_141 = vec3<f32>();
        v_142 = v_18;
        v_143 = 0.0f;
        v_144 = (v_17 * vec3<f32>(0.72000002861022949219f, 0.89999997615814208984f, 1.0f));
      }
      let v_391 = v_144;
      let v_392 = v_143;
      let v_393 = v_142;
      let v_394 = v_141;
      let v_395 = (v_139 != 0i);
      var v_396 : vec3<f32>;
      var v_397 : vec3<f32>;
      if (v_395) {
        let v_398 = ((dot(vec2<f32>(-0.60000002384185791016f, -0.80000001192092895508f), v_9) * 1.64999997615814208984f) - WaterFsUniforms.detailPhase_wakeAmp_surfScale.x);
        let v_399 = ((dot(vec2<f32>(0.80000001192092895508f, -0.60000002384185791016f), v_9) * 3.70000004768371582031f) - WaterFsUniforms.detailPhase_wakeAmp_surfScale.y);
        let v_400 = (v_393.xz + (((((vec2<f32>(-0.60000002384185791016f, -0.80000001192092895508f) * cos(v_398)) * (1.0f - smoothstep(0.64999997615814208984f, 2.5f, (1.64999997615814208984f * v_10)))) + (((vec2<f32>(0.80000001192092895508f, -0.60000002384185791016f) * cos(v_399)) * 0.44999998807907104492f) * (1.0f - smoothstep(0.64999997615814208984f, 2.5f, (3.70000004768371582031f * v_10))))) * mix(0.00400000018998980522f, 0.03500000014901161194f, v_35)) * (1.0f + (1.20000004768371582031f * v_54))));
        let v_401 = normalize(vec3<f32>(v_400.x, v_393.y, v_400.y));
        let v_402 = (v_391 * mix(vec3<f32>(0.97000002861022949219f, 1.00999999046325683594f, 1.0f), vec3<f32>(1.03999996185302734375f, 1.07000005245208740234f, 0.98000001907348632812f), vec3<f32>(v_35, v_35, v_35)));
        let v_403 = ((1.0f - smoothstep(0.80000001192092895508f, 2.0f, v_29.y)) * v_30);
        let v_404 = ((1.0f - smoothstep(0.5f, 4.0f, v_29.x)) * v_30);
        let v_405 = (0.34999999403953552246f * v_403);
        let v_406 = ((mix(v_402, ((v_402 * vec3<f32>(1.05999994277954101562f, 1.10000002384185791016f, 1.0f)) + vec3<f32>(0.01999999955296516418f, 0.02999999932944774628f, 0.00999999977648258209f)), vec3<f32>(v_405, v_405, v_405)) * (1.0f + (0.05999999865889549255f * v_404))) * (1.0f - (0.14000000059604644775f * v_54)));
        v_396 = v_401;
        v_397 = v_406;
      } else {
        v_396 = v_393;
        v_397 = v_391;
      }
      let v_407 = v_397;
      let v_408 = v_396;
      var v_409 : f32;
      var v_410 : vec2<f32>;
      var v_411 : i32;
      switch(0u) {
        default: {
          let v_412 = WaterFsUniforms.flagsE.y;
          if ((v_412 == 0i)) {
            v_409 = 0.0f;
            v_410 = vec2<f32>();
            v_411 = v_412;
            break;
          }
          let v_413 = (v_9 - WaterFsUniforms.historyRect.xy);
          let v_414 = WaterFsUniforms.historyRect.z;
          let v_415 = (v_413 * v_414);
          let v_416 = (min(v_415, (vec2<f32>(1.0f) - v_415)) * (1.0f / v_414));
          let v_417 = smoothstep(0.0f, WaterFsUniforms.historyRect.w, min(v_416.x, v_416.y));
          if ((v_417 <= 0.0f)) {
            v_409 = 0.0f;
            v_410 = vec2<f32>();
            v_411 = v_412;
            break;
          }
          let v_418 = max(f32(textureDimensions(historyField, 0i).x), 1.0f);
          let v_419 = (1.0f / v_418);
          let v_420 = textureSampleLevel(historyField, historyFieldSmp, v_415, 0.0f);
          let v_421 = vec2<f32>(v_419, 0.0f);
          let v_422 = textureSampleLevel(historyField, historyFieldSmp, (v_415 + v_421), 0.0f).y;
          let v_423 = WaterFsUniforms.historyDecode.x;
          let v_424 = WaterFsUniforms.historyDecode.y;
          let v_425 = (textureSampleLevel(historyField, historyFieldSmp, (v_415 - v_421), 0.0f).y - v_423);
          let v_426 = vec2<f32>(0.0f, v_419);
          let v_427 = (textureSampleLevel(historyField, historyFieldSmp, (v_415 + v_426), 0.0f).y - v_423);
          let v_428 = (textureSampleLevel(historyField, historyFieldSmp, (v_415 - v_426), 0.0f).y - v_423);
          let v_429 = dot(v_9, vec2<f32>(-0.60000002384185791016f, -0.80000001192092895508f));
          let v_430 = dot(v_9, vec2<f32>(0.80000001192092895508f, -0.60000002384185791016f));
          let v_431 = ((0.25f * sin((((v_430 * 3.40000009536743164062f) + (1.60000002384185791016f * sin((v_429 * 0.44999998807907104492f)))) + (0.80000001192092895508f * sin(((v_429 * 1.29999995231628417969f) + (v_430 * 0.69999998807907104492f))))))) * (0.60000002384185791016f + (0.40000000596046447754f * sin(((v_429 * 0.89999997615814208984f) + (2.0f * sin((v_430 * 1.10000002384185791016f))))))));
          let v_432 = (v_417 * smoothstep((v_431 + 0.30000001192092895508f), (v_431 + 0.64999997615814208984f), v_420.x));
          let v_433 = (1.0f - smoothstep(0.34999999403953552246f, 0.89999997615814208984f, v_10));
          let v_434 = (2.0f / (v_418 * v_414));
          let v_435 = ((((vec2<f32>((v_424 * ((v_422 - v_423) - v_425)), (v_424 * (v_427 - v_428))) / vec2<f32>(v_434, v_434)) * WaterFsUniforms.wakeOffset_presScale_histGain.w) * v_417) * v_433);
          v_409 = v_432;
          v_410 = v_435;
          v_411 = v_412;
        }
      }
      let v_436 = v_411;
      let v_437 = v_410;
      let v_438 = v_409;
      var v_439 : f32;
      if (v_395) {
        v_439 = mix(1.25f, 0.85000002384185791016f, v_35);
      } else {
        v_439 = 1.0f;
      }
      let v_440 = (v_437 * v_439);
      var v_441 : vec3<f32>;
      var v_442 : vec3<f32>;
      if ((v_436 != 0i)) {
        let v_443 = v_408.y;
        let v_444 = normalize(vec3<f32>((v_408.x - (v_440.x * v_443)), v_443, (v_408.z - (v_440.y * v_443))));
        let v_445 = (v_407 * (1.0f + (0.34999999403953552246f * dot(v_440, vec2<f32>(0.69999998807907104492f)))));
        v_441 = v_444;
        v_442 = v_445;
      } else {
        v_441 = v_408;
        v_442 = v_407;
      }
      let v_446 = v_442;
      let v_447 = v_441;
      let v_448 = (WaterFsUniforms.flagsC.y != 0i);
      var v_449 : vec3<f32>;
      var v_450 : vec3<f32>;
      if (v_448) {
        let v_451 = max(f32(textureDimensions(nordicTile, 0i).x), 1.0f);
        let v_452 = vec2<f32>(v_451, v_451);
        let v_453 = (((v_9 * vec2<f32>(0.28000000119209289551f, 0.18000000715255737305f)) - WaterFsUniforms.shoreFoam_gustOffset.zw) / v_452);
        let v_454 = smoothstep(0.20000000298023223877f, 0.69999998807907104492f, textureSampleLevel(nordicTile, nordicTileSmp, v_453, 0.0f).z);
        let v_455 = WaterFsUniforms.nordicPhase.x;
        let v_456 = ((vec2<f32>((0.63999998569488525391f * dot(v_9, vec2<f32>(0.95999997854232788086f, -0.28000000119209289551f))), dot(v_9, vec2<f32>(0.28000000119209289551f, 0.95999997854232788086f))) * 4.0f) - vec2<f32>(0.0f, v_455));
        let v_457 = log2(max(1.0f, (v_10 * 4.0f)));
        let v_458 = (textureSampleLevel(nordicTile, nordicTileSmp, (v_456 / v_452), v_457).xy - vec2<f32>(0.50196081399917602539f));
        let v_459 = WaterFsUniforms.nordicPhase.y;
        let v_460 = ((vec2<f32>((0.63999998569488525391f * dot(v_9, vec2<f32>(0.57200002670288085938f, 0.81999999284744262695f))), dot(v_9, vec2<f32>(-0.81999999284744262695f, 0.57200002670288085938f))) * 10.0f) - vec2<f32>(0.0f, v_459));
        let v_461 = log2(max(1.0f, (v_10 * 10.0f)));
        let v_462 = (textureSampleLevel(nordicTile, nordicTileSmp, (v_460 / v_452), v_461).xy - vec2<f32>(0.50196081399917602539f));
        let v_463 = WaterFsUniforms.nordicPhase.z;
        let v_464 = ((vec2<f32>((0.63999998569488525391f * dot(v_9, vec2<f32>(0.70399999618530273438f, -0.70999997854232788086f))), dot(v_9, vec2<f32>(0.70999997854232788086f, 0.70399999618530273438f))) * 17.0f) - vec2<f32>(0.0f, v_463));
        let v_465 = log2(max(1.0f, (v_10 * 17.0f)));
        let v_466 = (textureSampleLevel(nordicTile, nordicTileSmp, (v_464 / v_452), v_465).xy - vec2<f32>(0.50196081399917602539f));
        let v_467 = WaterFsUniforms.nordicPhase.w;
        let v_468 = ((vec2<f32>((0.63999998569488525391f * dot(v_9, vec2<f32>(0.99800002574920654297f, -0.05999999865889549255f))), dot(v_9, vec2<f32>(0.05999999865889549255f, 0.99800002574920654297f))) * 32.0f) - vec2<f32>(0.0f, v_467));
        let v_469 = log2(max(1.0f, (v_10 * 32.0f)));
        let v_470 = (textureSampleLevel(nordicTile, nordicTileSmp, (v_468 / v_452), v_469).xy - vec2<f32>(0.50196081399917602539f));
        let v_471 = (((((vec2<f32>(0.95999997854232788086f, -0.28000000119209289551f) * (0.63999998569488525391f * v_458.x)) + (vec2<f32>(0.28000000119209289551f, 0.95999997854232788086f) * v_458.y)) + ((((vec2<f32>(0.57200002670288085938f, 0.81999999284744262695f) * (0.63999998569488525391f * v_462.x)) + (vec2<f32>(-0.81999999284744262695f, 0.57200002670288085938f) * v_462.y)) + ((vec2<f32>(0.70399999618530273438f, -0.70999997854232788086f) * (0.63999998569488525391f * v_466.x)) + (vec2<f32>(0.70999997854232788086f, 0.70399999618530273438f) * v_466.y))) * 0.87000000476837158203f)) + (((vec2<f32>(0.99800002574920654297f, -0.05999999865889549255f) * (0.63999998569488525391f * v_470.x)) + (vec2<f32>(0.05999999865889549255f, 0.99800002574920654297f) * v_470.y)) * 0.55000001192092895508f)) * (0.31999999284744262695f + (0.75999999046325683594f * v_454)));
        let v_472 = WaterFsUniforms.nordicOptions.x;
        var v_473 : vec2<f32>;
        if ((v_472 == 1.0f)) {
          v_473 = (v_471 * 0.5f);
        } else {
          v_473 = v_471;
        }
        let v_474 = v_473;
        var v_475 : vec2<f32>;
        if ((v_472 == 2.0f)) {
          v_475 = (v_474 * 1.5f);
        } else {
          v_475 = v_474;
        }
        let v_476 = v_475;
        var v_477 : vec2<f32>;
        if (v_395) {
          v_477 = (v_476 * mix(0.44999998807907104492f, 1.0f, v_35));
        } else {
          v_477 = v_476;
        }
        let v_478 = v_477;
        let v_479 = normalize((v_447 - (vec3<f32>(v_478.x, 0.0f, v_478.y) * v_447.y)));
        let v_480 = WaterFsUniforms.nordicOptions.z;
        let v_481 = (v_480 == 1.0f);
        let v_482 = (v_480 == 2.0f);
        let v_483 = select(select(vec3<f32>(0.02500000037252902985f, 0.28999999165534973145f, 0.36000001430511474609f), vec3<f32>(0.04500000178813934326f, 0.25f, 0.43999999761581420898f), vec3<bool>(v_481, v_481, v_481)), vec3<f32>(0.05000000074505805969f, 0.33000001311302185059f, 0.28999999165534973145f), vec3<bool>(v_482, v_482, v_482));
        var v_484 : bool;
        if (v_395) {
          v_484 = (v_28 != 0i);
        } else {
          v_484 = false;
        }
        var v_485 : vec3<f32>;
        if (v_484) {
          v_485 = (v_483 + ((vec3<f32>(0.15999999642372131348f, 0.15000000596046447754f, 0.03999999910593032837f) * exp((vec3<f32>(-1.12999999523162841797f, -0.41999998688697814941f, -0.28999999165534973145f) * v_29.y))) * v_30));
        } else {
          v_485 = v_483;
        }
        let v_486 = ((v_485 * v_16) * (1.0f + clamp(dot(v_478, vec2<f32>(0.64999997615814208984f, 1.14999997615814208984f)), -0.36000001430511474609f, 0.43999999761581420898f)));
        v_449 = v_479;
        v_450 = v_486;
      } else {
        v_449 = v_447;
        v_450 = v_446;
      }
      let v_487 = v_450;
      let v_488 = v_449;
      let v_489 = (WaterFsUniforms.cameraPosition_crossingTime.xyz - v_3);
      let v_490 = normalize(v_489);
      var v_491 : vec3<f32>;
      var v_492 : f32;
      switch(0u) {
        default: {
          let v_493 = WaterFsUniforms.highlightTint_windowLight.w;
          let v_494 = WaterFsUniforms.flagsC.z;
          var v_495 : bool;
          if ((v_494 != 0i)) {
            v_495 = (v_493 <= 0.0f);
          } else {
            v_495 = true;
          }
          if (v_495) {
            v_491 = vec3<f32>();
            v_492 = v_493;
            break;
          }
          let v_496 = textureDimensions(lightClusters, 0i);
          let v_497 = vec2<f32>(f32(v_496.x), f32(v_496.y));
          var v_498 : vec2<i32>;
          var v_499 : bool;
          switch(0u) {
            default: {
              let v_500 = (v_494 == 2i);
              if (v_500) {
                v_498 = vec2<i32>(0i, WaterFsUniforms.flagsC.w);
                v_499 = v_500;
                break;
              }
              let v_501 = WaterFsUniforms.lightClusterLayout.x;
              let v_502 = floor((v_9 / vec2<f32>(v_501, v_501)));
              let v_503 = WaterFsUniforms.lightClusterLayout.y;
              let v_504 = vec2<f32>(v_503, v_503);
              let v_505 = (v_502 - (v_504 * floor((v_502 / v_504))));
              let v_506 = (i32(WaterFsUniforms.lightClusterLayout.z) + ((i32(v_505.y) * i32(v_503)) + i32(v_505.x)));
              let v_507 = textureSampleLevel(lightClusters, lightClustersSmp, ((vec2<f32>(vec2<i32>((v_506 % 256i), (v_506 / 256i))) + vec2<f32>(0.5f)) / v_497), 0.0f);
              v_498 = vec2<i32>(i32(v_507.x), i32(v_507.y));
              v_499 = v_500;
            }
          }
          let v_508 = v_499;
          let v_509 = v_498;
          let v_510 = reflect(-(v_490), v_488);
          var v_511 : vec3<f32>;
          {
            var v_512 : vec3<f32>;
            v_512 = vec3<f32>();
            var v_513 : i32;
            v_513 = 0i;
            loop {
              var v_514 : vec3<f32>;
              let v_515 = v_513;
              let v_516 = v_512;
              if ((v_515 < v_509.y)) {
                var v_517 : i32;
                switch(0u) {
                  default: {
                    if (v_508) {
                      v_517 = v_515;
                      break;
                    }
                    let v_518 = (v_509.x + v_515);
                    let v_519 = (i32(WaterFsUniforms.lightClusterLayout.w) + (v_518 / 4i));
                    let v_520 = textureSampleLevel(lightClusters, lightClustersSmp, ((vec2<f32>(vec2<i32>((v_519 % 256i), (v_519 / 256i))) + vec2<f32>(0.5f)) / v_497), 0.0f);
                    let v_521 = (v_518 % 4i);
                    if ((v_521 == 0i)) {
                      v_517 = i32(v_520.x);
                      break;
                    }
                    if ((v_521 == 1i)) {
                      v_517 = i32(v_520.y);
                      break;
                    }
                    if ((v_521 == 2i)) {
                      v_517 = i32(v_520.z);
                      break;
                    }
                    v_517 = i32(v_520.w);
                  }
                }
                let v_522 = (v_517 * 4i);
                let v_523 = textureSampleLevel(lightClusters, lightClustersSmp, ((vec2<f32>(vec2<i32>((v_522 % 256i), (v_522 / 256i))) + vec2<f32>(0.5f)) / v_497), 0.0f);
                let v_524 = (v_523.xyz - v_3);
                let v_525 = length(v_524);
                let v_526 = v_523.w;
                if ((v_525 >= v_526)) {
                  v_514 = v_516;
                  continue;
                }
                let v_527 = max(v_525, 0.00100000004749745131f);
                let v_528 = (v_524 / vec3<f32>(v_527, v_527, v_527));
                let v_529 = (v_522 + 1i);
                let v_530 = textureSampleLevel(lightClusters, lightClustersSmp, ((vec2<f32>(vec2<i32>((v_529 % 256i), (v_529 / 256i))) + vec2<f32>(0.5f)) / v_497), 0.0f);
                let v_531 = (v_522 + 3i);
                let v_532 = textureSampleLevel(lightClusters, lightClustersSmp, ((vec2<f32>(vec2<i32>((v_531 % 256i), (v_531 / 256i))) + vec2<f32>(0.5f)) / v_497), 0.0f);
                let v_533 = v_532.y;
                var v_534 : f32;
                if ((v_533 >= 0.0f)) {
                  let v_535 = (v_522 + 2i);
                  v_534 = smoothstep(v_533, v_532.x, dot(normalize(textureSampleLevel(lightClusters, lightClustersSmp, ((vec2<f32>(vec2<i32>((v_535 % 256i), (v_535 / 256i))) + vec2<f32>(0.5f)) / v_497), 0.0f).xyz), -(v_528)));
                } else {
                  v_534 = 1.0f;
                }
                let v_536 = v_534;
                let v_537 = (1.0f - (v_525 / v_526));
                let v_538 = pow(max(dot(v_510, v_528), 0.0f), 48.0f);
                v_514 = (v_516 + (v_530.xyz * ((((v_530.w * v_537) * v_537) * v_536) * ((0.15999999642372131348f * max(v_528.y, 0.0f)) + (1.20000004768371582031f * v_538)))));
                continue;
              } else {
                v_511 = v_516;
                break;
              }

              continuing {
                v_512 = v_514;
                v_513 = (v_515 + 1i);
              }
            }
          }
          v_491 = (v_511 * v_493);
          v_492 = v_493;
        }
      }
      let v_539 = v_492;
      let v_540 = v_491;
      if ((WaterFsUniforms.flagsA.w == 0i)) {
        let v_541 = (0.55000001192092895508f * v_438);
        let v_542 = mix(v_487, (vec3<f32>(0.64999997615814208984f, 0.77999997138977050781f, 0.80000001192092895508f) * v_16), vec3<f32>(v_541, v_541, v_541));
        var v_543 : vec3<f32>;
        switch(0u) {
          default: {
            var v_544 : f32;
            switch(0u) {
              default: {
                if ((WaterFsUniforms.flagsB.w == 0i)) {
                  v_544 = -1.0f;
                  break;
                }
                let v_545 = textureSampleLevel(sceneDepth, sceneDepthSmp, (v_1.xy * WaterFsUniforms.sceneDepthParams.zw), 0.0f).x;
                if ((v_545 >= 1.0f)) {
                  v_544 = -1.0f;
                  break;
                }
                let v_546 = WaterFsUniforms.sceneDepthParams.x;
                let v_547 = WaterFsUniforms.sceneDepthParams.y;
                let v_548 = (v_546 * v_547);
                let v_549 = (v_547 - v_546);
                let v_550 = ((v_548 / max((v_547 - (v_545 * v_549)), 0.00000099999999747524f)) - (v_548 / max((v_547 - (v_1.z * v_549)), 0.00000099999999747524f)));
                v_544 = select(v_550, -1.0f, (v_550 < 0.0f));
              }
            }
            let v_551 = v_544;
            if ((v_551 < 0.0f)) {
              v_543 = v_542;
              break;
            }
            let v_552 = length(v_489);
            let v_553 = ((1.0f - smoothstep(0.20000000298023223877f, (2.0f + (0.01499999966472387314f * v_552)), v_551)) * (1.0f - smoothstep(250.0f, 400.0f, v_552)));
            let v_554 = v_3.x;
            let v_555 = v_3.z;
            let v_556 = (v_553 * smoothstep(0.25f, 0.69999998807907104492f, (0.5f + (0.5f * sin(((((v_554 * 1.89999997615814208984f) + (v_555 * 1.29999995231628417969f)) + (1.5f * sin(((v_555 * 0.69999998807907104492f) - (v_554 * 0.40000000596046447754f))))) + WaterFsUniforms.detailPhase_wakeAmp_surfScale.x))))));
            var v_557 : f32;
            var v_558 : f32;
            if ((WaterFsUniforms.wakeOffset_presScale_histGain.z > 1.0f)) {
              let v_559 = (floor(((v_553 * 3.0f) + 0.5f)) * 0.3333333432674407959f);
              v_557 = (floor(((v_556 * 3.0f) + 0.5f)) * 0.3333333432674407959f);
              v_558 = v_559;
            } else {
              v_557 = v_556;
              v_558 = v_553;
            }
            let v_560 = v_558;
            let v_561 = (0.55000001192092895508f * v_557);
            v_543 = mix((v_542 * (1.0f + (0.10000000149011611938f * v_560))), (vec3<f32>(0.69999998807907104492f, 0.81999999284744262695f, 0.83999997377395629883f) * v_16), vec3<f32>(v_561, v_561, v_561));
          }
        }
        let v_562 = v_543;
        var v_563 : vec2<f32>;
        switch(0u) {
          default: {
            var v_564 : bool;
            if ((v_28 != 0i)) {
              v_564 = (WaterFsUniforms.shoreFoam_gustOffset.x <= 0.0f);
            } else {
              v_564 = true;
            }
            var v_565 : bool;
            if (!(v_564)) {
              v_565 = (v_30 <= 0.0f);
            } else {
              v_565 = true;
            }
            if (v_565) {
              v_563 = vec2<f32>();
              break;
            }
            let v_566 = max((v_29.x - WaterFsUniforms.shoreFoam_gustOffset.y), 0.0f);
            let v_567 = (1.0f - smoothstep(0.30000001192092895508f, 1.60000002384185791016f, v_566));
            let v_568 = (v_9 * 0.44999998807907104492f);
            let v_569 = floor(v_568);
            let v_570 = fract(v_568);
            let v_571 = ((v_570 * v_570) * (vec2<f32>(3.0f) - (v_570 * 2.0f)));
            let v_572 = v_571.x;
            let v_573 = (0.64999997615814208984f * mix(mix(fract((sin(dot(v_569, vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_569 + vec2<f32>(1.0f, 0.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_572), mix(fract((sin(dot((v_569 + vec2<f32>(0.0f, 1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_569 + vec2<f32>(1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_572), v_571.y));
            let v_574 = ((v_9 * 1.29999995231628417969f) + vec2<f32>(17.0f));
            let v_575 = floor(v_574);
            let v_576 = fract(v_574);
            let v_577 = ((v_576 * v_576) * (vec2<f32>(3.0f) - (v_576 * 2.0f)));
            let v_578 = v_577.x;
            let v_579 = (v_573 + (0.34999999403953552246f * mix(mix(fract((sin(dot(v_575, vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_575 + vec2<f32>(1.0f, 0.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_578), mix(fract((sin(dot((v_575 + vec2<f32>(0.0f, 1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_575 + vec2<f32>(1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_578), v_577.y)));
            v_563 = ((vec2<f32>(v_567, (((1.0f - smoothstep(0.05000000074505805969f, 0.40000000596046447754f, v_566)) * smoothstep(0.44999998807907104492f, 0.69999998807907104492f, v_579)) * (1.0f - smoothstep(150.0f, 350.0f, length(v_489))))) * v_30) * WaterFsUniforms.shoreFoam_gustOffset.x);
          }
        }
        let v_580 = v_563;
        let v_581 = (0.40000000596046447754f * v_580.y);
        let v_582 = mix((v_562 * (1.0f - (0.11999999731779098511f * v_580.x))), (vec3<f32>(0.66000002622604370117f, 0.80000001192092895508f, 0.81999999284744262695f) * v_16), vec3<f32>(v_581, v_581, v_581));
        var v_583 : f32;
        switch(0u) {
          default: {
            if ((WaterFsUniforms.flagsB.x == 0i)) {
              v_583 = 1.0f;
              break;
            }
            let v_584 = WaterFsUniforms.sunDirection_waterShadowFloor.w;
            var v_585 : f32;
            switch(0u) {
              default: {
                let v_586 = vec4<f32>(v_33, v_3.y, v_32, 1.0f);
                let v_587 = (v_586 * transpose(WaterFsUniforms.lightViewProjection));
                let v_588 = v_587.w;
                let v_589 = (v_587.xyz / vec3<f32>(v_588, v_588, v_588));
                let v_590 = v_589.x;
                let v_591 = ((v_590 * 0.5f) + 0.5f);
                let v_592 = v_589.y;
                let v_593 = (0.5f - (v_592 * 0.5f));
                let v_594 = v_589.z;
                let v_595 = max(abs(v_590), abs(v_592));
                var v_596 : bool;
                if ((v_591 > 0.0f)) {
                  v_596 = (v_591 < 1.0f);
                } else {
                  v_596 = false;
                }
                var v_597 : bool;
                if (v_596) {
                  v_597 = (v_593 > 0.0f);
                } else {
                  v_597 = false;
                }
                var v_598 : bool;
                if (v_597) {
                  v_598 = (v_593 < 1.0f);
                } else {
                  v_598 = false;
                }
                var v_599 : bool;
                if (v_598) {
                  v_599 = (v_594 > 0.0f);
                } else {
                  v_599 = false;
                }
                var v_600 : bool;
                if (v_599) {
                  v_600 = (v_594 < 1.0f);
                } else {
                  v_600 = false;
                }
                var v_601 : f32;
                if (v_600) {
                  v_601 = select(1.0f, 0.0f, ((v_594 - 0.00018000000272877514f) > textureSampleLevel(shadowMap, shadowSmp, vec2<f32>(v_591, v_593), 0.0f).x));
                } else {
                  v_601 = 1.0f;
                }
                let v_602 = v_601;
                if ((WaterFsUniforms.flagsB.y == 0i)) {
                  v_585 = v_602;
                  break;
                }
                let v_603 = (1.0f - smoothstep(0.69999998807907104492f, 0.94999998807907104492f, v_595));
                if ((v_603 >= 1.0f)) {
                  v_585 = v_602;
                  break;
                }
                let v_604 = (v_586 * transpose(WaterFsUniforms.farLightViewProjection));
                let v_605 = v_604.w;
                let v_606 = (v_604.xyz / vec3<f32>(v_605, v_605, v_605));
                let v_607 = v_606.x;
                let v_608 = ((v_607 * 0.5f) + 0.5f);
                let v_609 = v_606.y;
                let v_610 = (0.5f - (v_609 * 0.5f));
                let v_611 = v_606.z;
                var v_612 : bool;
                if ((v_608 > 0.0f)) {
                  v_612 = (v_608 < 1.0f);
                } else {
                  v_612 = false;
                }
                var v_613 : bool;
                if (v_612) {
                  v_613 = (v_610 > 0.0f);
                } else {
                  v_613 = false;
                }
                var v_614 : bool;
                if (v_613) {
                  v_614 = (v_610 < 1.0f);
                } else {
                  v_614 = false;
                }
                var v_615 : bool;
                if (v_614) {
                  v_615 = (v_611 > 0.0f);
                } else {
                  v_615 = false;
                }
                var v_616 : bool;
                if (v_615) {
                  v_616 = (v_611 < 1.0f);
                } else {
                  v_616 = false;
                }
                var v_617 : f32;
                if (v_616) {
                  v_617 = mix(select(1.0f, 0.0f, ((v_611 - 0.00011454545165179297f) > textureSampleLevel(farShadowMap, farShadowSmp, vec2<f32>(v_608, v_610), 0.0f).x)), 1.0f, smoothstep(0.80000001192092895508f, 0.98000001907348632812f, max(abs(v_607), abs(v_609))));
                } else {
                  v_617 = 1.0f;
                }
                v_585 = mix(v_617, v_602, v_603);
              }
            }
            v_583 = mix(v_584, 1.0f, v_585);
          }
        }
        let v_618 = ((v_582 * v_583) + v_540);
        v_8 = vec4<f32>(v_618.x, v_618.y, v_618.z, 1.0f);
        break;
      }
      let v_619 = vec4<f32>(v_33, v_3.y, v_32, 1.0f);
      let v_620 = (v_619 * transpose(WaterFsUniforms.reflectionViewProjection));
      let v_621 = v_620.w;
      let v_622 = max(v_621, 0.00009999999747378752f);
      let v_623 = (v_620.xy / vec2<f32>(v_622, v_622));
      let v_624 = v_3.x;
      let v_625 = v_3.z;
      let v_626 = (vec2<f32>((sin(((v_624 * 0.09000000357627868652f) + WaterFsUniforms.reflectionRipplePhase.x)) + sin(((v_625 * 0.05000000074505805969f) - WaterFsUniforms.reflectionRipplePhase.y))), (sin(((v_625 * 0.07999999821186065674f) + WaterFsUniforms.reflectionRipplePhase.z)) + sin(((v_624 * 0.03999999910593032837f) + WaterFsUniforms.reflectionRipplePhase.w)))) * 0.00249999994412064552f);
      var v_627 : vec2<f32>;
      if (v_140) {
        v_627 = (v_488.xz * 0.07999999821186065674f);
      } else {
        v_627 = v_626;
      }
      let v_628 = v_627;
      var v_629 : bool;
      if (v_395) {
        v_629 = (v_138 == 0i);
      } else {
        v_629 = false;
      }
      var v_630 : vec2<f32>;
      if (v_629) {
        v_630 = ((v_488.xz * 0.05999999865889549255f) + (v_628 * mix(0.25f, 0.75f, v_35)));
      } else {
        v_630 = v_628;
      }
      let v_631 = v_630;
      var v_632 : vec2<f32>;
      var v_633 : f32;
      if (v_448) {
        var v_634 : f32;
        if (v_395) {
          v_634 = (1.0f - smoothstep(0.10000000149011611938f, 0.30000001192092895508f, v_490.y));
        } else {
          v_634 = 0.0f;
        }
        let v_635 = v_634;
        let v_636 = v_488.xz;
        let v_637 = (v_636 * vec2<f32>(-0.09000000357627868652f, -0.23999999463558197021f));
        let v_638 = (v_636 * vec2<f32>(-28.8000011444091796875f, -48.0f));
        let v_639 = vec2<f32>(v_635, v_635);
        let v_640 = mix(((round((v_638 * 0.5f)) * 2.0f) * vec2<f32>(0.00312500004656612873f, 0.00499999988824129105f)), v_637, v_639);
        let v_641 = WaterFsUniforms.nordicOptions.w;
        var v_642 : vec2<f32>;
        if ((v_641 == 1.0f)) {
          v_642 = mix((round(v_638) * vec2<f32>(0.00312500004656612873f, 0.00499999988824129105f)), v_637, v_639);
        } else {
          v_642 = v_640;
        }
        let v_643 = (v_641 == 2.0f);
        v_632 = select(v_642, v_637, vec2<bool>(v_643, v_643));
        v_633 = v_635;
      } else {
        v_632 = v_631;
        v_633 = 0.0f;
      }
      let v_644 = v_633;
      let v_645 = v_632;
      let v_646 = (vec2<f32>(((v_623.x * 0.5f) + 0.5f), (0.5f - (v_623.y * 0.5f))) + vec2<f32>(v_645.x, -(v_645.y)));
      let v_647 = min(v_646, (vec2<f32>(1.0f) - v_646));
      let v_648 = select(smoothstep(0.0f, 0.02500000037252902985f, min(v_647.x, v_647.y)), 0.0f, (v_621 <= 0.0f));
      let v_649 = clamp(v_646, vec2<f32>(0.00400000018998980522f), vec2<f32>(0.99599999189376831055f));
      let v_650 = textureSampleLevel(reflectionTexture, reflectionSmp, v_649, 0.0f);
      let v_651 = v_650.xyz;
      let v_652 = dot(v_488, v_490);
      let v_653 = max(0.0f, v_652);
      let v_654 = (1.0f - v_653);
      let v_655 = (v_654 * v_654);
      let v_656 = mix(0.10000000149011611938f, select(0.41999998688697814941f, 0.29999998211860656738f, v_140), v_655);
      var v_657 : f32;
      if (v_395) {
        v_657 = mix(0.12999999523162841797f, mix(0.37999999523162841797f, 0.25f, v_35), v_655);
      } else {
        v_657 = v_656;
      }
      let v_658 = ((v_657 * (1.0f - (0.5f * v_54))) * v_648);
      let v_659 = mix(v_487, (v_651 * vec3<f32>(0.95999997854232788086f, 0.99000000953674316406f, 1.0f)), vec3<f32>(v_658, v_658, v_658));
      let v_660 = WaterFsUniforms.glintColor_glintSparkle.xyz;
      var v_661 : f32;
      if (any((v_660 > vec3<f32>()))) {
        var v_662 : f32;
        switch(0u) {
          default: {
            var v_663 : bool;
            if (v_53) {
              v_663 = (v_139 == 0i);
            } else {
              v_663 = true;
            }
            if (v_663) {
              v_662 = 0.0f;
              break;
            }
            let v_664 = normalize(WaterFsUniforms.sunDirection_waterShadowFloor.xyz);
            let v_665 = -(v_490);
            let v_666 = smoothstep(0.89999997615814208984f, 0.98500001430511474609f, dot(reflect(v_665, v_488), v_664));
            if ((v_666 <= 0.0f)) {
              v_662 = 0.0f;
              break;
            }
            let v_667 = (v_9 + (vec2<f32>(sin(((v_32 * 0.82999998331069946289f) + (2.0f * sin((v_33 * 0.31000000238418579102f))))), sin(((v_33 * 0.70999997854232788086f) + (2.0f * sin((v_32 * 0.37000000476837158203f)))))) * 0.89999997615814208984f));
            var v_668 : vec2<f32>;
            {
              var v_669 : vec2<f32>;
              v_669 = vec2<f32>();
              var v_670 : i32;
              v_670 = 0i;
              loop {
                let v_671 = v_670;
                let v_672 = v_669;
                if ((v_671 < 5i)) {
                  continue;
                } else {
                  v_668 = v_672;
                  break;
                }

                continuing {
                  let v_673 = WaterFsUniforms.glitterWaves[v_671].xy;
                  let v_674 = length(v_673);
                  v_669 = (v_672 + ((v_673 / vec2<f32>(v_674, v_674)) * cos((dot(v_673, v_667) - WaterFsUniforms.glitterWaves[v_671].z))));
                  v_670 = (v_671 + 1i);
                }
              }
            }
            let v_675 = v_668;
            let v_676 = dot(reflect(v_665, normalize(vec3<f32>((v_488.x - (0.10999999940395355225f * v_675.x)), v_488.y, (v_488.z - (0.10999999940395355225f * v_675.y))))), v_664);
            let v_677 = (1.0f - (0.00120000005699694157f * (1.0f + (3.0f * min(v_10, 4.0f)))));
            let v_678 = length(v_489);
            let v_679 = ((((v_666 * step(v_677, v_676)) * mix(0.34999999403953552246f, 1.0f, v_35)) * smoothstep(10.0f, 35.0f, v_678)) * (1.0f - (0.89999997615814208984f * WaterFsUniforms.squallWater.w)));
            let v_680 = WaterFsUniforms.glintColor_glintSparkle.w;
            if ((v_680 >= 1.0f)) {
              v_662 = v_679;
              break;
            }
            v_662 = ((v_679 * step(fract((dot(floor((v_667 * 1.70000004768371582031f)), vec2<f32>(0.61799997091293334961f, 0.38190001249313354492f)) * 7.30999994277954101562f)), v_680)) * (1.0f - smoothstep(1.5f, 4.5f, v_10)));
          }
        }
        let v_681 = (0.75f * v_662);
        var v_682 : f32;
        switch(0u) {
          default: {
            let v_683 = WaterFsUniforms.waterLight_glintSheen.w;
            var v_684 : bool;
            if (!((v_683 <= 0.0f))) {
              v_684 = (v_52 == 0i);
            } else {
              v_684 = true;
            }
            var v_685 : bool;
            if (!(v_684)) {
              v_685 = (v_139 == 0i);
            } else {
              v_685 = true;
            }
            if (v_685) {
              v_682 = 0.0f;
              break;
            }
            let v_686 = normalize(WaterFsUniforms.sunDirection_waterShadowFloor.xyz);
            let v_687 = reflect(-(v_490), normalize(mix(v_488, vec3<f32>(0.0f, 1.0f, 0.0f), vec3<f32>(0.34999999403953552246f))));
            let v_688 = normalize(v_687.xz);
            let v_689 = normalize(v_686.xz);
            let v_690 = v_689.y;
            let v_691 = v_689.x;
            let v_692 = abs(atan2(((v_688.x * v_690) - (v_688.y * v_691)), dot(v_688, v_689)));
            let v_693 = abs((asin(clamp(v_687.y, -1.0f, 1.0f)) - asin(clamp(v_686.y, -1.0f, 1.0f))));
            let v_694 = ((1.0f - smoothstep(0.03500000014901161194f, 0.09000000357627868652f, v_692)) * (1.0f - smoothstep(0.05999999865889549255f, 0.40000000596046447754f, v_693)));
            let v_695 = length(v_489);
            v_682 = ((v_683 * floor(((((v_694 * mix(0.40000000596046447754f, 1.0f, step(-0.25f, sin((((dot(v_9, v_689) * 1.29999995231628417969f) + (1.60000002384185791016f * sin((dot(v_9, vec2<f32>(-(v_690), v_691)) * 0.44999998807907104492f)))) + WaterFsUniforms.detailPhase_wakeAmp_surfScale.x))))) * ((mix(0.60000002384185791016f, 1.0f, v_35) * smoothstep(10.0f, 35.0f, v_695)) * (1.0f - (0.89999997615814208984f * WaterFsUniforms.squallWater.w)))) * 3.0f) + 0.34999999403953552246f))) * 0.3333333432674407959f);
          }
        }
        v_661 = max(v_681, v_682);
      } else {
        v_661 = 0.0f;
      }
      let v_696 = v_661;
      var v_697 : vec3<f32>;
      var v_698 : vec3<f32>;
      var v_699 : f32;
      if (v_448) {
        let v_700 = (0.03999999910593032837f + (0.95999997854232788086f * pow((1.0f - clamp(v_652, 0.0f, 1.0f)), 3.79999995231628417969f)));
        var v_701 : vec3<f32> = v_651;
        v_701.y = max(v_650.y, (0.83999997377395629883f * v_650.z));
        let v_702 = v_701;
        let v_703 = (v_648 * v_700);
        let v_704 = sqrt(mix((v_487 * v_487), (v_702 * v_702), vec3<f32>(v_703, v_703, v_703)));
        let v_705 = dot(v_704, vec3<f32>(0.23999999463558197021f, 0.66000002622604370117f, 0.10000000149011611938f));
        let v_706 = mix((round((v_705 * 13.0f)) * 0.07692307978868484497f), v_705, v_644);
        let v_707 = WaterFsUniforms.nordicOptions.w;
        var v_708 : f32;
        if ((v_707 == 1.0f)) {
          v_708 = mix((round((v_705 * 26.0f)) * 0.03846153989434242249f), v_705, v_644);
        } else {
          v_708 = v_706;
        }
        let v_709 = select(v_708, v_705, (v_707 == 2.0f));
        let v_710 = vec3<f32>(v_709, v_709, v_709);
        let v_711 = mix(((v_704 + v_710) - vec3<f32>(v_705, v_705, v_705)), mix(vec3<f32>(0.01600000075995922089f, 0.09000000357627868652f, 0.18999999761581420898f), vec3<f32>(0.61000001430511474609f, 0.86000001430511474609f, 0.91000002622604370117f), v_710), vec3<f32>(0.18000000715255737305f));
        let v_712 = min(1.0f, (round((pow(max(0.0f, dot(v_488, normalize((v_490 + normalize(WaterFsUniforms.sunDirection_waterShadowFloor.xyz))))), 940.0f) * 4.0f)) * 0.375f));
        let v_713 = WaterFsUniforms.nordicOptions.y;
        var v_714 : f32;
        if ((v_713 == 1.0f)) {
          v_714 = (v_712 * 0.40000000596046447754f);
        } else {
          v_714 = v_712;
        }
        let v_715 = select(v_714, 0.0f, (v_713 == 2.0f));
        v_697 = v_711;
        v_698 = vec3<f32>();
        v_699 = v_715;
      } else {
        var v_716 : vec3<f32>;
        var v_717 : f32;
        if (v_140) {
          let v_718 = normalize((v_490 + normalize(WaterFsUniforms.sunDirection_waterShadowFloor.xyz)));
          var v_719 : vec3<f32>;
          if (v_395) {
            v_719 = (vec3<f32>(0.09000000357627868652f, 0.10000000149011611938f, 0.08500000089406967163f) * mix(0.25f, 1.0f, v_35));
          } else {
            v_719 = vec3<f32>(0.28000000119209289551f, 0.25f, 0.17000000178813934326f);
          }
          let v_720 = v_719;
          let v_721 = pow(max(dot(v_488, v_718), 0.0f), 96.0f);
          v_716 = v_720;
          v_717 = v_721;
        } else {
          v_716 = vec3<f32>();
          v_717 = 0.0f;
        }
        let v_722 = v_717;
        let v_723 = v_716;
        v_697 = v_659;
        v_698 = v_723;
        v_699 = v_722;
      }
      let v_724 = v_699;
      let v_725 = v_698;
      let v_726 = v_697;
      let v_727 = max(v_696, v_724);
      var v_728 : f32;
      switch(0u) {
        default: {
          var v_729 : bool;
          if (!((WaterFsUniforms.terrainRect.z == 0.0f))) {
            v_729 = (v_727 < 0.00100000004749745131f);
          } else {
            v_729 = true;
          }
          if (v_729) {
            v_728 = 1.0f;
            break;
          }
          let v_730 = WaterFsUniforms.sunDirection_waterShadowFloor;
          let v_731 = WaterFsUniforms.terrainRect;
          let v_732 = v_731.zw;
          let v_733 = (normalize(vec2<f32>(-(v_730.x), v_730.z)) * v_732);
          let v_734 = asin(v_730.y);
          let v_735 = tan((v_734 - 0.04699999839067459106f));
          let v_736 = tan((v_734 + 0.04699999839067459106f));
          var v_737 : f32;
          var v_738 : f32;
          var v_739 : bool;
          {
            var v_740 : f32;
            v_740 = v_735;
            var v_741 : f32;
            v_741 = 32.0f;
            var v_742 : i32;
            v_742 = 0i;
            loop {
              var v_743 : f32;
              var v_744 : f32;
              let v_745 = v_742;
              let v_746 = v_741;
              let v_747 = v_740;
              if ((v_745 < 48i)) {
                let v_748 = v_3.y;
                if (((v_746 * v_747) > (655.3499755859375f - v_748))) {
                  v_737 = 0.0f;
                  v_738 = v_747;
                  v_739 = false;
                  break;
                }
                let v_749 = (((vec2<f32>(-(v_624), v_625) - v_731.xy) * v_732) + (v_733 * v_746));
                var v_750 : bool;
                if (!(any((v_749 < vec2<f32>())))) {
                  v_750 = any((v_749 > vec2<f32>(1.0f)));
                } else {
                  v_750 = true;
                }
                if (v_750) {
                  v_737 = 0.0f;
                  v_738 = v_747;
                  v_739 = false;
                  break;
                }
                let v_751 = dot(textureSampleLevel(terrainHeights, terrainSmp, v_749, 0.0f).xy, vec2<f32>(652.79998779296875f, 2.54999995231628417969f));
                var v_752 : f32;
                if ((v_751 > 0.0f)) {
                  let v_753 = max(v_747, ((v_751 - v_748) / v_746));
                  if ((v_753 >= v_736)) {
                    v_737 = 0.0f;
                    v_738 = v_753;
                    v_739 = true;
                    break;
                  }
                  v_752 = v_753;
                } else {
                  v_752 = v_747;
                }
                let v_754 = v_752;
                let v_755 = (v_746 + max(32.0f, (v_746 * 0.10999999940395355225f)));
                v_743 = v_754;
                v_744 = v_755;
                continue;
              } else {
                v_737 = 0.0f;
                v_738 = v_747;
                v_739 = false;
                break;
              }

              continuing {
                let v_756 = v_744;
                v_740 = v_743;
                v_741 = v_756;
                v_742 = (v_745 + 1i);
              }
            }
          }
          let v_757 = v_739;
          let v_758 = v_738;
          let v_759 = v_737;
          if (v_757) {
            v_728 = v_759;
            break;
          }
          v_728 = (1.0f - smoothstep(v_735, v_736, v_758));
        }
      }
      let v_760 = v_728;
      let v_761 = (WaterFsUniforms.highlightTint_windowLight.xyz * (v_724 * v_760));
      var v_762 : vec3<f32>;
      if (v_448) {
        v_762 = (mix(v_726, vec3<f32>(0.94999998807907104492f, 0.99000000953674316406f, 1.0f), v_761) + ((vec3<f32>(0.11999999731779098511f, 0.21999999880790710449f, 0.18000000715255737305f) * clamp(v_394.x, 0.0f, 1.0f)) * v_16));
      } else {
        v_762 = (v_726 + (v_725 * v_761));
      }
      let v_763 = v_762;
      var v_764 : bool;
      if (!((WaterFsUniforms.detailPhase_wakeAmp_surfScale.z > 0.0f))) {
        v_764 = (WaterFsUniforms.flagsD.y > 0i);
      } else {
        v_764 = true;
      }
      var v_765 : bool;
      if (!(v_764)) {
        v_765 = (WaterFsUniforms.vesselMotion.y > 0.0f);
      } else {
        v_765 = true;
      }
      var v_766 : bool;
      if (!(v_765)) {
        v_766 = (WaterFsUniforms.stormArea.w > 0.0f);
      } else {
        v_766 = true;
      }
      var v_767 : bool;
      if (!(v_766)) {
        v_767 = (v_137.x > 0.0f);
      } else {
        v_767 = true;
      }
      var v_768 : vec3<f32>;
      if (v_767) {
        let v_769 = v_92.x;
        let v_770 = v_119.x;
        let v_771 = ((v_394.x - v_769) - v_770);
        var v_772 : f32;
        if ((WaterFsUniforms.flagsD.x != 0i)) {
          v_772 = (clamp(v_392, 0.0f, 1.0f) * clamp((v_771 * 3.33333325386047363281f), 0.0f, 1.0f));
        } else {
          v_772 = clamp((v_771 * 2.63157892227172851562f), 0.0f, 1.0f);
        }
        let v_773 = (v_772 * 0.64999997615814208984f);
        let v_774 = ((6.28318548202514648438f / max(WaterFsUniforms.vesselShape.y, 0.00100000004749745131f)) * v_769);
        let v_775 = length(vec3<f32>(v_774, v_92.y, v_92.z));
        let v_776 = max(v_773, (0.37999999523162841797f * (smoothstep(0.89999997615814208984f, 0.99000000953674316406f, (v_774 / max(v_775, 0.00009999999747378752f))) * smoothstep(0.11999999731779098511f, 0.5f, v_775))));
        let v_777 = (0.41999998688697814941f * v_770);
        let v_778 = length(vec3<f32>(v_777, v_119.y, v_119.z));
        let v_779 = max(v_776, (0.28000000119209289551f * (smoothstep(0.89999997615814208984f, 0.99000000953674316406f, (v_777 / max(v_778, 0.00009999999747378752f))) * smoothstep(0.11999999731779098511f, 0.5f, v_778))));
        let v_780 = (0.40000000596046447754f * v_137.x);
        let v_781 = length(vec3<f32>(v_780, v_137.y, v_137.z));
        let v_782 = max(v_779, (0.80000001192092895508f * (smoothstep(0.89999997615814208984f, 0.99000000953674316406f, (v_780 / max(v_781, 0.00009999999747378752f))) * smoothstep(0.11999999731779098511f, 0.5f, v_781))));
        let v_783 = (v_9 - WaterFsUniforms.stormArea.xy);
        let v_784 = max(v_118, 1.0f);
        let v_785 = (v_783 / vec2<f32>(v_784, v_784));
        let v_786 = max(0.0f, (1.0f - dot(v_785, v_785)));
        var v_787 : vec3<f32>;
        if ((WaterFsUniforms.stormArea.w > 0.0f)) {
          v_787 = (v_763 * (1.0f - (0.31999999284744262695f * (v_786 * v_786))));
        } else {
          v_787 = v_763;
        }
        v_768 = mix(v_787, (vec3<f32>(0.64999997615814208984f, 0.77999997138977050781f, 0.80000001192092895508f) * v_16), vec3<f32>(v_782, v_782, v_782));
      } else {
        v_768 = v_763;
      }
      let v_788 = (0.55000001192092895508f * v_438);
      let v_789 = mix(v_768, (vec3<f32>(0.64999997615814208984f, 0.77999997138977050781f, 0.80000001192092895508f) * v_16), vec3<f32>(v_788, v_788, v_788));
      var v_790 : vec3<f32>;
      switch(0u) {
        default: {
          var v_791 : f32;
          switch(0u) {
            default: {
              if ((WaterFsUniforms.flagsB.w == 0i)) {
                v_791 = -1.0f;
                break;
              }
              let v_792 = textureSampleLevel(sceneDepth, sceneDepthSmp, (v_1.xy * WaterFsUniforms.sceneDepthParams.zw), 0.0f).x;
              if ((v_792 >= 1.0f)) {
                v_791 = -1.0f;
                break;
              }
              let v_793 = WaterFsUniforms.sceneDepthParams.x;
              let v_794 = WaterFsUniforms.sceneDepthParams.y;
              let v_795 = (v_793 * v_794);
              let v_796 = (v_794 - v_793);
              let v_797 = ((v_795 / max((v_794 - (v_792 * v_796)), 0.00000099999999747524f)) - (v_795 / max((v_794 - (v_1.z * v_796)), 0.00000099999999747524f)));
              v_791 = select(v_797, -1.0f, (v_797 < 0.0f));
            }
          }
          let v_798 = v_791;
          if ((v_798 < 0.0f)) {
            v_790 = v_789;
            break;
          }
          let v_799 = length(v_489);
          let v_800 = ((1.0f - smoothstep(0.20000000298023223877f, (2.0f + (0.01499999966472387314f * v_799)), v_798)) * (1.0f - smoothstep(250.0f, 400.0f, v_799)));
          let v_801 = (v_800 * smoothstep(0.25f, 0.69999998807907104492f, (0.5f + (0.5f * sin(((((v_624 * 1.89999997615814208984f) + (v_625 * 1.29999995231628417969f)) + (1.5f * sin(((v_625 * 0.69999998807907104492f) - (v_624 * 0.40000000596046447754f))))) + WaterFsUniforms.detailPhase_wakeAmp_surfScale.x))))));
          var v_802 : f32;
          var v_803 : f32;
          if ((WaterFsUniforms.wakeOffset_presScale_histGain.z > 1.0f)) {
            let v_804 = (floor(((v_800 * 3.0f) + 0.5f)) * 0.3333333432674407959f);
            v_802 = (floor(((v_801 * 3.0f) + 0.5f)) * 0.3333333432674407959f);
            v_803 = v_804;
          } else {
            v_802 = v_801;
            v_803 = v_800;
          }
          let v_805 = v_803;
          let v_806 = (0.55000001192092895508f * v_802);
          v_790 = mix((v_789 * (1.0f + (0.10000000149011611938f * v_805))), (vec3<f32>(0.69999998807907104492f, 0.81999999284744262695f, 0.83999997377395629883f) * v_16), vec3<f32>(v_806, v_806, v_806));
        }
      }
      let v_807 = v_790;
      var v_808 : vec2<f32>;
      switch(0u) {
        default: {
          var v_809 : bool;
          if ((v_28 != 0i)) {
            v_809 = (WaterFsUniforms.shoreFoam_gustOffset.x <= 0.0f);
          } else {
            v_809 = true;
          }
          var v_810 : bool;
          if (!(v_809)) {
            v_810 = (v_30 <= 0.0f);
          } else {
            v_810 = true;
          }
          if (v_810) {
            v_808 = vec2<f32>();
            break;
          }
          let v_811 = max((v_29.x - WaterFsUniforms.shoreFoam_gustOffset.y), 0.0f);
          let v_812 = (1.0f - smoothstep(0.30000001192092895508f, 1.60000002384185791016f, v_811));
          let v_813 = (v_9 * 0.44999998807907104492f);
          let v_814 = floor(v_813);
          let v_815 = fract(v_813);
          let v_816 = ((v_815 * v_815) * (vec2<f32>(3.0f) - (v_815 * 2.0f)));
          let v_817 = v_816.x;
          let v_818 = (0.64999997615814208984f * mix(mix(fract((sin(dot(v_814, vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_814 + vec2<f32>(1.0f, 0.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_817), mix(fract((sin(dot((v_814 + vec2<f32>(0.0f, 1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_814 + vec2<f32>(1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_817), v_816.y));
          let v_819 = ((v_9 * 1.29999995231628417969f) + vec2<f32>(17.0f));
          let v_820 = floor(v_819);
          let v_821 = fract(v_819);
          let v_822 = ((v_821 * v_821) * (vec2<f32>(3.0f) - (v_821 * 2.0f)));
          let v_823 = v_822.x;
          let v_824 = (v_818 + (0.34999999403953552246f * mix(mix(fract((sin(dot(v_820, vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_820 + vec2<f32>(1.0f, 0.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_823), mix(fract((sin(dot((v_820 + vec2<f32>(0.0f, 1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_820 + vec2<f32>(1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_823), v_822.y)));
          v_808 = ((vec2<f32>(v_812, (((1.0f - smoothstep(0.05000000074505805969f, 0.40000000596046447754f, v_811)) * smoothstep(0.44999998807907104492f, 0.69999998807907104492f, v_824)) * (1.0f - smoothstep(150.0f, 350.0f, length(v_489))))) * v_30) * WaterFsUniforms.shoreFoam_gustOffset.x);
        }
      }
      let v_825 = v_808;
      let v_826 = (0.40000000596046447754f * v_825.y);
      let v_827 = (v_696 * v_760);
      let v_828 = mix(mix((v_807 * (1.0f - (0.11999999731779098511f * v_825.x))), (vec3<f32>(0.66000002622604370117f, 0.80000001192092895508f, 0.81999999284744262695f) * v_16), vec3<f32>(v_826, v_826, v_826)), v_660, vec3<f32>(v_827, v_827, v_827));
      var v_829 : vec4<f32>;
      switch(0u) {
        default: {
          let v_830 = smoothstep(0.5f, 1.0f, v_539);
          if ((v_830 <= 0.0f)) {
            v_829 = vec4<f32>();
            break;
          }
          var v_831 : f32;
          var v_832 : vec3<f32>;
          {
            var v_833 : vec3<f32>;
            v_833 = vec3<f32>();
            var v_834 : f32;
            v_834 = 0.0f;
            var v_835 : i32;
            v_835 = -4i;
            loop {
              var v_836 : vec3<f32>;
              var v_837 : f32;
              let v_838 = v_835;
              let v_839 = v_834;
              let v_840 = v_833;
              if ((v_838 <= 10i)) {
                let v_841 = f32(v_838);
                let v_842 = (v_649.y - ((v_841 * 2.0f) * WaterFsUniforms.objectLives_reflTexel.w));
                var v_843 : bool;
                if (!((v_842 < 0.0f))) {
                  v_843 = (v_842 > 1.0f);
                } else {
                  v_843 = true;
                }
                if (v_843) {
                  v_836 = v_840;
                  v_837 = v_839;
                  continue;
                }
                let v_844 = textureSampleLevel(reflectionTexture, reflectionSmp, vec2<f32>(v_649.x, v_842), 0.0f);
                let v_845 = ((smoothstep(0.20000000298023223877f, 0.36000001430511474609f, (v_844.x - v_844.z)) * smoothstep(0.51999998092651367188f, 0.69999998807907104492f, v_844.y)) * (1.0f - (abs(v_841) / select(12.0f, 6.0f, (v_838 < 0i)))));
                let v_846 = (v_845 > v_839);
                let v_847 = select(v_840, v_844.xyz, vec3<bool>(v_846, v_846, v_846));
                let v_848 = select(v_839, v_845, v_846);
                v_836 = v_847;
                v_837 = v_848;
                continue;
              } else {
                v_831 = v_839;
                v_832 = v_840;
                break;
              }

              continuing {
                let v_849 = v_837;
                v_833 = v_836;
                v_834 = v_849;
                v_835 = (v_838 + 1i);
              }
            }
          }
          let v_850 = v_832;
          v_829 = vec4<f32>(v_850.x, v_850.y, v_850.z, ((floor((((v_831 * (mix(0.25f, 1.0f, step(-0.34999999403953552246f, (sin((((v_32 * 1.89999997615814208984f) + (1.39999997615814208984f * sin((v_33 * 0.55000001192092895508f)))) + WaterFsUniforms.detailPhase_wakeAmp_surfScale.x)) + (0.60000002384185791016f * sin((((v_33 * 2.70000004768371582031f) - (v_32 * 0.80000001192092895508f)) + WaterFsUniforms.detailPhase_wakeAmp_surfScale.y)))))) * mix(1.0f, 0.75f, v_35))) * 3.0f) + 0.30000001192092895508f)) * 0.3333333432674407959f) * v_830));
        }
      }
      let v_851 = v_829;
      let v_852 = (v_851.w * v_648);
      let v_853 = mix(v_828, v_851.xyz, vec3<f32>(v_852, v_852, v_852));
      var v_854 : f32;
      switch(0u) {
        default: {
          if ((WaterFsUniforms.flagsB.x == 0i)) {
            v_854 = 1.0f;
            break;
          }
          let v_855 = WaterFsUniforms.sunDirection_waterShadowFloor.w;
          var v_856 : f32;
          switch(0u) {
            default: {
              let v_857 = (v_619 * transpose(WaterFsUniforms.lightViewProjection));
              let v_858 = v_857.w;
              let v_859 = (v_857.xyz / vec3<f32>(v_858, v_858, v_858));
              let v_860 = v_859.x;
              let v_861 = ((v_860 * 0.5f) + 0.5f);
              let v_862 = v_859.y;
              let v_863 = (0.5f - (v_862 * 0.5f));
              let v_864 = v_859.z;
              let v_865 = max(abs(v_860), abs(v_862));
              var v_866 : bool;
              if ((v_861 > 0.0f)) {
                v_866 = (v_861 < 1.0f);
              } else {
                v_866 = false;
              }
              var v_867 : bool;
              if (v_866) {
                v_867 = (v_863 > 0.0f);
              } else {
                v_867 = false;
              }
              var v_868 : bool;
              if (v_867) {
                v_868 = (v_863 < 1.0f);
              } else {
                v_868 = false;
              }
              var v_869 : bool;
              if (v_868) {
                v_869 = (v_864 > 0.0f);
              } else {
                v_869 = false;
              }
              var v_870 : bool;
              if (v_869) {
                v_870 = (v_864 < 1.0f);
              } else {
                v_870 = false;
              }
              var v_871 : f32;
              if (v_870) {
                v_871 = select(1.0f, 0.0f, ((v_864 - 0.00018000000272877514f) > textureSampleLevel(shadowMap, shadowSmp, vec2<f32>(v_861, v_863), 0.0f).x));
              } else {
                v_871 = 1.0f;
              }
              let v_872 = v_871;
              if ((WaterFsUniforms.flagsB.y == 0i)) {
                v_856 = v_872;
                break;
              }
              let v_873 = (1.0f - smoothstep(0.69999998807907104492f, 0.94999998807907104492f, v_865));
              if ((v_873 >= 1.0f)) {
                v_856 = v_872;
                break;
              }
              let v_874 = (v_619 * transpose(WaterFsUniforms.farLightViewProjection));
              let v_875 = v_874.w;
              let v_876 = (v_874.xyz / vec3<f32>(v_875, v_875, v_875));
              let v_877 = v_876.x;
              let v_878 = ((v_877 * 0.5f) + 0.5f);
              let v_879 = v_876.y;
              let v_880 = (0.5f - (v_879 * 0.5f));
              let v_881 = v_876.z;
              var v_882 : bool;
              if ((v_878 > 0.0f)) {
                v_882 = (v_878 < 1.0f);
              } else {
                v_882 = false;
              }
              var v_883 : bool;
              if (v_882) {
                v_883 = (v_880 > 0.0f);
              } else {
                v_883 = false;
              }
              var v_884 : bool;
              if (v_883) {
                v_884 = (v_880 < 1.0f);
              } else {
                v_884 = false;
              }
              var v_885 : bool;
              if (v_884) {
                v_885 = (v_881 > 0.0f);
              } else {
                v_885 = false;
              }
              var v_886 : bool;
              if (v_885) {
                v_886 = (v_881 < 1.0f);
              } else {
                v_886 = false;
              }
              var v_887 : f32;
              if (v_886) {
                v_887 = mix(select(1.0f, 0.0f, ((v_881 - 0.00011454545165179297f) > textureSampleLevel(farShadowMap, farShadowSmp, vec2<f32>(v_878, v_880), 0.0f).x)), 1.0f, smoothstep(0.80000001192092895508f, 0.98000001907348632812f, max(abs(v_877), abs(v_879))));
              } else {
                v_887 = 1.0f;
              }
              v_856 = mix(v_887, v_872, v_873);
            }
          }
          v_854 = mix(v_855, 1.0f, v_856);
        }
      }
      let v_888 = ((v_853 * v_854) + v_540);
      v_8 = vec4<f32>(v_888.x, v_888.y, v_888.z, 1.0f);
    }
  }
  v = v_8;
}

@fragment
fn main(@builtin(position) v_889 : vec4<f32>, @location(1u) v_890 : vec4<f32>, @location(2u) v_891 : vec3<f32>, @location(3u) v_892 : vec3<f32>) -> @location(0u) vec4<f32> {
  main_inner(v_889, v_890, v_891, v_892);
  return v;
}
