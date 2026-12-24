diagnostic(off, derivative_uniformity);

@group(2u) @binding(0u) var albedoTex : texture_2d<f32>;

@group(2u) @binding(1u) var albedoSmp : sampler;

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
}

@group(3u) @binding(0u) var<uniform> WaterFsUniforms : S;

struct S_1 {
  playerWakeOrigins : array<vec4<f32>, 64u>,
  playerWakeParameters : array<vec4<f32>, 64u>,
}

@group(3u) @binding(1u) var<uniform> WaterFsLegacyWakes : S_1;

var<private> v : vec4<f32>;

fn main_inner(v_1 : vec4<f32>, v_2 : vec2<f32>, v_3 : vec4<f32>, v_4 : vec3<f32>, v_5 : vec3<f32>) {
  var v_6 : array<vec2<f32>, 4u>;
  var v_7 : array<f32, 4u>;
  var v_8 : array<f32, 4u>;
  var v_9 : vec4<f32>;
  switch(0u) {
    default: {
      let v_10 = v_4.xz;
      let v_11 = (max(length(dpdx(v_10)), length(dpdy(v_10))) * WaterFsUniforms.detailPhase_wakeAmp_surfScale.w);
      let v_12 = (v_10 - WaterFsUniforms.wavePatch.xy);
      let v_13 = length(v_12);
      let v_14 = WaterFsUniforms.flagsA.y;
      var v_15 : bool;
      if ((v_14 == 1i)) {
        v_15 = (v_13 < WaterFsUniforms.wavePatch.w);
      } else {
        v_15 = false;
      }
      if (v_15) {
        discard;
        return;
      }
      var v_16 : bool;
      if ((v_14 == 2i)) {
        v_16 = (v_13 >= WaterFsUniforms.wavePatch.w);
      } else {
        v_16 = false;
      }
      if (v_16) {
        discard;
        return;
      }
      let v_17 = WaterFsUniforms.waterLight_glintSheen.xyz;
      let v_18 = (((textureSample(albedoTex, albedoSmp, v_2).xyz * WaterFsUniforms.objectColor.xyz) * v_3.xyz) * v_17);
      let v_19 = normalize(v_5);
      var v_20 : f32;
      var v_21 : vec4<f32>;
      var v_22 : i32;
      switch(0u) {
        default: {
          let v_23 = WaterFsUniforms.flagsB.z;
          if ((v_23 == 0i)) {
            v_20 = 0.0f;
            v_21 = vec4<f32>(64.0f, 25.0f, 0.0f, 1.0f);
            v_22 = v_23;
            break;
          }
          let v_24 = WaterFsUniforms.atlasRect;
          let v_25 = ((v_10 - v_24.xy) * v_24.zw);
          let v_26 = min(v_25, (vec2<f32>(1.0f) - v_25));
          let v_27 = smoothstep(0.0f, 0.00999999977648258209f, min(v_26.x, v_26.y));
          let v_28 = textureSampleLevel(waterAtlas, waterAtlasSmp, clamp(v_25, vec2<f32>(), vec2<f32>(1.0f)), 0.0f);
          v_20 = v_27;
          v_21 = vec4<f32>((v_28.x * 63.75f), (v_28.y * 25.5f), v_28.z, v_28.w);
          v_22 = v_23;
        }
      }
      let v_29 = v_22;
      let v_30 = v_21;
      let v_31 = v_20;
      let v_32 = (0.18000000715255737305f + ((0.81999999284744262695f * smoothstep(0.10000000149011611938f, 0.64999997615814208984f, v_30.w)) * (1.0f - (0.40000000596046447754f * smoothstep(0.30000001192092895508f, 0.80000001192092895508f, v_30.z)))));
      let v_33 = v_4.z;
      let v_34 = v_4.x;
      let v_35 = (1.0f - smoothstep(28.0f, 100.0f, abs((v_34 - (12.0f - (0.09000000357627868652f * v_33))))));
      let v_36 = mix((1.0f - ((0.81999999284744262695f * v_35) * smoothstep(-190.0f, -55.0f, v_33))), v_32, v_31);
      var v_37 : f32;
      var v_38 : bool;
      var v_39 : i32;
      switch(0u) {
        default: {
          let v_40 = WaterFsUniforms.flagsC.x;
          let v_41 = (v_40 != 0i);
          var v_42 : bool;
          if (v_41) {
            v_42 = (WaterFsUniforms.flagsA.z == 0i);
          } else {
            v_42 = true;
          }
          if (v_42) {
            v_37 = 0.0f;
            v_38 = v_41;
            v_39 = v_40;
            break;
          }
          let v_43 = ((v_10 + (vec2<f32>(sin(((v_33 * 0.06100000068545341492f) + 1.29999995231628417969f)), sin(((v_34 * 0.05299999937415122986f) + 0.40000000596046447754f))) * 9.0f)) + (vec2<f32>(sin(((v_33 * 0.23000000417232513428f) + (v_34 * 0.07000000029802322388f))), sin(((v_34 * 0.18999999761581420898f) - (v_33 * 0.05000000074505805969f)))) * 3.0f));
          var v_44 : f32;
          {
            var v_45 : f32;
            v_45 = 0.0f;
            var v_46 : i32;
            v_46 = 0i;
            loop {
              let v_47 = v_46;
              let v_48 = v_45;
              if ((v_47 < 4i)) {
                continue;
              } else {
                v_44 = v_48;
                break;
              }

              continuing {
                v_45 = (v_48 + sin((dot(WaterFsUniforms.gustWaves[v_47].xy, v_43) - WaterFsUniforms.gustWaves[v_47].z)));
                v_46 = (v_47 + 1i);
              }
            }
          }
          let v_49 = (smoothstep(1.29999995231628417969f, 2.5f, v_44) * smoothstep(0.34999999403953552246f, 0.80000001192092895508f, v_36));
          let v_50 = WaterFsUniforms.squallWater.w;
          var v_51 : bool;
          if ((v_50 > 0.0f)) {
            v_51 = (WaterFsUniforms.squallWater.z > 0.0f);
          } else {
            v_51 = false;
          }
          var v_52 : f32;
          if (v_51) {
            v_52 = max(v_49, ((0.5f * v_50) * (1.0f - smoothstep(0.80000001192092895508f, 1.70000004768371582031f, (length((v_10 - WaterFsUniforms.squallWater.xy)) / WaterFsUniforms.squallWater.z)))));
          } else {
            v_52 = v_49;
          }
          v_37 = v_52;
          v_38 = v_41;
          v_39 = v_40;
        }
      }
      let v_53 = v_39;
      let v_54 = v_38;
      let v_55 = v_37;
      var v_56 : vec4<f32>;
      switch(0u) {
        default: {
          let v_57 = WaterFsUniforms.vesselShape.x;
          var v_58 : bool;
          if (!((v_57 < 0.0f))) {
            v_58 = (WaterFsUniforms.vesselMotion.y <= 0.0f);
          } else {
            v_58 = true;
          }
          if (v_58) {
            v_56 = vec4<f32>();
            break;
          }
          let v_59 = WaterFsUniforms.vesselOrigin;
          let v_60 = (v_10 - v_59.xy);
          let v_61 = vec2<f32>(-(WaterFsUniforms.vesselOrigin.w), WaterFsUniforms.vesselOrigin.z);
          let v_62 = v_59.zw;
          let v_63 = dot(v_60, v_62);
          let v_64 = WaterFsUniforms.vesselMotion.x;
          let v_65 = (v_63 / v_64);
          let v_66 = (v_57 - v_65);
          var v_67 : bool;
          if (!((v_65 <= 0.0f))) {
            v_67 = (v_65 >= WaterFsUniforms.vesselMotion.z);
          } else {
            v_67 = true;
          }
          var v_68 : bool;
          if (!(v_67)) {
            v_68 = (v_66 <= 0.0f);
          } else {
            v_68 = true;
          }
          var v_69 : bool;
          if (!(v_68)) {
            v_69 = (v_66 >= WaterFsUniforms.vesselMotion.w);
          } else {
            v_69 = true;
          }
          if (v_69) {
            v_56 = vec4<f32>();
            break;
          }
          let v_70 = dot(v_60, v_61);
          let v_71 = sqrt(((v_70 * v_70) + 4.0f));
          let v_72 = WaterFsUniforms.vesselShape.z;
          let v_73 = (v_71 - (v_72 * v_66));
          let v_74 = abs(v_73);
          let v_75 = WaterFsUniforms.vesselShape.w;
          if ((v_74 >= v_75)) {
            v_56 = vec4<f32>();
            break;
          }
          let v_76 = WaterFsUniforms.vesselShape.y;
          let v_77 = (v_75 * v_75);
          let v_78 = (1.0f - ((v_73 * v_73) / v_77));
          let v_79 = ((6.28318548202514648438f / v_76) * v_73);
          let v_80 = cos(v_79);
          let v_81 = (((v_80 * v_78) * v_78) * v_78);
          let v_82 = (v_78 * (v_78 * ((((-6.28318548202514648438f / v_76) * sin(v_79)) * v_78) - (((v_80 * 6.0f) * v_73) / v_77))));
          let v_83 = WaterFsUniforms.vesselMotion.z;
          let v_84 = sin(((3.14159274101257324219f * v_65) / v_83));
          let v_85 = WaterFsUniforms.vesselMotion.w;
          let v_86 = sin(((3.14159274101257324219f * v_66) / v_85));
          let v_87 = (v_84 * v_84);
          let v_88 = (v_86 * v_86);
          let v_89 = ((3.14159274101257324219f / v_83) * sin(((6.28318548202514648438f * v_65) / v_83)));
          let v_90 = (v_87 * v_88);
          let v_91 = (v_90 * v_82);
          let v_92 = ((v_62 * (((((v_89 * v_88) - (v_87 * ((3.14159274101257324219f / v_85) * sin(((6.28318548202514648438f * v_66) / v_85))))) * v_81) + (v_91 * v_72)) / v_64)) + (v_61 * ((v_91 * v_70) / v_71)));
          v_56 = (vec4<f32>((v_90 * v_81), v_92.x, v_92.y, 0.0f) * WaterFsUniforms.vesselMotion.y);
        }
      }
      let v_93 = v_56;
      var v_94 : vec4<f32>;
      var v_95 : f32;
      switch(0u) {
        default: {
          let v_96 = WaterFsUniforms.stormArea.z;
          var v_97 : bool;
          if (!((v_96 <= 0.0f))) {
            v_97 = (WaterFsUniforms.stormArea.w <= 0.0f);
          } else {
            v_97 = true;
          }
          if (v_97) {
            v_94 = vec4<f32>();
            v_95 = v_96;
            break;
          }
          let v_98 = (v_10 - WaterFsUniforms.stormArea.xy);
          let v_99 = (v_96 * v_96);
          let v_100 = (dot(v_98, v_98) / v_99);
          if ((v_100 >= 1.0f)) {
            v_94 = vec4<f32>();
            v_95 = v_96;
            break;
          }
          let v_101 = (1.0f - v_100);
          let v_102 = ((v_101 * v_101) * v_101);
          v_6 = array<vec2<f32>, 4u>(vec2<f32>(-0.27000001072883605957f, -0.31999999284744262695f), vec2<f32>(-0.37999999523162841797f, -0.25999999046325683594f), vec2<f32>(-0.15999999642372131348f, -0.30000001192092895508f), vec2<f32>(-0.46999999880790710449f, -0.18000000715255737305f));
          v_7 = array<f32, 4u>(0.80000001192092895508f, 0.40000000596046447754f, 0.21999999880790710449f, 0.11999999731779098511f);
          v_8 = array<f32, 4u>(0.0f, 1.10000002384185791016f, 2.70000004768371582031f, 4.19999980926513671875f);
          let v_103 = (dot(v_98, vec2<f32>(-0.01300000026822090149f, 0.01700000092387199402f)) - WaterFsUniforms.stormMotion.z);
          var v_104 : vec4<f32>;
          {
            var v_105 : vec4<f32>;
            v_105 = vec4<f32>();
            var v_106 : i32;
            v_106 = 0i;
            loop {
              let v_107 = v_106;
              let v_108 = v_105;
              if ((v_107 < 4i)) {
                continue;
              } else {
                v_104 = v_108;
                break;
              }

              continuing {
                let v_109 = &(v_8[v_107]);
                let v_110 = (v_103 + (*(v_109) * 0.73000001907348632812f));
                let v_111 = (0.85000002384185791016f * cos(v_110));
                let v_112 = &(v_6[v_107]);
                let v_113 = (((dot(v_98, *(v_112)) + (0.85000002384185791016f * sin(v_110))) + *(v_109)) - WaterFsUniforms.stormPhase[v_107]);
                let v_114 = (WaterFsUniforms.stormArea.w * v_7[v_107]);
                let v_115 = ((2.0f * v_113) + 0.40000000596046447754f);
                let v_116 = (v_114 * (sin(v_113) + (0.11999999731779098511f * sin(v_115))));
                let v_117 = (v_114 * (cos(v_113) + (0.23999999463558197021f * cos(v_115))));
                let v_118 = ((((v_98 * ((-6.0f * v_101) * v_101)) / vec2<f32>(v_99, v_99)) * v_116) + ((*(v_112) + (vec2<f32>(-0.01300000026822090149f, 0.01700000092387199402f) * v_111)) * (v_102 * v_117)));
                v_105 = (v_108 + vec4<f32>((v_102 * v_116), v_118.x, v_118.y, 0.0f));
                v_106 = (v_107 + 1i);
              }
            }
          }
          v_94 = v_104;
          v_95 = v_96;
        }
      }
      let v_119 = v_95;
      let v_120 = v_94;
      var v_121 : vec4<f32>;
      {
        var v_122 : vec4<f32>;
        v_122 = vec4<f32>();
        var v_123 : i32;
        v_123 = 0i;
        loop {
          var v_124 : vec4<f32>;
          let v_125 = v_123;
          let v_126 = v_122;
          if ((v_125 < 4i)) {
            let v_127 = WaterFsUniforms.radialOrigin[v_125];
            let v_128 = v_127.w;
            if ((v_128 <= 0.0f)) {
              v_124 = v_126;
              continue;
            }
            let v_129 = (v_10 - v_127.xy);
            let v_130 = length(v_129);
            let v_131 = v_127.z;
            let v_132 = (v_130 - v_131);
            let v_133 = (v_132 * 0.5f);
            if ((abs(v_133) >= 1.0f)) {
              v_124 = v_126;
              continue;
            }
            let v_134 = (1.0f - (0.25f * (v_132 * v_132)));
            let v_135 = (1.0f - (v_131 / WaterFsUniforms.radialMotion[v_125].y));
            var v_136 : vec2<f32>;
            if ((v_130 > 0.00000999999974737875f)) {
              v_136 = ((v_129 * (((((-2.0f * v_128) * v_135) * v_135) * v_133) * v_134)) / vec2<f32>(v_130, v_130));
            } else {
              v_136 = vec2<f32>();
            }
            let v_137 = v_136;
            v_124 = (v_126 + vec4<f32>(((((v_128 * v_135) * v_135) * v_134) * v_134), v_137.x, v_137.y, 0.0f));
            continue;
          } else {
            v_121 = v_126;
            break;
          }

          continuing {
            v_122 = v_124;
            v_123 = (v_125 + 1i);
          }
        }
      }
      let v_138 = v_121;
      let v_139 = WaterFsUniforms.flagsA.x;
      let v_140 = WaterFsUniforms.flagsA.z;
      let v_141 = (v_139 != 0i);
      var v_142 : vec3<f32>;
      var v_143 : vec3<f32>;
      var v_144 : f32;
      var v_145 : vec3<f32>;
      if (v_141) {
        var v_146 : vec3<f32>;
        {
          var v_147 : vec3<f32>;
          v_147 = vec3<f32>();
          var v_148 : i32;
          v_148 = 0i;
          loop {
            var v_149 : vec3<f32>;
            let v_150 = v_148;
            let v_151 = v_147;
            if ((v_150 < 3i)) {
              let v_152 = WaterFsUniforms.waveParameters[v_150];
              var v_153 : f32;
              if ((v_140 != 0i)) {
                v_153 = (1.0f - smoothstep(0.64999997615814208984f, 2.5f, (length(v_152.xy) * v_11)));
              } else {
                v_153 = 1.0f;
              }
              let v_154 = v_153;
              let v_155 = v_152.xy;
              let v_156 = (dot(v_155, v_10) - v_152.w);
              let v_157 = v_152.z;
              let v_158 = (v_155 * ((v_157 * cos(v_156)) * v_154));
              v_149 = (v_151 + vec3<f32>((v_157 * sin(v_156)), v_158.x, v_158.y));
              continue;
            } else {
              v_146 = v_151;
              break;
            }

            continuing {
              v_147 = v_149;
              v_148 = (v_150 + 1i);
            }
          }
        }
        let v_159 = v_146;
        let v_160 = WaterFsUniforms.cameraPosition_crossingTime.w;
        var v_161 : vec3<f32>;
        switch(0u) {
          default: {
            let v_162 = (v_10 - WaterFsUniforms.wakeOffset_presScale_histGain.xy);
            let v_163 = (24.0f - v_162.x);
            let v_164 = (v_163 * 0.25f);
            let v_165 = (v_160 - v_164);
            let v_166 = WaterFsUniforms.detailPhase_wakeAmp_surfScale.z;
            var v_167 : bool;
            if (!((v_166 == 0.0f))) {
              v_167 = (v_164 <= 0.0f);
            } else {
              v_167 = true;
            }
            var v_168 : bool;
            if (!(v_167)) {
              v_168 = (v_164 >= 12.0f);
            } else {
              v_168 = true;
            }
            var v_169 : bool;
            if (!(v_168)) {
              v_169 = (v_165 <= 0.0f);
            } else {
              v_169 = true;
            }
            var v_170 : bool;
            if (!(v_169)) {
              v_170 = (v_165 >= 12.0f);
            } else {
              v_170 = true;
            }
            if (v_170) {
              v_161 = vec3<f32>();
              break;
            }
            let v_171 = (v_162.y + 8.0f);
            let v_172 = sqrt(((v_171 * v_171) + 0.25f));
            let v_173 = (v_172 - (2.40000009536743164062f * v_165));
            if ((abs(v_173) >= 5.0f)) {
              v_161 = vec3<f32>();
              break;
            }
            let v_174 = (1.0f - ((v_173 * v_173) * 0.03999999910593032837f));
            let v_175 = (1.04719758033752441406f * v_173);
            let v_176 = sin(v_175);
            let v_177 = (((v_176 * v_174) * v_174) * v_174);
            let v_178 = (v_174 * (v_174 * (((1.04719758033752441406f * cos(v_175)) * v_174) - (((v_176 * 6.0f) * v_173) * 0.03999999910593032837f))));
            let v_179 = sin((v_163 * 0.06544984877109527588f));
            let v_180 = sin((v_165 * 0.26179939508438110352f));
            let v_181 = (v_179 * v_179);
            let v_182 = (v_180 * v_180);
            let v_183 = (0.26179939508438110352f * sin((v_163 * 0.13089969754219055176f)));
            let v_184 = (v_181 * v_182);
            let v_185 = (v_184 * v_178);
            v_161 = (vec3<f32>((v_184 * v_177), (((((v_183 * v_182) - (v_181 * (0.26179939508438110352f * sin((v_165 * 0.52359879016876220703f))))) * v_177) + (v_185 * 2.40000009536743164062f)) * -0.25f), ((v_185 * v_171) / v_172)) * v_166);
          }
        }
        let v_186 = v_161;
        var v_187 : f32;
        var v_188 : vec3<f32>;
        var v_189 : i32;
        switch(0u) {
          default: {
            let v_190 = WaterFsUniforms.flagsD.x;
            if ((v_190 != 0i)) {
              var v_191 : f32;
              var v_192 : vec3<f32>;
              switch(0u) {
                default: {
                  let v_193 = textureDimensions(objectWakeData, 0i);
                  let v_194 = vec2<f32>(f32(v_193.x), f32(v_193.y));
                  if ((WaterFsUniforms.flagsD.w != 0i)) {
                    let v_195 = ((v_10 - WaterFsUniforms.stampRect.xy) * WaterFsUniforms.stampRect.z);
                    let v_196 = v_195.x;
                    let v_197 = WaterFsUniforms.stampRect.w;
                    var v_198 : bool;
                    if ((v_196 >= v_197)) {
                      v_198 = (v_195.y >= v_197);
                    } else {
                      v_198 = false;
                    }
                    var v_199 : bool;
                    if (v_198) {
                      v_199 = (v_196 <= (1.0f - v_197));
                    } else {
                      v_199 = false;
                    }
                    var v_200 : bool;
                    if (v_199) {
                      v_200 = (v_195.y <= (1.0f - v_197));
                    } else {
                      v_200 = false;
                    }
                    if (v_200) {
                      let v_201 = textureSampleLevel(stampField, stampFieldSmp, v_195, 0.0f);
                      v_191 = v_201.w;
                      v_192 = v_201.xyz;
                      break;
                    }
                    let v_202 = WaterFsUniforms.flagsE.x;
                    var v_203 : f32;
                    var v_204 : vec3<f32>;
                    {
                      var v_205 : vec3<f32>;
                      v_205 = vec3<f32>();
                      var v_206 : f32;
                      v_206 = 0.0f;
                      var v_207 : i32;
                      v_207 = 0i;
                      loop {
                        var v_208 : vec3<f32>;
                        var v_209 : f32;
                        let v_210 = v_207;
                        let v_211 = v_206;
                        let v_212 = v_205;
                        if ((v_210 < 256i)) {
                          if ((v_210 >= v_202)) {
                            v_203 = v_211;
                            v_204 = v_212;
                            break;
                          }
                          let v_213 = i32((textureSampleLevel(objectWakeData, objectWakeSmp, ((vec2<f32>(f32(v_210), 2.0f) + vec2<f32>(0.5f)) / v_194), 0.0f).x + 0.5f));
                          let v_214 = f32(v_213);
                          let v_215 = textureSampleLevel(objectWakeData, objectWakeSmp, ((vec2<f32>(v_214, 0.0f) + vec2<f32>(0.5f)) / v_194), 0.0f);
                          let v_216 = textureSampleLevel(objectWakeData, objectWakeSmp, ((vec2<f32>(v_214, 1.0f) + vec2<f32>(0.5f)) / v_194), 0.0f);
                          var v_217 : bool;
                          if ((v_213 >= WaterFsUniforms.flagsD.z)) {
                            v_217 = (WaterFsUniforms.objectLives_reflTexel.y > 0.0f);
                          } else {
                            v_217 = false;
                          }
                          var v_218 : f32;
                          if (v_217) {
                            v_218 = WaterFsUniforms.objectLives_reflTexel.y;
                          } else {
                            v_218 = WaterFsUniforms.objectLives_reflTexel.x;
                          }
                          let v_219 = v_218;
                          var v_220 : f32;
                          var v_221 : vec3<f32>;
                          switch(0u) {
                            default: {
                              let v_222 = (v_10 - v_215.xy);
                              let v_223 = v_215.zw;
                              let v_224 = dot(v_222, v_223);
                              let v_225 = v_216.x;
                              if ((abs(v_224) >= v_225)) {
                                v_220 = v_211;
                                v_221 = vec3<f32>();
                                break;
                              }
                              let v_226 = vec2<f32>(-(v_215.w), v_215.z);
                              let v_227 = dot(v_222, v_226);
                              let v_228 = sqrt(((v_227 * v_227) + 0.25f));
                              let v_229 = v_216.y;
                              let v_230 = v_216.w;
                              let v_231 = (v_229 - (v_224 * v_230));
                              let v_232 = ((v_228 - 0.89999997615814208984f) - (2.40000009536743164062f * v_231));
                              var v_233 : bool;
                              if (!((v_232 <= -7.0f))) {
                                v_233 = (v_232 >= 2.0f);
                              } else {
                                v_233 = true;
                              }
                              if (v_233) {
                                v_220 = v_211;
                                v_221 = vec3<f32>();
                                break;
                              }
                              let v_234 = (0.25f + (0.25f * step(0.0f, v_232)));
                              let v_235 = (v_232 * v_232);
                              let v_236 = max(0.0f, (1.0f - ((v_235 * v_234) * v_234)));
                              let v_237 = (v_232 + 4.5f);
                              let v_238 = max(0.0f, (1.0f - ((v_237 * v_237) * 0.15999999642372131348f)));
                              let v_239 = (((v_236 * v_236) * v_236) - (((0.28000000119209289551f * v_238) * v_238) * v_238));
                              let v_240 = clamp((v_231 * 1.53846156597137451172f), 0.0f, 1.0f);
                              let v_241 = (0.25f * v_219);
                              let v_242 = clamp(((v_231 - ((0.75f * v_219) - (v_225 * v_230))) / v_241), 0.0f, 1.0f);
                              let v_243 = ((v_240 * v_240) * (3.0f - (2.0f * v_240)));
                              let v_244 = (1.0f - ((v_242 * v_242) * (3.0f - (2.0f * v_242))));
                              let v_245 = smoothstep(0.0f, 0.30000001192092895508f, v_229);
                              let v_246 = ((v_245 * v_243) * v_244);
                              let v_247 = (1.57079637050628662109f * (v_224 / v_225));
                              let v_248 = cos(v_247);
                              let v_249 = (v_248 * v_248);
                              let v_250 = ((((v_223 * ((((-3.14159274101257324219f / v_225) * v_248) * sin(v_247)) * v_239)) + (((v_226 * (v_227 / v_228)) + (v_223 * (2.40000009536743164062f * v_230))) * (v_249 * ((((((-6.0f * v_232) * v_234) * v_234) * v_236) * v_236) + (((v_237 * 0.26879999041557312012f) * v_238) * v_238))))) * v_246) - (v_223 * (((v_230 * v_249) * v_239) * (v_245 * (((((6.0f * v_240) * (1.0f - v_240)) * 1.53846156597137451172f) * v_244) - ((((v_243 * 6.0f) * v_242) * (1.0f - v_242)) / v_241))))));
                              let v_251 = max(0.0f, (1.0f - (v_235 * 4.93827152252197265625f)));
                              let v_252 = ((0.55000001192092895508f + (0.22499999403953552246f * sin(((2.29999995231628417969f * v_224) + (3.0f * v_231))))) + (0.22499999403953552246f * sin(((5.09999990463256835938f * v_224) - (4.19999980926513671875f * v_231)))));
                              let v_253 = v_216.z;
                              v_220 = (v_211 + ((((((clamp((v_253 * 0.55555558204650878906f), 0.0f, 1.0f) * v_249) * v_246) * v_251) * v_251) * v_251) * v_252));
                              v_221 = (vec3<f32>(((v_246 * v_249) * v_239), v_250.x, v_250.y) * v_253);
                            }
                          }
                          let v_254 = v_221;
                          let v_255 = v_220;
                          v_208 = (v_212 + v_254);
                          v_209 = v_255;
                          continue;
                        } else {
                          v_203 = v_211;
                          v_204 = v_212;
                          break;
                        }

                        continuing {
                          let v_256 = v_209;
                          v_205 = v_208;
                          v_206 = v_256;
                          v_207 = (v_210 + 1i);
                        }
                      }
                    }
                    let v_257 = v_204;
                    v_191 = v_203;
                    v_192 = v_257;
                    break;
                  }
                  let v_258 = WaterFsUniforms.flagsD.y;
                  var v_259 : f32;
                  var v_260 : vec3<f32>;
                  {
                    var v_261 : vec3<f32>;
                    v_261 = vec3<f32>();
                    var v_262 : f32;
                    v_262 = 0.0f;
                    var v_263 : i32;
                    v_263 = 0i;
                    loop {
                      var v_264 : vec3<f32>;
                      var v_265 : f32;
                      let v_266 = v_263;
                      let v_267 = v_262;
                      let v_268 = v_261;
                      if ((v_266 < 256i)) {
                        if ((v_266 >= v_258)) {
                          v_259 = v_267;
                          v_260 = v_268;
                          break;
                        }
                        let v_269 = f32(v_266);
                        let v_270 = textureSampleLevel(objectWakeData, objectWakeSmp, ((vec2<f32>(v_269, 0.0f) + vec2<f32>(0.5f)) / v_194), 0.0f);
                        let v_271 = textureSampleLevel(objectWakeData, objectWakeSmp, ((vec2<f32>(v_269, 1.0f) + vec2<f32>(0.5f)) / v_194), 0.0f);
                        var v_272 : bool;
                        if ((v_266 >= WaterFsUniforms.flagsD.z)) {
                          v_272 = (WaterFsUniforms.objectLives_reflTexel.y > 0.0f);
                        } else {
                          v_272 = false;
                        }
                        var v_273 : f32;
                        if (v_272) {
                          v_273 = WaterFsUniforms.objectLives_reflTexel.y;
                        } else {
                          v_273 = WaterFsUniforms.objectLives_reflTexel.x;
                        }
                        let v_274 = v_273;
                        var v_275 : f32;
                        var v_276 : vec3<f32>;
                        switch(0u) {
                          default: {
                            let v_277 = (v_10 - v_270.xy);
                            let v_278 = v_270.zw;
                            let v_279 = dot(v_277, v_278);
                            let v_280 = v_271.x;
                            if ((abs(v_279) >= v_280)) {
                              v_275 = v_267;
                              v_276 = vec3<f32>();
                              break;
                            }
                            let v_281 = vec2<f32>(-(v_270.w), v_270.z);
                            let v_282 = dot(v_277, v_281);
                            let v_283 = sqrt(((v_282 * v_282) + 0.25f));
                            let v_284 = v_271.y;
                            let v_285 = v_271.w;
                            let v_286 = (v_284 - (v_279 * v_285));
                            let v_287 = ((v_283 - 0.89999997615814208984f) - (2.40000009536743164062f * v_286));
                            var v_288 : bool;
                            if (!((v_287 <= -7.0f))) {
                              v_288 = (v_287 >= 2.0f);
                            } else {
                              v_288 = true;
                            }
                            if (v_288) {
                              v_275 = v_267;
                              v_276 = vec3<f32>();
                              break;
                            }
                            let v_289 = (0.25f + (0.25f * step(0.0f, v_287)));
                            let v_290 = (v_287 * v_287);
                            let v_291 = max(0.0f, (1.0f - ((v_290 * v_289) * v_289)));
                            let v_292 = (v_287 + 4.5f);
                            let v_293 = max(0.0f, (1.0f - ((v_292 * v_292) * 0.15999999642372131348f)));
                            let v_294 = (((v_291 * v_291) * v_291) - (((0.28000000119209289551f * v_293) * v_293) * v_293));
                            let v_295 = clamp((v_286 * 1.53846156597137451172f), 0.0f, 1.0f);
                            let v_296 = (0.25f * v_274);
                            let v_297 = clamp(((v_286 - ((0.75f * v_274) - (v_280 * v_285))) / v_296), 0.0f, 1.0f);
                            let v_298 = ((v_295 * v_295) * (3.0f - (2.0f * v_295)));
                            let v_299 = (1.0f - ((v_297 * v_297) * (3.0f - (2.0f * v_297))));
                            let v_300 = smoothstep(0.0f, 0.30000001192092895508f, v_284);
                            let v_301 = ((v_300 * v_298) * v_299);
                            let v_302 = (1.57079637050628662109f * (v_279 / v_280));
                            let v_303 = cos(v_302);
                            let v_304 = (v_303 * v_303);
                            let v_305 = ((((v_278 * ((((-3.14159274101257324219f / v_280) * v_303) * sin(v_302)) * v_294)) + (((v_281 * (v_282 / v_283)) + (v_278 * (2.40000009536743164062f * v_285))) * (v_304 * ((((((-6.0f * v_287) * v_289) * v_289) * v_291) * v_291) + (((v_292 * 0.26879999041557312012f) * v_293) * v_293))))) * v_301) - (v_278 * (((v_285 * v_304) * v_294) * (v_300 * (((((6.0f * v_295) * (1.0f - v_295)) * 1.53846156597137451172f) * v_299) - ((((v_298 * 6.0f) * v_297) * (1.0f - v_297)) / v_296))))));
                            let v_306 = max(0.0f, (1.0f - (v_290 * 4.93827152252197265625f)));
                            let v_307 = ((0.55000001192092895508f + (0.22499999403953552246f * sin(((2.29999995231628417969f * v_279) + (3.0f * v_286))))) + (0.22499999403953552246f * sin(((5.09999990463256835938f * v_279) - (4.19999980926513671875f * v_286)))));
                            let v_308 = v_271.z;
                            v_275 = (v_267 + ((((((clamp((v_308 * 0.55555558204650878906f), 0.0f, 1.0f) * v_304) * v_301) * v_306) * v_306) * v_306) * v_307));
                            v_276 = (vec3<f32>(((v_301 * v_304) * v_294), v_305.x, v_305.y) * v_308);
                          }
                        }
                        let v_309 = v_276;
                        let v_310 = v_275;
                        v_264 = (v_268 + v_309);
                        v_265 = v_310;
                        continue;
                      } else {
                        v_259 = v_267;
                        v_260 = v_268;
                        break;
                      }

                      continuing {
                        let v_311 = v_265;
                        v_261 = v_264;
                        v_262 = v_311;
                        v_263 = (v_266 + 1i);
                      }
                    }
                  }
                  let v_312 = v_260;
                  v_191 = v_259;
                  v_192 = v_312;
                }
              }
              let v_313 = v_192;
              v_187 = v_191;
              v_188 = v_313;
              v_189 = v_190;
              break;
            }
            let v_314 = min(WaterFsUniforms.flagsD.y, 64i);
            var v_315 : f32;
            var v_316 : f32;
            var v_317 : vec2<f32>;
            var v_318 : vec2<f32>;
            {
              var v_319 : f32;
              v_319 = 0.0f;
              var v_320 : vec2<f32>;
              v_320 = vec2<f32>();
              var v_321 : vec2<f32>;
              v_321 = vec2<f32>();
              var v_322 : f32;
              v_322 = 0.0f;
              var v_323 : i32;
              v_323 = 0i;
              loop {
                var v_324 : f32;
                var v_325 : vec2<f32>;
                var v_326 : vec2<f32>;
                var v_327 : f32;
                let v_328 = v_323;
                let v_329 = v_322;
                let v_330 = v_321;
                let v_331 = v_320;
                let v_332 = v_319;
                if ((v_328 < v_314)) {
                  let v_333 = WaterFsLegacyWakes.playerWakeOrigins[v_328];
                  let v_334 = WaterFsLegacyWakes.playerWakeParameters[v_328];
                  let v_335 = (v_10 - v_333.xy);
                  let v_336 = v_333.zw;
                  let v_337 = vec2<f32>(-(v_333.w), v_333.z);
                  let v_338 = dot(v_335, v_336);
                  let v_339 = v_334.x;
                  if ((abs(v_338) >= v_339)) {
                    v_324 = v_332;
                    v_325 = v_331;
                    v_326 = v_330;
                    v_327 = v_329;
                    continue;
                  }
                  let v_340 = v_334.w;
                  let v_341 = (v_334.y - (v_338 * v_340));
                  var v_342 : bool;
                  if (!((v_341 <= 0.40000000596046447754f))) {
                    v_342 = (v_341 >= 20.0f);
                  } else {
                    v_342 = true;
                  }
                  if (v_342) {
                    v_324 = v_332;
                    v_325 = v_331;
                    v_326 = v_330;
                    v_327 = v_329;
                    continue;
                  }
                  let v_343 = dot(v_335, v_337);
                  let v_344 = sqrt(((v_343 * v_343) + 0.25f));
                  let v_345 = ((v_344 - 0.89999997615814208984f) - (1.60000002384185791016f * v_341));
                  if ((abs(v_345) >= 4.5f)) {
                    v_324 = v_332;
                    v_325 = v_331;
                    v_326 = v_330;
                    v_327 = v_329;
                    continue;
                  }
                  let v_346 = (v_339 * v_339);
                  let v_347 = (1.0f - ((v_338 * v_338) / v_346));
                  let v_348 = (1.0f - ((v_345 * v_345) * 0.04938271641731262207f));
                  let v_349 = ((v_347 * v_347) * v_347);
                  let v_350 = ((v_348 * v_348) * v_348);
                  let v_351 = (-(v_336) * v_340);
                  let v_352 = ((v_337 * (v_343 / v_344)) - (v_351 * 1.60000002384185791016f));
                  let v_353 = (v_349 * v_350);
                  let v_354 = ((v_336 * (((((-6.0f * v_338) / v_346) * v_347) * v_347) * v_350)) + (v_352 * (v_349 * (((v_345 * -0.29629629850387573242f) * v_348) * v_348))));
                  let v_355 = clamp((v_341 - 0.40000000596046447754f), 0.0f, 1.0f);
                  let v_356 = clamp(((v_341 - 14.0f) * 0.16666667163372039795f), 0.0f, 1.0f);
                  let v_357 = ((v_355 * v_355) * (3.0f - (2.0f * v_355)));
                  let v_358 = (1.0f - ((v_356 * v_356) * (3.0f - (2.0f * v_356))));
                  let v_359 = (v_357 * v_358);
                  let v_360 = (1.04719758033752441406f * (v_345 - (1.39999997615814208984f * v_341)));
                  let v_361 = sin(v_360);
                  let v_362 = v_334.z;
                  let v_363 = ((v_362 * v_359) * v_361);
                  let v_364 = (v_330 + ((v_354 * v_363) + ((((v_351 * (((((6.0f * v_355) * (1.0f - v_355)) * v_358) - ((v_357 * v_356) * (1.0f - v_356))) * v_361)) + ((v_352 - (v_351 * 1.39999997615814208984f)) * (v_359 * (1.04719758033752441406f * cos(v_360))))) * v_362) * v_353)));
                  v_324 = (v_332 + (v_353 * v_363));
                  v_325 = (v_331 + v_354);
                  v_326 = v_364;
                  v_327 = (v_329 + v_353);
                  continue;
                } else {
                  v_315 = v_329;
                  v_316 = v_332;
                  v_317 = v_331;
                  v_318 = v_330;
                  break;
                }

                continuing {
                  let v_365 = v_327;
                  let v_366 = v_326;
                  let v_367 = v_325;
                  v_319 = v_324;
                  v_320 = v_367;
                  v_321 = v_366;
                  v_322 = v_365;
                  v_323 = (v_328 + 1i);
                }
              }
            }
            let v_368 = v_318;
            let v_369 = v_317;
            let v_370 = v_316;
            let v_371 = v_315;
            let v_372 = (1.0f + (v_371 * v_371));
            let v_373 = sqrt(v_372);
            let v_374 = (v_368 - (v_369 * ((v_370 * v_371) / v_372)));
            v_187 = 0.0f;
            v_188 = (vec3<f32>(v_370, v_374.x, v_374.y) / vec3<f32>(v_373, v_373, v_373));
            v_189 = v_190;
          }
        }
        let v_375 = v_189;
        let v_376 = v_188;
        let v_377 = v_187;
        let v_378 = ((((v_186 + v_376) + v_93.xyz) + v_120.xyz) + v_138.xyz);
        let v_379 = (v_159.yz + v_378.yz);
        var v_380 : vec2<f32>;
        if ((v_14 != 0i)) {
          let v_381 = WaterFsUniforms.wavePatch.w;
          let v_382 = WaterFsUniforms.wavePatch.z;
          let v_383 = (v_381 - v_382);
          let v_384 = clamp(((v_13 - v_382) / v_383), 0.0f, 1.0f);
          let v_385 = max(v_13, 0.00100000004749745131f);
          v_380 = ((v_379 * (1.0f - ((v_384 * v_384) * (3.0f - (2.0f * v_384))))) + (((v_12 * (((-6.0f * v_384) * (1.0f - v_384)) / v_383)) / vec2<f32>(v_385, v_385)) * (v_159.x + v_378.x)));
        } else {
          v_380 = v_379;
        }
        let v_386 = v_380;
        var v_387 : bool;
        if ((v_140 != 0i)) {
          v_387 = (v_375 == 0i);
        } else {
          v_387 = false;
        }
        var v_388 : vec2<f32>;
        if (v_387) {
          v_388 = (v_386 * mix(0.55000001192092895508f, 1.0f, v_36));
        } else {
          v_388 = v_386;
        }
        let v_389 = v_388;
        let v_390 = normalize(vec3<f32>(-(v_389.x), 1.0f, -(v_389.y)));
        let v_391 = (v_18 * (vec3<f32>(0.77999997138977050781f, 0.93999999761581420898f, 1.0f) * (0.94999998807907104492f + (0.34999999403953552246f * dot(v_390.xz, vec2<f32>(0.69999998807907104492f))))));
        v_142 = v_378;
        v_143 = v_390;
        v_144 = v_377;
        v_145 = v_391;
      } else {
        v_142 = vec3<f32>();
        v_143 = v_19;
        v_144 = 0.0f;
        v_145 = (v_18 * vec3<f32>(0.72000002861022949219f, 0.89999997615814208984f, 1.0f));
      }
      let v_392 = v_145;
      let v_393 = v_144;
      let v_394 = v_143;
      let v_395 = v_142;
      let v_396 = (v_140 != 0i);
      var v_397 : vec3<f32>;
      var v_398 : vec3<f32>;
      if (v_396) {
        let v_399 = ((dot(vec2<f32>(-0.60000002384185791016f, -0.80000001192092895508f), v_10) * 1.64999997615814208984f) - WaterFsUniforms.detailPhase_wakeAmp_surfScale.x);
        let v_400 = ((dot(vec2<f32>(0.80000001192092895508f, -0.60000002384185791016f), v_10) * 3.70000004768371582031f) - WaterFsUniforms.detailPhase_wakeAmp_surfScale.y);
        let v_401 = (v_394.xz + (((((vec2<f32>(-0.60000002384185791016f, -0.80000001192092895508f) * cos(v_399)) * (1.0f - smoothstep(0.64999997615814208984f, 2.5f, (1.64999997615814208984f * v_11)))) + (((vec2<f32>(0.80000001192092895508f, -0.60000002384185791016f) * cos(v_400)) * 0.44999998807907104492f) * (1.0f - smoothstep(0.64999997615814208984f, 2.5f, (3.70000004768371582031f * v_11))))) * mix(0.00400000018998980522f, 0.03500000014901161194f, v_36)) * (1.0f + (1.20000004768371582031f * v_55))));
        let v_402 = normalize(vec3<f32>(v_401.x, v_394.y, v_401.y));
        let v_403 = (v_392 * mix(vec3<f32>(0.97000002861022949219f, 1.00999999046325683594f, 1.0f), vec3<f32>(1.03999996185302734375f, 1.07000005245208740234f, 0.98000001907348632812f), vec3<f32>(v_36, v_36, v_36)));
        let v_404 = ((1.0f - smoothstep(0.80000001192092895508f, 2.0f, v_30.y)) * v_31);
        let v_405 = ((1.0f - smoothstep(0.5f, 4.0f, v_30.x)) * v_31);
        let v_406 = (0.34999999403953552246f * v_404);
        let v_407 = ((mix(v_403, ((v_403 * vec3<f32>(1.05999994277954101562f, 1.10000002384185791016f, 1.0f)) + vec3<f32>(0.01999999955296516418f, 0.02999999932944774628f, 0.00999999977648258209f)), vec3<f32>(v_406, v_406, v_406)) * (1.0f + (0.05999999865889549255f * v_405))) * (1.0f - (0.14000000059604644775f * v_55)));
        v_397 = v_402;
        v_398 = v_407;
      } else {
        v_397 = v_394;
        v_398 = v_392;
      }
      let v_408 = v_398;
      let v_409 = v_397;
      var v_410 : f32;
      var v_411 : vec2<f32>;
      var v_412 : i32;
      switch(0u) {
        default: {
          let v_413 = WaterFsUniforms.flagsE.y;
          if ((v_413 == 0i)) {
            v_410 = 0.0f;
            v_411 = vec2<f32>();
            v_412 = v_413;
            break;
          }
          let v_414 = (v_10 - WaterFsUniforms.historyRect.xy);
          let v_415 = WaterFsUniforms.historyRect.z;
          let v_416 = (v_414 * v_415);
          let v_417 = (min(v_416, (vec2<f32>(1.0f) - v_416)) * (1.0f / v_415));
          let v_418 = smoothstep(0.0f, WaterFsUniforms.historyRect.w, min(v_417.x, v_417.y));
          if ((v_418 <= 0.0f)) {
            v_410 = 0.0f;
            v_411 = vec2<f32>();
            v_412 = v_413;
            break;
          }
          let v_419 = max(f32(textureDimensions(historyField, 0i).x), 1.0f);
          let v_420 = (1.0f / v_419);
          let v_421 = textureSampleLevel(historyField, historyFieldSmp, v_416, 0.0f);
          let v_422 = vec2<f32>(v_420, 0.0f);
          let v_423 = textureSampleLevel(historyField, historyFieldSmp, (v_416 + v_422), 0.0f).y;
          let v_424 = WaterFsUniforms.historyDecode.x;
          let v_425 = WaterFsUniforms.historyDecode.y;
          let v_426 = (textureSampleLevel(historyField, historyFieldSmp, (v_416 - v_422), 0.0f).y - v_424);
          let v_427 = vec2<f32>(0.0f, v_420);
          let v_428 = (textureSampleLevel(historyField, historyFieldSmp, (v_416 + v_427), 0.0f).y - v_424);
          let v_429 = (textureSampleLevel(historyField, historyFieldSmp, (v_416 - v_427), 0.0f).y - v_424);
          let v_430 = dot(v_10, vec2<f32>(-0.60000002384185791016f, -0.80000001192092895508f));
          let v_431 = dot(v_10, vec2<f32>(0.80000001192092895508f, -0.60000002384185791016f));
          let v_432 = ((0.25f * sin((((v_431 * 3.40000009536743164062f) + (1.60000002384185791016f * sin((v_430 * 0.44999998807907104492f)))) + (0.80000001192092895508f * sin(((v_430 * 1.29999995231628417969f) + (v_431 * 0.69999998807907104492f))))))) * (0.60000002384185791016f + (0.40000000596046447754f * sin(((v_430 * 0.89999997615814208984f) + (2.0f * sin((v_431 * 1.10000002384185791016f))))))));
          let v_433 = (v_418 * smoothstep((v_432 + 0.30000001192092895508f), (v_432 + 0.64999997615814208984f), v_421.x));
          let v_434 = (1.0f - smoothstep(0.34999999403953552246f, 0.89999997615814208984f, v_11));
          let v_435 = (2.0f / (v_419 * v_415));
          let v_436 = ((((vec2<f32>((v_425 * ((v_423 - v_424) - v_426)), (v_425 * (v_428 - v_429))) / vec2<f32>(v_435, v_435)) * WaterFsUniforms.wakeOffset_presScale_histGain.w) * v_418) * v_434);
          v_410 = v_433;
          v_411 = v_436;
          v_412 = v_413;
        }
      }
      let v_437 = v_412;
      let v_438 = v_411;
      let v_439 = v_410;
      var v_440 : f32;
      if (v_396) {
        v_440 = mix(1.25f, 0.85000002384185791016f, v_36);
      } else {
        v_440 = 1.0f;
      }
      let v_441 = (v_438 * v_440);
      var v_442 : vec3<f32>;
      var v_443 : vec3<f32>;
      if ((v_437 != 0i)) {
        let v_444 = v_409.y;
        let v_445 = normalize(vec3<f32>((v_409.x - (v_441.x * v_444)), v_444, (v_409.z - (v_441.y * v_444))));
        let v_446 = (v_408 * (1.0f + (0.34999999403953552246f * dot(v_441, vec2<f32>(0.69999998807907104492f)))));
        v_442 = v_445;
        v_443 = v_446;
      } else {
        v_442 = v_409;
        v_443 = v_408;
      }
      let v_447 = v_443;
      let v_448 = v_442;
      let v_449 = (WaterFsUniforms.flagsC.y != 0i);
      var v_450 : vec3<f32>;
      var v_451 : vec3<f32>;
      if (v_449) {
        let v_452 = max(f32(textureDimensions(nordicTile, 0i).x), 1.0f);
        let v_453 = vec2<f32>(v_452, v_452);
        let v_454 = (((v_10 * vec2<f32>(0.28000000119209289551f, 0.18000000715255737305f)) - WaterFsUniforms.shoreFoam_gustOffset.zw) / v_453);
        let v_455 = smoothstep(0.20000000298023223877f, 0.69999998807907104492f, textureSampleLevel(nordicTile, nordicTileSmp, v_454, 0.0f).z);
        let v_456 = WaterFsUniforms.nordicPhase.x;
        let v_457 = ((vec2<f32>((0.63999998569488525391f * dot(v_10, vec2<f32>(0.95999997854232788086f, -0.28000000119209289551f))), dot(v_10, vec2<f32>(0.28000000119209289551f, 0.95999997854232788086f))) * 4.0f) - vec2<f32>(0.0f, v_456));
        let v_458 = log2(max(1.0f, (v_11 * 4.0f)));
        let v_459 = (textureSampleLevel(nordicTile, nordicTileSmp, (v_457 / v_453), v_458).xy - vec2<f32>(0.50196081399917602539f));
        let v_460 = WaterFsUniforms.nordicPhase.y;
        let v_461 = ((vec2<f32>((0.63999998569488525391f * dot(v_10, vec2<f32>(0.57200002670288085938f, 0.81999999284744262695f))), dot(v_10, vec2<f32>(-0.81999999284744262695f, 0.57200002670288085938f))) * 10.0f) - vec2<f32>(0.0f, v_460));
        let v_462 = log2(max(1.0f, (v_11 * 10.0f)));
        let v_463 = (textureSampleLevel(nordicTile, nordicTileSmp, (v_461 / v_453), v_462).xy - vec2<f32>(0.50196081399917602539f));
        let v_464 = WaterFsUniforms.nordicPhase.z;
        let v_465 = ((vec2<f32>((0.63999998569488525391f * dot(v_10, vec2<f32>(0.70399999618530273438f, -0.70999997854232788086f))), dot(v_10, vec2<f32>(0.70999997854232788086f, 0.70399999618530273438f))) * 17.0f) - vec2<f32>(0.0f, v_464));
        let v_466 = log2(max(1.0f, (v_11 * 17.0f)));
        let v_467 = (textureSampleLevel(nordicTile, nordicTileSmp, (v_465 / v_453), v_466).xy - vec2<f32>(0.50196081399917602539f));
        let v_468 = WaterFsUniforms.nordicPhase.w;
        let v_469 = ((vec2<f32>((0.63999998569488525391f * dot(v_10, vec2<f32>(0.99800002574920654297f, -0.05999999865889549255f))), dot(v_10, vec2<f32>(0.05999999865889549255f, 0.99800002574920654297f))) * 32.0f) - vec2<f32>(0.0f, v_468));
        let v_470 = log2(max(1.0f, (v_11 * 32.0f)));
        let v_471 = (textureSampleLevel(nordicTile, nordicTileSmp, (v_469 / v_453), v_470).xy - vec2<f32>(0.50196081399917602539f));
        let v_472 = (((((vec2<f32>(0.95999997854232788086f, -0.28000000119209289551f) * (0.63999998569488525391f * v_459.x)) + (vec2<f32>(0.28000000119209289551f, 0.95999997854232788086f) * v_459.y)) + ((((vec2<f32>(0.57200002670288085938f, 0.81999999284744262695f) * (0.63999998569488525391f * v_463.x)) + (vec2<f32>(-0.81999999284744262695f, 0.57200002670288085938f) * v_463.y)) + ((vec2<f32>(0.70399999618530273438f, -0.70999997854232788086f) * (0.63999998569488525391f * v_467.x)) + (vec2<f32>(0.70999997854232788086f, 0.70399999618530273438f) * v_467.y))) * 0.87000000476837158203f)) + (((vec2<f32>(0.99800002574920654297f, -0.05999999865889549255f) * (0.63999998569488525391f * v_471.x)) + (vec2<f32>(0.05999999865889549255f, 0.99800002574920654297f) * v_471.y)) * 0.55000001192092895508f)) * (0.31999999284744262695f + (0.75999999046325683594f * v_455)));
        let v_473 = WaterFsUniforms.nordicOptions.x;
        var v_474 : vec2<f32>;
        if ((v_473 == 1.0f)) {
          v_474 = (v_472 * 0.5f);
        } else {
          v_474 = v_472;
        }
        let v_475 = v_474;
        var v_476 : vec2<f32>;
        if ((v_473 == 2.0f)) {
          v_476 = (v_475 * 1.5f);
        } else {
          v_476 = v_475;
        }
        let v_477 = v_476;
        var v_478 : vec2<f32>;
        if (v_396) {
          v_478 = (v_477 * mix(0.44999998807907104492f, 1.0f, v_36));
        } else {
          v_478 = v_477;
        }
        let v_479 = v_478;
        let v_480 = normalize((v_448 - (vec3<f32>(v_479.x, 0.0f, v_479.y) * v_448.y)));
        let v_481 = WaterFsUniforms.nordicOptions.z;
        let v_482 = (v_481 == 1.0f);
        let v_483 = (v_481 == 2.0f);
        let v_484 = select(select(vec3<f32>(0.02500000037252902985f, 0.28999999165534973145f, 0.36000001430511474609f), vec3<f32>(0.04500000178813934326f, 0.25f, 0.43999999761581420898f), vec3<bool>(v_482, v_482, v_482)), vec3<f32>(0.05000000074505805969f, 0.33000001311302185059f, 0.28999999165534973145f), vec3<bool>(v_483, v_483, v_483));
        var v_485 : bool;
        if (v_396) {
          v_485 = (v_29 != 0i);
        } else {
          v_485 = false;
        }
        var v_486 : vec3<f32>;
        if (v_485) {
          v_486 = (v_484 + ((vec3<f32>(0.15999999642372131348f, 0.15000000596046447754f, 0.03999999910593032837f) * exp((vec3<f32>(-1.12999999523162841797f, -0.41999998688697814941f, -0.28999999165534973145f) * v_30.y))) * v_31));
        } else {
          v_486 = v_484;
        }
        let v_487 = ((v_486 * v_17) * (1.0f + clamp(dot(v_479, vec2<f32>(0.64999997615814208984f, 1.14999997615814208984f)), -0.36000001430511474609f, 0.43999999761581420898f)));
        v_450 = v_480;
        v_451 = v_487;
      } else {
        v_450 = v_448;
        v_451 = v_447;
      }
      let v_488 = v_451;
      let v_489 = v_450;
      let v_490 = (WaterFsUniforms.cameraPosition_crossingTime.xyz - v_4);
      let v_491 = normalize(v_490);
      var v_492 : vec3<f32>;
      var v_493 : f32;
      switch(0u) {
        default: {
          let v_494 = WaterFsUniforms.highlightTint_windowLight.w;
          let v_495 = WaterFsUniforms.flagsC.z;
          var v_496 : bool;
          if ((v_495 != 0i)) {
            v_496 = (v_494 <= 0.0f);
          } else {
            v_496 = true;
          }
          if (v_496) {
            v_492 = vec3<f32>();
            v_493 = v_494;
            break;
          }
          let v_497 = textureDimensions(lightClusters, 0i);
          let v_498 = vec2<f32>(f32(v_497.x), f32(v_497.y));
          var v_499 : vec2<i32>;
          var v_500 : bool;
          switch(0u) {
            default: {
              let v_501 = (v_495 == 2i);
              if (v_501) {
                v_499 = vec2<i32>(0i, WaterFsUniforms.flagsC.w);
                v_500 = v_501;
                break;
              }
              let v_502 = WaterFsUniforms.lightClusterLayout.x;
              let v_503 = floor((v_10 / vec2<f32>(v_502, v_502)));
              let v_504 = WaterFsUniforms.lightClusterLayout.y;
              let v_505 = vec2<f32>(v_504, v_504);
              let v_506 = (v_503 - (v_505 * floor((v_503 / v_505))));
              let v_507 = (i32(WaterFsUniforms.lightClusterLayout.z) + ((i32(v_506.y) * i32(v_504)) + i32(v_506.x)));
              let v_508 = textureSampleLevel(lightClusters, lightClustersSmp, ((vec2<f32>(vec2<i32>((v_507 % 256i), (v_507 / 256i))) + vec2<f32>(0.5f)) / v_498), 0.0f);
              v_499 = vec2<i32>(i32(v_508.x), i32(v_508.y));
              v_500 = v_501;
            }
          }
          let v_509 = v_500;
          let v_510 = v_499;
          let v_511 = reflect(-(v_491), v_489);
          var v_512 : vec3<f32>;
          {
            var v_513 : vec3<f32>;
            v_513 = vec3<f32>();
            var v_514 : i32;
            v_514 = 0i;
            loop {
              var v_515 : vec3<f32>;
              let v_516 = v_514;
              let v_517 = v_513;
              if ((v_516 < v_510.y)) {
                var v_518 : i32;
                switch(0u) {
                  default: {
                    if (v_509) {
                      v_518 = v_516;
                      break;
                    }
                    let v_519 = (v_510.x + v_516);
                    let v_520 = (i32(WaterFsUniforms.lightClusterLayout.w) + (v_519 / 4i));
                    let v_521 = textureSampleLevel(lightClusters, lightClustersSmp, ((vec2<f32>(vec2<i32>((v_520 % 256i), (v_520 / 256i))) + vec2<f32>(0.5f)) / v_498), 0.0f);
                    let v_522 = (v_519 % 4i);
                    if ((v_522 == 0i)) {
                      v_518 = i32(v_521.x);
                      break;
                    }
                    if ((v_522 == 1i)) {
                      v_518 = i32(v_521.y);
                      break;
                    }
                    if ((v_522 == 2i)) {
                      v_518 = i32(v_521.z);
                      break;
                    }
                    v_518 = i32(v_521.w);
                  }
                }
                let v_523 = (v_518 * 4i);
                let v_524 = textureSampleLevel(lightClusters, lightClustersSmp, ((vec2<f32>(vec2<i32>((v_523 % 256i), (v_523 / 256i))) + vec2<f32>(0.5f)) / v_498), 0.0f);
                let v_525 = (v_524.xyz - v_4);
                let v_526 = length(v_525);
                let v_527 = v_524.w;
                if ((v_526 >= v_527)) {
                  v_515 = v_517;
                  continue;
                }
                let v_528 = max(v_526, 0.00100000004749745131f);
                let v_529 = (v_525 / vec3<f32>(v_528, v_528, v_528));
                let v_530 = (v_523 + 1i);
                let v_531 = textureSampleLevel(lightClusters, lightClustersSmp, ((vec2<f32>(vec2<i32>((v_530 % 256i), (v_530 / 256i))) + vec2<f32>(0.5f)) / v_498), 0.0f);
                let v_532 = (v_523 + 3i);
                let v_533 = textureSampleLevel(lightClusters, lightClustersSmp, ((vec2<f32>(vec2<i32>((v_532 % 256i), (v_532 / 256i))) + vec2<f32>(0.5f)) / v_498), 0.0f);
                let v_534 = v_533.y;
                var v_535 : f32;
                if ((v_534 >= 0.0f)) {
                  let v_536 = (v_523 + 2i);
                  v_535 = smoothstep(v_534, v_533.x, dot(normalize(textureSampleLevel(lightClusters, lightClustersSmp, ((vec2<f32>(vec2<i32>((v_536 % 256i), (v_536 / 256i))) + vec2<f32>(0.5f)) / v_498), 0.0f).xyz), -(v_529)));
                } else {
                  v_535 = 1.0f;
                }
                let v_537 = v_535;
                let v_538 = (1.0f - (v_526 / v_527));
                let v_539 = pow(max(dot(v_511, v_529), 0.0f), 48.0f);
                v_515 = (v_517 + (v_531.xyz * ((((v_531.w * v_538) * v_538) * v_537) * ((0.15999999642372131348f * max(v_529.y, 0.0f)) + (1.20000004768371582031f * v_539)))));
                continue;
              } else {
                v_512 = v_517;
                break;
              }

              continuing {
                v_513 = v_515;
                v_514 = (v_516 + 1i);
              }
            }
          }
          v_492 = (v_512 * v_494);
          v_493 = v_494;
        }
      }
      let v_540 = v_493;
      let v_541 = v_492;
      if ((WaterFsUniforms.flagsA.w == 0i)) {
        let v_542 = (0.55000001192092895508f * v_439);
        let v_543 = mix(v_488, (vec3<f32>(0.64999997615814208984f, 0.77999997138977050781f, 0.80000001192092895508f) * v_17), vec3<f32>(v_542, v_542, v_542));
        var v_544 : vec3<f32>;
        switch(0u) {
          default: {
            var v_545 : f32;
            switch(0u) {
              default: {
                if ((WaterFsUniforms.flagsB.w == 0i)) {
                  v_545 = -1.0f;
                  break;
                }
                let v_546 = textureSampleLevel(sceneDepth, sceneDepthSmp, (v_1.xy * WaterFsUniforms.sceneDepthParams.zw), 0.0f).x;
                if ((v_546 >= 1.0f)) {
                  v_545 = -1.0f;
                  break;
                }
                let v_547 = WaterFsUniforms.sceneDepthParams.x;
                let v_548 = WaterFsUniforms.sceneDepthParams.y;
                let v_549 = (v_547 * v_548);
                let v_550 = (v_548 - v_547);
                let v_551 = ((v_549 / max((v_548 - (v_546 * v_550)), 0.00000099999999747524f)) - (v_549 / max((v_548 - (v_1.z * v_550)), 0.00000099999999747524f)));
                v_545 = select(v_551, -1.0f, (v_551 < 0.0f));
              }
            }
            let v_552 = v_545;
            if ((v_552 < 0.0f)) {
              v_544 = v_543;
              break;
            }
            let v_553 = length(v_490);
            let v_554 = ((1.0f - smoothstep(0.20000000298023223877f, (2.0f + (0.01499999966472387314f * v_553)), v_552)) * (1.0f - smoothstep(250.0f, 400.0f, v_553)));
            let v_555 = v_4.x;
            let v_556 = v_4.z;
            let v_557 = (v_554 * smoothstep(0.25f, 0.69999998807907104492f, (0.5f + (0.5f * sin(((((v_555 * 1.89999997615814208984f) + (v_556 * 1.29999995231628417969f)) + (1.5f * sin(((v_556 * 0.69999998807907104492f) - (v_555 * 0.40000000596046447754f))))) + WaterFsUniforms.detailPhase_wakeAmp_surfScale.x))))));
            var v_558 : f32;
            var v_559 : f32;
            if ((WaterFsUniforms.wakeOffset_presScale_histGain.z > 1.0f)) {
              let v_560 = (floor(((v_554 * 3.0f) + 0.5f)) * 0.3333333432674407959f);
              v_558 = (floor(((v_557 * 3.0f) + 0.5f)) * 0.3333333432674407959f);
              v_559 = v_560;
            } else {
              v_558 = v_557;
              v_559 = v_554;
            }
            let v_561 = v_559;
            let v_562 = (0.55000001192092895508f * v_558);
            v_544 = mix((v_543 * (1.0f + (0.10000000149011611938f * v_561))), (vec3<f32>(0.69999998807907104492f, 0.81999999284744262695f, 0.83999997377395629883f) * v_17), vec3<f32>(v_562, v_562, v_562));
          }
        }
        let v_563 = v_544;
        var v_564 : vec2<f32>;
        switch(0u) {
          default: {
            var v_565 : bool;
            if ((v_29 != 0i)) {
              v_565 = (WaterFsUniforms.shoreFoam_gustOffset.x <= 0.0f);
            } else {
              v_565 = true;
            }
            var v_566 : bool;
            if (!(v_565)) {
              v_566 = (v_31 <= 0.0f);
            } else {
              v_566 = true;
            }
            if (v_566) {
              v_564 = vec2<f32>();
              break;
            }
            let v_567 = max((v_30.x - WaterFsUniforms.shoreFoam_gustOffset.y), 0.0f);
            let v_568 = (1.0f - smoothstep(0.30000001192092895508f, 1.60000002384185791016f, v_567));
            let v_569 = (v_10 * 0.44999998807907104492f);
            let v_570 = floor(v_569);
            let v_571 = fract(v_569);
            let v_572 = ((v_571 * v_571) * (vec2<f32>(3.0f) - (v_571 * 2.0f)));
            let v_573 = v_572.x;
            let v_574 = (0.64999997615814208984f * mix(mix(fract((sin(dot(v_570, vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_570 + vec2<f32>(1.0f, 0.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_573), mix(fract((sin(dot((v_570 + vec2<f32>(0.0f, 1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_570 + vec2<f32>(1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_573), v_572.y));
            let v_575 = ((v_10 * 1.29999995231628417969f) + vec2<f32>(17.0f));
            let v_576 = floor(v_575);
            let v_577 = fract(v_575);
            let v_578 = ((v_577 * v_577) * (vec2<f32>(3.0f) - (v_577 * 2.0f)));
            let v_579 = v_578.x;
            let v_580 = (v_574 + (0.34999999403953552246f * mix(mix(fract((sin(dot(v_576, vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_576 + vec2<f32>(1.0f, 0.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_579), mix(fract((sin(dot((v_576 + vec2<f32>(0.0f, 1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_576 + vec2<f32>(1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_579), v_578.y)));
            v_564 = ((vec2<f32>(v_568, (((1.0f - smoothstep(0.05000000074505805969f, 0.40000000596046447754f, v_567)) * smoothstep(0.44999998807907104492f, 0.69999998807907104492f, v_580)) * (1.0f - smoothstep(150.0f, 350.0f, length(v_490))))) * v_31) * WaterFsUniforms.shoreFoam_gustOffset.x);
          }
        }
        let v_581 = v_564;
        let v_582 = (0.40000000596046447754f * v_581.y);
        let v_583 = mix((v_563 * (1.0f - (0.11999999731779098511f * v_581.x))), (vec3<f32>(0.66000002622604370117f, 0.80000001192092895508f, 0.81999999284744262695f) * v_17), vec3<f32>(v_582, v_582, v_582));
        var v_584 : f32;
        switch(0u) {
          default: {
            if ((WaterFsUniforms.flagsB.x == 0i)) {
              v_584 = 1.0f;
              break;
            }
            let v_585 = WaterFsUniforms.sunDirection_waterShadowFloor.w;
            var v_586 : f32;
            switch(0u) {
              default: {
                let v_587 = vec4<f32>(v_34, v_4.y, v_33, 1.0f);
                let v_588 = (v_587 * transpose(WaterFsUniforms.lightViewProjection));
                let v_589 = v_588.w;
                let v_590 = (v_588.xyz / vec3<f32>(v_589, v_589, v_589));
                let v_591 = v_590.x;
                let v_592 = ((v_591 * 0.5f) + 0.5f);
                let v_593 = v_590.y;
                let v_594 = (0.5f - (v_593 * 0.5f));
                let v_595 = v_590.z;
                let v_596 = max(abs(v_591), abs(v_593));
                var v_597 : bool;
                if ((v_592 > 0.0f)) {
                  v_597 = (v_592 < 1.0f);
                } else {
                  v_597 = false;
                }
                var v_598 : bool;
                if (v_597) {
                  v_598 = (v_594 > 0.0f);
                } else {
                  v_598 = false;
                }
                var v_599 : bool;
                if (v_598) {
                  v_599 = (v_594 < 1.0f);
                } else {
                  v_599 = false;
                }
                var v_600 : bool;
                if (v_599) {
                  v_600 = (v_595 > 0.0f);
                } else {
                  v_600 = false;
                }
                var v_601 : bool;
                if (v_600) {
                  v_601 = (v_595 < 1.0f);
                } else {
                  v_601 = false;
                }
                var v_602 : f32;
                if (v_601) {
                  v_602 = select(1.0f, 0.0f, ((v_595 - 0.00018000000272877514f) > textureSampleLevel(shadowMap, shadowSmp, vec2<f32>(v_592, v_594), 0.0f).x));
                } else {
                  v_602 = 1.0f;
                }
                let v_603 = v_602;
                if ((WaterFsUniforms.flagsB.y == 0i)) {
                  v_586 = v_603;
                  break;
                }
                let v_604 = (1.0f - smoothstep(0.69999998807907104492f, 0.94999998807907104492f, v_596));
                if ((v_604 >= 1.0f)) {
                  v_586 = v_603;
                  break;
                }
                let v_605 = (v_587 * transpose(WaterFsUniforms.farLightViewProjection));
                let v_606 = v_605.w;
                let v_607 = (v_605.xyz / vec3<f32>(v_606, v_606, v_606));
                let v_608 = v_607.x;
                let v_609 = ((v_608 * 0.5f) + 0.5f);
                let v_610 = v_607.y;
                let v_611 = (0.5f - (v_610 * 0.5f));
                let v_612 = v_607.z;
                var v_613 : bool;
                if ((v_609 > 0.0f)) {
                  v_613 = (v_609 < 1.0f);
                } else {
                  v_613 = false;
                }
                var v_614 : bool;
                if (v_613) {
                  v_614 = (v_611 > 0.0f);
                } else {
                  v_614 = false;
                }
                var v_615 : bool;
                if (v_614) {
                  v_615 = (v_611 < 1.0f);
                } else {
                  v_615 = false;
                }
                var v_616 : bool;
                if (v_615) {
                  v_616 = (v_612 > 0.0f);
                } else {
                  v_616 = false;
                }
                var v_617 : bool;
                if (v_616) {
                  v_617 = (v_612 < 1.0f);
                } else {
                  v_617 = false;
                }
                var v_618 : f32;
                if (v_617) {
                  v_618 = mix(select(1.0f, 0.0f, ((v_612 - 0.00011454545165179297f) > textureSampleLevel(farShadowMap, farShadowSmp, vec2<f32>(v_609, v_611), 0.0f).x)), 1.0f, smoothstep(0.80000001192092895508f, 0.98000001907348632812f, max(abs(v_608), abs(v_610))));
                } else {
                  v_618 = 1.0f;
                }
                v_586 = mix(v_618, v_603, v_604);
              }
            }
            v_584 = mix(v_585, 1.0f, v_586);
          }
        }
        let v_619 = ((v_583 * v_584) + v_541);
        v_9 = vec4<f32>(v_619.x, v_619.y, v_619.z, 1.0f);
        break;
      }
      let v_620 = vec4<f32>(v_34, v_4.y, v_33, 1.0f);
      let v_621 = (v_620 * transpose(WaterFsUniforms.reflectionViewProjection));
      let v_622 = v_621.w;
      let v_623 = max(v_622, 0.00009999999747378752f);
      let v_624 = (v_621.xy / vec2<f32>(v_623, v_623));
      let v_625 = v_4.x;
      let v_626 = v_4.z;
      let v_627 = (vec2<f32>((sin(((v_625 * 0.09000000357627868652f) + WaterFsUniforms.reflectionRipplePhase.x)) + sin(((v_626 * 0.05000000074505805969f) - WaterFsUniforms.reflectionRipplePhase.y))), (sin(((v_626 * 0.07999999821186065674f) + WaterFsUniforms.reflectionRipplePhase.z)) + sin(((v_625 * 0.03999999910593032837f) + WaterFsUniforms.reflectionRipplePhase.w)))) * 0.00249999994412064552f);
      var v_628 : vec2<f32>;
      if (v_141) {
        v_628 = (v_489.xz * 0.07999999821186065674f);
      } else {
        v_628 = v_627;
      }
      let v_629 = v_628;
      var v_630 : bool;
      if (v_396) {
        v_630 = (v_139 == 0i);
      } else {
        v_630 = false;
      }
      var v_631 : vec2<f32>;
      if (v_630) {
        v_631 = ((v_489.xz * 0.05999999865889549255f) + (v_629 * mix(0.25f, 0.75f, v_36)));
      } else {
        v_631 = v_629;
      }
      let v_632 = v_631;
      var v_633 : vec2<f32>;
      var v_634 : f32;
      if (v_449) {
        var v_635 : f32;
        if (v_396) {
          v_635 = (1.0f - smoothstep(0.10000000149011611938f, 0.30000001192092895508f, v_491.y));
        } else {
          v_635 = 0.0f;
        }
        let v_636 = v_635;
        let v_637 = v_489.xz;
        let v_638 = (v_637 * vec2<f32>(-0.09000000357627868652f, -0.23999999463558197021f));
        let v_639 = (v_637 * vec2<f32>(-28.8000011444091796875f, -48.0f));
        let v_640 = vec2<f32>(v_636, v_636);
        let v_641 = mix(((round((v_639 * 0.5f)) * 2.0f) * vec2<f32>(0.00312500004656612873f, 0.00499999988824129105f)), v_638, v_640);
        let v_642 = WaterFsUniforms.nordicOptions.w;
        var v_643 : vec2<f32>;
        if ((v_642 == 1.0f)) {
          v_643 = mix((round(v_639) * vec2<f32>(0.00312500004656612873f, 0.00499999988824129105f)), v_638, v_640);
        } else {
          v_643 = v_641;
        }
        let v_644 = (v_642 == 2.0f);
        v_633 = select(v_643, v_638, vec2<bool>(v_644, v_644));
        v_634 = v_636;
      } else {
        v_633 = v_632;
        v_634 = 0.0f;
      }
      let v_645 = v_634;
      let v_646 = v_633;
      let v_647 = (vec2<f32>(((v_624.x * 0.5f) + 0.5f), (0.5f - (v_624.y * 0.5f))) + vec2<f32>(v_646.x, -(v_646.y)));
      let v_648 = min(v_647, (vec2<f32>(1.0f) - v_647));
      let v_649 = select(smoothstep(0.0f, 0.02500000037252902985f, min(v_648.x, v_648.y)), 0.0f, (v_622 <= 0.0f));
      let v_650 = clamp(v_647, vec2<f32>(0.00400000018998980522f), vec2<f32>(0.99599999189376831055f));
      let v_651 = textureSampleLevel(reflectionTexture, reflectionSmp, v_650, 0.0f);
      let v_652 = v_651.xyz;
      let v_653 = dot(v_489, v_491);
      let v_654 = max(0.0f, v_653);
      let v_655 = (1.0f - v_654);
      let v_656 = (v_655 * v_655);
      let v_657 = mix(0.10000000149011611938f, select(0.41999998688697814941f, 0.29999998211860656738f, v_141), v_656);
      var v_658 : f32;
      if (v_396) {
        v_658 = mix(0.12999999523162841797f, mix(0.37999999523162841797f, 0.25f, v_36), v_656);
      } else {
        v_658 = v_657;
      }
      let v_659 = ((v_658 * (1.0f - (0.5f * v_55))) * v_649);
      let v_660 = mix(v_488, (v_652 * vec3<f32>(0.95999997854232788086f, 0.99000000953674316406f, 1.0f)), vec3<f32>(v_659, v_659, v_659));
      var v_661 : vec3<f32>;
      if (v_449) {
        let v_662 = (0.03999999910593032837f + (0.95999997854232788086f * pow((1.0f - clamp(v_653, 0.0f, 1.0f)), 3.79999995231628417969f)));
        var v_663 : vec3<f32> = v_652;
        v_663.y = max(v_651.y, (0.83999997377395629883f * v_651.z));
        let v_664 = v_663;
        let v_665 = (v_649 * v_662);
        let v_666 = sqrt(mix((v_488 * v_488), (v_664 * v_664), vec3<f32>(v_665, v_665, v_665)));
        let v_667 = dot(v_666, vec3<f32>(0.23999999463558197021f, 0.66000002622604370117f, 0.10000000149011611938f));
        let v_668 = mix((round((v_667 * 13.0f)) * 0.07692307978868484497f), v_667, v_645);
        let v_669 = WaterFsUniforms.nordicOptions.w;
        var v_670 : f32;
        if ((v_669 == 1.0f)) {
          v_670 = mix((round((v_667 * 26.0f)) * 0.03846153989434242249f), v_667, v_645);
        } else {
          v_670 = v_668;
        }
        let v_671 = select(v_670, v_667, (v_669 == 2.0f));
        let v_672 = vec3<f32>(v_671, v_671, v_671);
        let v_673 = mix(((v_666 + v_672) - vec3<f32>(v_667, v_667, v_667)), mix(vec3<f32>(0.01600000075995922089f, 0.09000000357627868652f, 0.18999999761581420898f), vec3<f32>(0.61000001430511474609f, 0.86000001430511474609f, 0.91000002622604370117f), v_672), vec3<f32>(0.18000000715255737305f));
        let v_674 = min(1.0f, (round((pow(max(0.0f, dot(v_489, normalize((v_491 + normalize(WaterFsUniforms.sunDirection_waterShadowFloor.xyz))))), 940.0f) * 4.0f)) * 0.375f));
        let v_675 = WaterFsUniforms.nordicOptions.y;
        var v_676 : f32;
        if ((v_675 == 1.0f)) {
          v_676 = (v_674 * 0.40000000596046447754f);
        } else {
          v_676 = v_674;
        }
        let v_677 = select(v_676, 0.0f, (v_675 == 2.0f));
        v_661 = (mix(v_673, vec3<f32>(0.94999998807907104492f, 0.99000000953674316406f, 1.0f), (WaterFsUniforms.highlightTint_windowLight.xyz * v_677)) + ((vec3<f32>(0.11999999731779098511f, 0.21999999880790710449f, 0.18000000715255737305f) * clamp(v_395.x, 0.0f, 1.0f)) * v_17));
      } else {
        var v_678 : vec3<f32>;
        if (v_141) {
          let v_679 = normalize((v_491 + normalize(WaterFsUniforms.sunDirection_waterShadowFloor.xyz)));
          var v_680 : vec3<f32>;
          if (v_396) {
            v_680 = (vec3<f32>(0.09000000357627868652f, 0.10000000149011611938f, 0.08500000089406967163f) * mix(0.25f, 1.0f, v_36));
          } else {
            v_680 = vec3<f32>(0.28000000119209289551f, 0.25f, 0.17000000178813934326f);
          }
          v_678 = (v_660 + ((v_680 * WaterFsUniforms.highlightTint_windowLight.xyz) * pow(max(dot(v_489, v_679), 0.0f), 96.0f)));
        } else {
          v_678 = v_660;
        }
        v_661 = v_678;
      }
      let v_681 = v_661;
      var v_682 : bool;
      if (!((WaterFsUniforms.detailPhase_wakeAmp_surfScale.z > 0.0f))) {
        v_682 = (WaterFsUniforms.flagsD.y > 0i);
      } else {
        v_682 = true;
      }
      var v_683 : bool;
      if (!(v_682)) {
        v_683 = (WaterFsUniforms.vesselMotion.y > 0.0f);
      } else {
        v_683 = true;
      }
      var v_684 : bool;
      if (!(v_683)) {
        v_684 = (WaterFsUniforms.stormArea.w > 0.0f);
      } else {
        v_684 = true;
      }
      var v_685 : bool;
      if (!(v_684)) {
        v_685 = (v_138.x > 0.0f);
      } else {
        v_685 = true;
      }
      var v_686 : vec3<f32>;
      if (v_685) {
        let v_687 = v_93.x;
        let v_688 = v_120.x;
        let v_689 = ((v_395.x - v_687) - v_688);
        var v_690 : f32;
        if ((WaterFsUniforms.flagsD.x != 0i)) {
          v_690 = (clamp(v_393, 0.0f, 1.0f) * clamp((v_689 * 3.33333325386047363281f), 0.0f, 1.0f));
        } else {
          v_690 = clamp((v_689 * 2.63157892227172851562f), 0.0f, 1.0f);
        }
        let v_691 = (v_690 * 0.64999997615814208984f);
        let v_692 = ((6.28318548202514648438f / max(WaterFsUniforms.vesselShape.y, 0.00100000004749745131f)) * v_687);
        let v_693 = length(vec3<f32>(v_692, v_93.y, v_93.z));
        let v_694 = max(v_691, (0.37999999523162841797f * (smoothstep(0.89999997615814208984f, 0.99000000953674316406f, (v_692 / max(v_693, 0.00009999999747378752f))) * smoothstep(0.11999999731779098511f, 0.5f, v_693))));
        let v_695 = (0.41999998688697814941f * v_688);
        let v_696 = length(vec3<f32>(v_695, v_120.y, v_120.z));
        let v_697 = max(v_694, (0.28000000119209289551f * (smoothstep(0.89999997615814208984f, 0.99000000953674316406f, (v_695 / max(v_696, 0.00009999999747378752f))) * smoothstep(0.11999999731779098511f, 0.5f, v_696))));
        let v_698 = (0.40000000596046447754f * v_138.x);
        let v_699 = length(vec3<f32>(v_698, v_138.y, v_138.z));
        let v_700 = max(v_697, (0.80000001192092895508f * (smoothstep(0.89999997615814208984f, 0.99000000953674316406f, (v_698 / max(v_699, 0.00009999999747378752f))) * smoothstep(0.11999999731779098511f, 0.5f, v_699))));
        let v_701 = (v_10 - WaterFsUniforms.stormArea.xy);
        let v_702 = max(v_119, 1.0f);
        let v_703 = (v_701 / vec2<f32>(v_702, v_702));
        let v_704 = max(0.0f, (1.0f - dot(v_703, v_703)));
        var v_705 : vec3<f32>;
        if ((WaterFsUniforms.stormArea.w > 0.0f)) {
          v_705 = (v_681 * (1.0f - (0.31999999284744262695f * (v_704 * v_704))));
        } else {
          v_705 = v_681;
        }
        v_686 = mix(v_705, (vec3<f32>(0.64999997615814208984f, 0.77999997138977050781f, 0.80000001192092895508f) * v_17), vec3<f32>(v_700, v_700, v_700));
      } else {
        v_686 = v_681;
      }
      let v_706 = (0.55000001192092895508f * v_439);
      let v_707 = mix(v_686, (vec3<f32>(0.64999997615814208984f, 0.77999997138977050781f, 0.80000001192092895508f) * v_17), vec3<f32>(v_706, v_706, v_706));
      var v_708 : vec3<f32>;
      switch(0u) {
        default: {
          var v_709 : f32;
          switch(0u) {
            default: {
              if ((WaterFsUniforms.flagsB.w == 0i)) {
                v_709 = -1.0f;
                break;
              }
              let v_710 = textureSampleLevel(sceneDepth, sceneDepthSmp, (v_1.xy * WaterFsUniforms.sceneDepthParams.zw), 0.0f).x;
              if ((v_710 >= 1.0f)) {
                v_709 = -1.0f;
                break;
              }
              let v_711 = WaterFsUniforms.sceneDepthParams.x;
              let v_712 = WaterFsUniforms.sceneDepthParams.y;
              let v_713 = (v_711 * v_712);
              let v_714 = (v_712 - v_711);
              let v_715 = ((v_713 / max((v_712 - (v_710 * v_714)), 0.00000099999999747524f)) - (v_713 / max((v_712 - (v_1.z * v_714)), 0.00000099999999747524f)));
              v_709 = select(v_715, -1.0f, (v_715 < 0.0f));
            }
          }
          let v_716 = v_709;
          if ((v_716 < 0.0f)) {
            v_708 = v_707;
            break;
          }
          let v_717 = length(v_490);
          let v_718 = ((1.0f - smoothstep(0.20000000298023223877f, (2.0f + (0.01499999966472387314f * v_717)), v_716)) * (1.0f - smoothstep(250.0f, 400.0f, v_717)));
          let v_719 = (v_718 * smoothstep(0.25f, 0.69999998807907104492f, (0.5f + (0.5f * sin(((((v_625 * 1.89999997615814208984f) + (v_626 * 1.29999995231628417969f)) + (1.5f * sin(((v_626 * 0.69999998807907104492f) - (v_625 * 0.40000000596046447754f))))) + WaterFsUniforms.detailPhase_wakeAmp_surfScale.x))))));
          var v_720 : f32;
          var v_721 : f32;
          if ((WaterFsUniforms.wakeOffset_presScale_histGain.z > 1.0f)) {
            let v_722 = (floor(((v_718 * 3.0f) + 0.5f)) * 0.3333333432674407959f);
            v_720 = (floor(((v_719 * 3.0f) + 0.5f)) * 0.3333333432674407959f);
            v_721 = v_722;
          } else {
            v_720 = v_719;
            v_721 = v_718;
          }
          let v_723 = v_721;
          let v_724 = (0.55000001192092895508f * v_720);
          v_708 = mix((v_707 * (1.0f + (0.10000000149011611938f * v_723))), (vec3<f32>(0.69999998807907104492f, 0.81999999284744262695f, 0.83999997377395629883f) * v_17), vec3<f32>(v_724, v_724, v_724));
        }
      }
      let v_725 = v_708;
      var v_726 : vec2<f32>;
      switch(0u) {
        default: {
          var v_727 : bool;
          if ((v_29 != 0i)) {
            v_727 = (WaterFsUniforms.shoreFoam_gustOffset.x <= 0.0f);
          } else {
            v_727 = true;
          }
          var v_728 : bool;
          if (!(v_727)) {
            v_728 = (v_31 <= 0.0f);
          } else {
            v_728 = true;
          }
          if (v_728) {
            v_726 = vec2<f32>();
            break;
          }
          let v_729 = max((v_30.x - WaterFsUniforms.shoreFoam_gustOffset.y), 0.0f);
          let v_730 = (1.0f - smoothstep(0.30000001192092895508f, 1.60000002384185791016f, v_729));
          let v_731 = (v_10 * 0.44999998807907104492f);
          let v_732 = floor(v_731);
          let v_733 = fract(v_731);
          let v_734 = ((v_733 * v_733) * (vec2<f32>(3.0f) - (v_733 * 2.0f)));
          let v_735 = v_734.x;
          let v_736 = (0.64999997615814208984f * mix(mix(fract((sin(dot(v_732, vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_732 + vec2<f32>(1.0f, 0.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_735), mix(fract((sin(dot((v_732 + vec2<f32>(0.0f, 1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_732 + vec2<f32>(1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_735), v_734.y));
          let v_737 = ((v_10 * 1.29999995231628417969f) + vec2<f32>(17.0f));
          let v_738 = floor(v_737);
          let v_739 = fract(v_737);
          let v_740 = ((v_739 * v_739) * (vec2<f32>(3.0f) - (v_739 * 2.0f)));
          let v_741 = v_740.x;
          let v_742 = (v_736 + (0.34999999403953552246f * mix(mix(fract((sin(dot(v_738, vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_738 + vec2<f32>(1.0f, 0.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_741), mix(fract((sin(dot((v_738 + vec2<f32>(0.0f, 1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_738 + vec2<f32>(1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_741), v_740.y)));
          v_726 = ((vec2<f32>(v_730, (((1.0f - smoothstep(0.05000000074505805969f, 0.40000000596046447754f, v_729)) * smoothstep(0.44999998807907104492f, 0.69999998807907104492f, v_742)) * (1.0f - smoothstep(150.0f, 350.0f, length(v_490))))) * v_31) * WaterFsUniforms.shoreFoam_gustOffset.x);
        }
      }
      let v_743 = v_726;
      let v_744 = (0.40000000596046447754f * v_743.y);
      let v_745 = mix((v_725 * (1.0f - (0.11999999731779098511f * v_743.x))), (vec3<f32>(0.66000002622604370117f, 0.80000001192092895508f, 0.81999999284744262695f) * v_17), vec3<f32>(v_744, v_744, v_744));
      let v_746 = WaterFsUniforms.glintColor_glintSparkle;
      var v_747 : bool;
      if (!((v_746.x > 0.0f))) {
        v_747 = (v_746.y > 0.0f);
      } else {
        v_747 = true;
      }
      var v_748 : bool;
      if (!(v_747)) {
        v_748 = (v_746.z > 0.0f);
      } else {
        v_748 = true;
      }
      var v_749 : vec3<f32>;
      if (v_748) {
        var v_750 : f32;
        switch(0u) {
          default: {
            var v_751 : bool;
            if (v_54) {
              v_751 = (v_140 == 0i);
            } else {
              v_751 = true;
            }
            if (v_751) {
              v_750 = 0.0f;
              break;
            }
            let v_752 = normalize(WaterFsUniforms.sunDirection_waterShadowFloor.xyz);
            let v_753 = -(v_491);
            let v_754 = smoothstep(0.89999997615814208984f, 0.98500001430511474609f, dot(reflect(v_753, v_489), v_752));
            if ((v_754 <= 0.0f)) {
              v_750 = 0.0f;
              break;
            }
            let v_755 = (v_10 + (vec2<f32>(sin(((v_33 * 0.82999998331069946289f) + (2.0f * sin((v_34 * 0.31000000238418579102f))))), sin(((v_34 * 0.70999997854232788086f) + (2.0f * sin((v_33 * 0.37000000476837158203f)))))) * 0.89999997615814208984f));
            var v_756 : vec2<f32>;
            {
              var v_757 : vec2<f32>;
              v_757 = vec2<f32>();
              var v_758 : i32;
              v_758 = 0i;
              loop {
                let v_759 = v_758;
                let v_760 = v_757;
                if ((v_759 < 5i)) {
                  continue;
                } else {
                  v_756 = v_760;
                  break;
                }

                continuing {
                  let v_761 = WaterFsUniforms.glitterWaves[v_759].xy;
                  let v_762 = length(v_761);
                  v_757 = (v_760 + ((v_761 / vec2<f32>(v_762, v_762)) * cos((dot(v_761, v_755) - WaterFsUniforms.glitterWaves[v_759].z))));
                  v_758 = (v_759 + 1i);
                }
              }
            }
            let v_763 = v_756;
            let v_764 = dot(reflect(v_753, normalize(vec3<f32>((v_489.x - (0.10999999940395355225f * v_763.x)), v_489.y, (v_489.z - (0.10999999940395355225f * v_763.y))))), v_752);
            let v_765 = (1.0f - (0.00120000005699694157f * (1.0f + (3.0f * min(v_11, 4.0f)))));
            let v_766 = length(v_490);
            let v_767 = ((((v_754 * step(v_765, v_764)) * mix(0.34999999403953552246f, 1.0f, v_36)) * smoothstep(10.0f, 35.0f, v_766)) * (1.0f - (0.89999997615814208984f * WaterFsUniforms.squallWater.w)));
            let v_768 = WaterFsUniforms.glintColor_glintSparkle.w;
            if ((v_768 >= 1.0f)) {
              v_750 = v_767;
              break;
            }
            v_750 = ((v_767 * step(fract((dot(floor((v_755 * 1.70000004768371582031f)), vec2<f32>(0.61799997091293334961f, 0.38190001249313354492f)) * 7.30999994277954101562f)), v_768)) * (1.0f - smoothstep(1.5f, 4.5f, v_11)));
          }
        }
        let v_769 = (0.75f * v_750);
        let v_770 = WaterFsUniforms.waterLight_glintSheen.w;
        var v_771 : f32;
        if ((v_770 > 0.0f)) {
          var v_772 : f32;
          switch(0u) {
            default: {
              var v_773 : bool;
              if (!((v_770 <= 0.0f))) {
                v_773 = (v_53 == 0i);
              } else {
                v_773 = true;
              }
              var v_774 : bool;
              if (!(v_773)) {
                v_774 = (v_140 == 0i);
              } else {
                v_774 = true;
              }
              if (v_774) {
                v_772 = 0.0f;
                break;
              }
              let v_775 = normalize(WaterFsUniforms.sunDirection_waterShadowFloor.xyz);
              let v_776 = reflect(-(v_491), normalize(mix(v_489, vec3<f32>(0.0f, 1.0f, 0.0f), vec3<f32>(0.34999999403953552246f))));
              let v_777 = normalize(v_776.xz);
              let v_778 = normalize(v_775.xz);
              let v_779 = v_778.y;
              let v_780 = v_778.x;
              let v_781 = abs(atan2(((v_777.x * v_779) - (v_777.y * v_780)), dot(v_777, v_778)));
              let v_782 = abs((asin(clamp(v_776.y, -1.0f, 1.0f)) - asin(clamp(v_775.y, -1.0f, 1.0f))));
              let v_783 = ((1.0f - smoothstep(0.03500000014901161194f, 0.09000000357627868652f, v_781)) * (1.0f - smoothstep(0.05999999865889549255f, 0.40000000596046447754f, v_782)));
              let v_784 = length(v_490);
              v_772 = ((v_770 * floor(((((v_783 * mix(0.40000000596046447754f, 1.0f, step(-0.25f, sin((((dot(v_10, v_778) * 1.29999995231628417969f) + (1.60000002384185791016f * sin((dot(v_10, vec2<f32>(-(v_779), v_780)) * 0.44999998807907104492f)))) + WaterFsUniforms.detailPhase_wakeAmp_surfScale.x))))) * ((mix(0.60000002384185791016f, 1.0f, v_36) * smoothstep(10.0f, 35.0f, v_784)) * (1.0f - (0.89999997615814208984f * WaterFsUniforms.squallWater.w)))) * 3.0f) + 0.34999999403953552246f))) * 0.3333333432674407959f);
            }
          }
          v_771 = max(v_769, v_772);
        } else {
          v_771 = v_769;
        }
        let v_785 = v_771;
        v_749 = mix(v_745, v_746.xyz, vec3<f32>(v_785, v_785, v_785));
      } else {
        v_749 = v_745;
      }
      let v_786 = v_749;
      var v_787 : vec4<f32>;
      switch(0u) {
        default: {
          let v_788 = smoothstep(0.5f, 1.0f, v_540);
          if ((v_788 <= 0.0f)) {
            v_787 = vec4<f32>();
            break;
          }
          var v_789 : f32;
          var v_790 : vec3<f32>;
          {
            var v_791 : vec3<f32>;
            v_791 = vec3<f32>();
            var v_792 : f32;
            v_792 = 0.0f;
            var v_793 : i32;
            v_793 = -4i;
            loop {
              var v_794 : vec3<f32>;
              var v_795 : f32;
              let v_796 = v_793;
              let v_797 = v_792;
              let v_798 = v_791;
              if ((v_796 <= 10i)) {
                let v_799 = f32(v_796);
                let v_800 = (v_650.y - ((v_799 * 2.0f) * WaterFsUniforms.objectLives_reflTexel.w));
                var v_801 : bool;
                if (!((v_800 < 0.0f))) {
                  v_801 = (v_800 > 1.0f);
                } else {
                  v_801 = true;
                }
                if (v_801) {
                  v_794 = v_798;
                  v_795 = v_797;
                  continue;
                }
                let v_802 = textureSampleLevel(reflectionTexture, reflectionSmp, vec2<f32>(v_650.x, v_800), 0.0f);
                let v_803 = ((smoothstep(0.20000000298023223877f, 0.36000001430511474609f, (v_802.x - v_802.z)) * smoothstep(0.51999998092651367188f, 0.69999998807907104492f, v_802.y)) * (1.0f - (abs(v_799) / select(12.0f, 6.0f, (v_796 < 0i)))));
                let v_804 = (v_803 > v_797);
                let v_805 = select(v_798, v_802.xyz, vec3<bool>(v_804, v_804, v_804));
                let v_806 = select(v_797, v_803, v_804);
                v_794 = v_805;
                v_795 = v_806;
                continue;
              } else {
                v_789 = v_797;
                v_790 = v_798;
                break;
              }

              continuing {
                let v_807 = v_795;
                v_791 = v_794;
                v_792 = v_807;
                v_793 = (v_796 + 1i);
              }
            }
          }
          let v_808 = v_790;
          v_787 = vec4<f32>(v_808.x, v_808.y, v_808.z, ((floor((((v_789 * (mix(0.25f, 1.0f, step(-0.34999999403953552246f, (sin((((v_33 * 1.89999997615814208984f) + (1.39999997615814208984f * sin((v_34 * 0.55000001192092895508f)))) + WaterFsUniforms.detailPhase_wakeAmp_surfScale.x)) + (0.60000002384185791016f * sin((((v_34 * 2.70000004768371582031f) - (v_33 * 0.80000001192092895508f)) + WaterFsUniforms.detailPhase_wakeAmp_surfScale.y)))))) * mix(1.0f, 0.75f, v_36))) * 3.0f) + 0.30000001192092895508f)) * 0.3333333432674407959f) * v_788));
        }
      }
      let v_809 = v_787;
      let v_810 = (v_809.w * v_649);
      let v_811 = mix(v_786, v_809.xyz, vec3<f32>(v_810, v_810, v_810));
      var v_812 : f32;
      switch(0u) {
        default: {
          if ((WaterFsUniforms.flagsB.x == 0i)) {
            v_812 = 1.0f;
            break;
          }
          let v_813 = WaterFsUniforms.sunDirection_waterShadowFloor.w;
          var v_814 : f32;
          switch(0u) {
            default: {
              let v_815 = (v_620 * transpose(WaterFsUniforms.lightViewProjection));
              let v_816 = v_815.w;
              let v_817 = (v_815.xyz / vec3<f32>(v_816, v_816, v_816));
              let v_818 = v_817.x;
              let v_819 = ((v_818 * 0.5f) + 0.5f);
              let v_820 = v_817.y;
              let v_821 = (0.5f - (v_820 * 0.5f));
              let v_822 = v_817.z;
              let v_823 = max(abs(v_818), abs(v_820));
              var v_824 : bool;
              if ((v_819 > 0.0f)) {
                v_824 = (v_819 < 1.0f);
              } else {
                v_824 = false;
              }
              var v_825 : bool;
              if (v_824) {
                v_825 = (v_821 > 0.0f);
              } else {
                v_825 = false;
              }
              var v_826 : bool;
              if (v_825) {
                v_826 = (v_821 < 1.0f);
              } else {
                v_826 = false;
              }
              var v_827 : bool;
              if (v_826) {
                v_827 = (v_822 > 0.0f);
              } else {
                v_827 = false;
              }
              var v_828 : bool;
              if (v_827) {
                v_828 = (v_822 < 1.0f);
              } else {
                v_828 = false;
              }
              var v_829 : f32;
              if (v_828) {
                v_829 = select(1.0f, 0.0f, ((v_822 - 0.00018000000272877514f) > textureSampleLevel(shadowMap, shadowSmp, vec2<f32>(v_819, v_821), 0.0f).x));
              } else {
                v_829 = 1.0f;
              }
              let v_830 = v_829;
              if ((WaterFsUniforms.flagsB.y == 0i)) {
                v_814 = v_830;
                break;
              }
              let v_831 = (1.0f - smoothstep(0.69999998807907104492f, 0.94999998807907104492f, v_823));
              if ((v_831 >= 1.0f)) {
                v_814 = v_830;
                break;
              }
              let v_832 = (v_620 * transpose(WaterFsUniforms.farLightViewProjection));
              let v_833 = v_832.w;
              let v_834 = (v_832.xyz / vec3<f32>(v_833, v_833, v_833));
              let v_835 = v_834.x;
              let v_836 = ((v_835 * 0.5f) + 0.5f);
              let v_837 = v_834.y;
              let v_838 = (0.5f - (v_837 * 0.5f));
              let v_839 = v_834.z;
              var v_840 : bool;
              if ((v_836 > 0.0f)) {
                v_840 = (v_836 < 1.0f);
              } else {
                v_840 = false;
              }
              var v_841 : bool;
              if (v_840) {
                v_841 = (v_838 > 0.0f);
              } else {
                v_841 = false;
              }
              var v_842 : bool;
              if (v_841) {
                v_842 = (v_838 < 1.0f);
              } else {
                v_842 = false;
              }
              var v_843 : bool;
              if (v_842) {
                v_843 = (v_839 > 0.0f);
              } else {
                v_843 = false;
              }
              var v_844 : bool;
              if (v_843) {
                v_844 = (v_839 < 1.0f);
              } else {
                v_844 = false;
              }
              var v_845 : f32;
              if (v_844) {
                v_845 = mix(select(1.0f, 0.0f, ((v_839 - 0.00011454545165179297f) > textureSampleLevel(farShadowMap, farShadowSmp, vec2<f32>(v_836, v_838), 0.0f).x)), 1.0f, smoothstep(0.80000001192092895508f, 0.98000001907348632812f, max(abs(v_835), abs(v_837))));
              } else {
                v_845 = 1.0f;
              }
              v_814 = mix(v_845, v_830, v_831);
            }
          }
          v_812 = mix(v_813, 1.0f, v_814);
        }
      }
      let v_846 = ((v_811 * v_812) + v_541);
      v_9 = vec4<f32>(v_846.x, v_846.y, v_846.z, 1.0f);
    }
  }
  v = v_9;
}

@fragment
fn main(@builtin(position) v_847 : vec4<f32>, @location(0u) v_848 : vec2<f32>, @location(1u) v_849 : vec4<f32>, @location(2u) v_850 : vec3<f32>, @location(3u) v_851 : vec3<f32>) -> @location(0u) vec4<f32> {
  main_inner(v_847, v_848, v_849, v_850, v_851);
  return v;
}
