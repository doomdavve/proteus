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
              var v_149 : vec3<f32>;
              {
                var v_150 : vec3<f32>;
                v_150 = vec3<f32>();
                var v_151 : i32;
                v_151 = 0i;
                loop {
                  let v_152 = v_151;
                  let v_153 = v_150;
                  if ((v_152 < 10i)) {
                    continue;
                  } else {
                    v_149 = v_153;
                    break;
                  }

                  continuing {
                    let v_154 = WaterFsUniforms.waveParameters[v_152];
                    let v_155 = v_154.xy;
                    let v_156 = (dot(v_155, v_9) - v_154.w);
                    let v_157 = sin(v_156);
                    let v_158 = v_154.z;
                    let v_159 = (length(v_155) * v_158);
                    let v_160 = (v_155 * ((v_158 * cos(v_156)) * (1.0f + ((2.0f * v_159) * v_157))));
                    v_150 = (v_153 + vec3<f32>((v_158 * (v_157 + (v_159 * ((v_157 * v_157) - 0.5f)))), v_160.x, v_160.y));
                    v_151 = (v_152 + 1i);
                  }
                }
              }
              v_146 = v_149;
              v_147 = v_148;
              break;
            }
            var v_161 : vec3<f32>;
            {
              var v_162 : vec3<f32>;
              v_162 = vec3<f32>();
              var v_163 : i32;
              v_163 = 0i;
              loop {
                var v_164 : vec3<f32>;
                let v_165 = v_163;
                let v_166 = v_162;
                if ((v_165 < 3i)) {
                  let v_167 = WaterFsUniforms.waveParameters[v_165];
                  var v_168 : f32;
                  if ((v_139 != 0i)) {
                    v_168 = (1.0f - smoothstep(0.64999997615814208984f, 2.5f, (length(v_167.xy) * v_10)));
                  } else {
                    v_168 = 1.0f;
                  }
                  let v_169 = v_168;
                  let v_170 = v_167.xy;
                  let v_171 = (dot(v_170, v_9) - v_167.w);
                  let v_172 = v_167.z;
                  let v_173 = (v_170 * ((v_172 * cos(v_171)) * v_169));
                  v_164 = (v_166 + vec3<f32>((v_172 * sin(v_171)), v_173.x, v_173.y));
                  continue;
                } else {
                  v_161 = v_166;
                  break;
                }

                continuing {
                  v_162 = v_164;
                  v_163 = (v_165 + 1i);
                }
              }
            }
            v_146 = v_161;
            v_147 = v_148;
          }
        }
        let v_174 = v_147;
        let v_175 = v_146;
        var v_176 : f32;
        if (v_174) {
          let v_177 = normalize(WaterFsUniforms.waveParameters[0i].xy);
          let v_178 = dot(v_175.yz, v_177);
          let v_179 = vec2<f32>(dot(v_9, v_177), dot(v_9, vec2<f32>(-(v_177.y), v_177.x)));
          let v_180 = (v_179 * vec2<f32>(0.69999998807907104492f, 0.37000000476837158203f));
          let v_181 = floor(v_180);
          let v_182 = fract(v_180);
          let v_183 = ((v_182 * v_182) * (vec2<f32>(3.0f) - (v_182 * 2.0f)));
          let v_184 = v_183.x;
          let v_185 = mix(mix(fract((sin(dot(v_181, vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_181 + vec2<f32>(1.0f, 0.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_184), mix(fract((sin(dot((v_181 + vec2<f32>(0.0f, 1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_181 + vec2<f32>(1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_184), v_183.y);
          let v_186 = (v_179 * vec2<f32>(3.09999990463256835938f, 1.79999995231628417969f));
          let v_187 = floor(v_186);
          let v_188 = fract(v_186);
          let v_189 = ((v_188 * v_188) * (vec2<f32>(3.0f) - (v_188 * 2.0f)));
          let v_190 = v_189.x;
          let v_191 = mix(mix(fract((sin(dot(v_187, vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_187 + vec2<f32>(1.0f, 0.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_190), mix(fract((sin(dot((v_187 + vec2<f32>(0.0f, 1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_187 + vec2<f32>(1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_190), v_189.y);
          let v_192 = smoothstep(0.17000000178813934326f, 0.38999998569488525391f, ((0.18000000715255737305f * (v_185 - 0.5f)) - v_178));
          let v_193 = smoothstep(0.30000001192092895508f, 0.77999997138977050781f, ((0.55000001192092895508f * v_185) + (0.44999998807907104492f * v_191)));
          v_176 = (((smoothstep(0.60000002384185791016f, 1.70000004768371582031f, v_175.x) * v_192) * v_193) * (1.0f - smoothstep(WaterFsUniforms.wavePatch.z, WaterFsUniforms.wavePatch.w, v_12)));
        } else {
          v_176 = 0.0f;
        }
        let v_194 = v_176;
        let v_195 = WaterFsUniforms.cameraPosition_crossingTime.w;
        var v_196 : vec3<f32>;
        switch(0u) {
          default: {
            let v_197 = (v_9 - WaterFsUniforms.wakeOffset_presScale_histGain.xy);
            let v_198 = (24.0f - v_197.x);
            let v_199 = (v_198 * 0.25f);
            let v_200 = (v_195 - v_199);
            let v_201 = WaterFsUniforms.detailPhase_wakeAmp_surfScale.z;
            var v_202 : bool;
            if (!((v_201 == 0.0f))) {
              v_202 = (v_199 <= 0.0f);
            } else {
              v_202 = true;
            }
            var v_203 : bool;
            if (!(v_202)) {
              v_203 = (v_199 >= 12.0f);
            } else {
              v_203 = true;
            }
            var v_204 : bool;
            if (!(v_203)) {
              v_204 = (v_200 <= 0.0f);
            } else {
              v_204 = true;
            }
            var v_205 : bool;
            if (!(v_204)) {
              v_205 = (v_200 >= 12.0f);
            } else {
              v_205 = true;
            }
            if (v_205) {
              v_196 = vec3<f32>();
              break;
            }
            let v_206 = (v_197.y + 8.0f);
            let v_207 = sqrt(((v_206 * v_206) + 0.25f));
            let v_208 = (v_207 - (2.40000009536743164062f * v_200));
            if ((abs(v_208) >= 5.0f)) {
              v_196 = vec3<f32>();
              break;
            }
            let v_209 = (1.0f - ((v_208 * v_208) * 0.03999999910593032837f));
            let v_210 = (1.04719758033752441406f * v_208);
            let v_211 = sin(v_210);
            let v_212 = (((v_211 * v_209) * v_209) * v_209);
            let v_213 = (v_209 * (v_209 * (((1.04719758033752441406f * cos(v_210)) * v_209) - (((v_211 * 6.0f) * v_208) * 0.03999999910593032837f))));
            let v_214 = sin((v_198 * 0.06544984877109527588f));
            let v_215 = sin((v_200 * 0.26179939508438110352f));
            let v_216 = (v_214 * v_214);
            let v_217 = (v_215 * v_215);
            let v_218 = (0.26179939508438110352f * sin((v_198 * 0.13089969754219055176f)));
            let v_219 = (v_216 * v_217);
            let v_220 = (v_219 * v_213);
            v_196 = (vec3<f32>((v_219 * v_212), (((((v_218 * v_217) - (v_216 * (0.26179939508438110352f * sin((v_200 * 0.52359879016876220703f))))) * v_212) + (v_220 * 2.40000009536743164062f)) * -0.25f), ((v_220 * v_206) / v_207)) * v_201);
          }
        }
        let v_221 = v_196;
        var v_222 : f32;
        var v_223 : vec3<f32>;
        var v_224 : i32;
        switch(0u) {
          default: {
            let v_225 = WaterFsUniforms.flagsD.x;
            if ((v_225 != 0i)) {
              var v_226 : f32;
              var v_227 : vec3<f32>;
              switch(0u) {
                default: {
                  let v_228 = textureDimensions(objectWakeData, 0i);
                  let v_229 = vec2<f32>(f32(v_228.x), f32(v_228.y));
                  if ((WaterFsUniforms.flagsD.w != 0i)) {
                    let v_230 = ((v_9 - WaterFsUniforms.stampRect.xy) * WaterFsUniforms.stampRect.z);
                    let v_231 = v_230.x;
                    let v_232 = WaterFsUniforms.stampRect.w;
                    var v_233 : bool;
                    if ((v_231 >= v_232)) {
                      v_233 = (v_230.y >= v_232);
                    } else {
                      v_233 = false;
                    }
                    var v_234 : bool;
                    if (v_233) {
                      v_234 = (v_231 <= (1.0f - v_232));
                    } else {
                      v_234 = false;
                    }
                    var v_235 : bool;
                    if (v_234) {
                      v_235 = (v_230.y <= (1.0f - v_232));
                    } else {
                      v_235 = false;
                    }
                    if (v_235) {
                      let v_236 = textureSampleLevel(stampField, stampFieldSmp, v_230, 0.0f);
                      v_226 = v_236.w;
                      v_227 = v_236.xyz;
                      break;
                    }
                    let v_237 = WaterFsUniforms.flagsE.x;
                    var v_238 : f32;
                    var v_239 : vec3<f32>;
                    {
                      var v_240 : vec3<f32>;
                      v_240 = vec3<f32>();
                      var v_241 : f32;
                      v_241 = 0.0f;
                      var v_242 : i32;
                      v_242 = 0i;
                      loop {
                        var v_243 : vec3<f32>;
                        var v_244 : f32;
                        let v_245 = v_242;
                        let v_246 = v_241;
                        let v_247 = v_240;
                        if ((v_245 < 256i)) {
                          if ((v_245 >= v_237)) {
                            v_238 = v_246;
                            v_239 = v_247;
                            break;
                          }
                          let v_248 = i32((textureSampleLevel(objectWakeData, objectWakeSmp, ((vec2<f32>(f32(v_245), 2.0f) + vec2<f32>(0.5f)) / v_229), 0.0f).x + 0.5f));
                          let v_249 = f32(v_248);
                          let v_250 = textureSampleLevel(objectWakeData, objectWakeSmp, ((vec2<f32>(v_249, 0.0f) + vec2<f32>(0.5f)) / v_229), 0.0f);
                          let v_251 = textureSampleLevel(objectWakeData, objectWakeSmp, ((vec2<f32>(v_249, 1.0f) + vec2<f32>(0.5f)) / v_229), 0.0f);
                          var v_252 : bool;
                          if ((v_248 >= WaterFsUniforms.flagsD.z)) {
                            v_252 = (WaterFsUniforms.objectLives_reflTexel.y > 0.0f);
                          } else {
                            v_252 = false;
                          }
                          var v_253 : f32;
                          if (v_252) {
                            v_253 = WaterFsUniforms.objectLives_reflTexel.y;
                          } else {
                            v_253 = WaterFsUniforms.objectLives_reflTexel.x;
                          }
                          let v_254 = v_253;
                          var v_255 : f32;
                          var v_256 : vec3<f32>;
                          switch(0u) {
                            default: {
                              let v_257 = (v_9 - v_250.xy);
                              let v_258 = v_250.zw;
                              let v_259 = dot(v_257, v_258);
                              let v_260 = v_251.x;
                              if ((abs(v_259) >= v_260)) {
                                v_255 = v_246;
                                v_256 = vec3<f32>();
                                break;
                              }
                              let v_261 = vec2<f32>(-(v_250.w), v_250.z);
                              let v_262 = dot(v_257, v_261);
                              let v_263 = sqrt(((v_262 * v_262) + 0.25f));
                              let v_264 = v_251.y;
                              let v_265 = v_251.w;
                              let v_266 = (v_264 - (v_259 * v_265));
                              let v_267 = ((v_263 - 0.89999997615814208984f) - (2.40000009536743164062f * v_266));
                              var v_268 : bool;
                              if (!((v_267 <= -7.0f))) {
                                v_268 = (v_267 >= 2.0f);
                              } else {
                                v_268 = true;
                              }
                              if (v_268) {
                                v_255 = v_246;
                                v_256 = vec3<f32>();
                                break;
                              }
                              let v_269 = (0.25f + (0.25f * step(0.0f, v_267)));
                              let v_270 = (v_267 * v_267);
                              let v_271 = max(0.0f, (1.0f - ((v_270 * v_269) * v_269)));
                              let v_272 = (v_267 + 4.5f);
                              let v_273 = max(0.0f, (1.0f - ((v_272 * v_272) * 0.15999999642372131348f)));
                              let v_274 = (((v_271 * v_271) * v_271) - (((0.28000000119209289551f * v_273) * v_273) * v_273));
                              let v_275 = clamp((v_266 * 1.53846156597137451172f), 0.0f, 1.0f);
                              let v_276 = (0.25f * v_254);
                              let v_277 = clamp(((v_266 - ((0.75f * v_254) - (v_260 * v_265))) / v_276), 0.0f, 1.0f);
                              let v_278 = ((v_275 * v_275) * (3.0f - (2.0f * v_275)));
                              let v_279 = (1.0f - ((v_277 * v_277) * (3.0f - (2.0f * v_277))));
                              let v_280 = smoothstep(0.0f, 0.30000001192092895508f, v_264);
                              let v_281 = ((v_280 * v_278) * v_279);
                              let v_282 = (1.57079637050628662109f * (v_259 / v_260));
                              let v_283 = cos(v_282);
                              let v_284 = (v_283 * v_283);
                              let v_285 = ((((v_258 * ((((-3.14159274101257324219f / v_260) * v_283) * sin(v_282)) * v_274)) + (((v_261 * (v_262 / v_263)) + (v_258 * (2.40000009536743164062f * v_265))) * (v_284 * ((((((-6.0f * v_267) * v_269) * v_269) * v_271) * v_271) + (((v_272 * 0.26879999041557312012f) * v_273) * v_273))))) * v_281) - (v_258 * (((v_265 * v_284) * v_274) * (v_280 * (((((6.0f * v_275) * (1.0f - v_275)) * 1.53846156597137451172f) * v_279) - ((((v_278 * 6.0f) * v_277) * (1.0f - v_277)) / v_276))))));
                              let v_286 = max(0.0f, (1.0f - (v_270 * 4.93827152252197265625f)));
                              let v_287 = ((0.55000001192092895508f + (0.22499999403953552246f * sin(((2.29999995231628417969f * v_259) + (3.0f * v_266))))) + (0.22499999403953552246f * sin(((5.09999990463256835938f * v_259) - (4.19999980926513671875f * v_266)))));
                              let v_288 = v_251.z;
                              v_255 = (v_246 + ((((((clamp((v_288 * 0.55555558204650878906f), 0.0f, 1.0f) * v_284) * v_281) * v_286) * v_286) * v_286) * v_287));
                              v_256 = (vec3<f32>(((v_281 * v_284) * v_274), v_285.x, v_285.y) * v_288);
                            }
                          }
                          let v_289 = v_256;
                          let v_290 = v_255;
                          v_243 = (v_247 + v_289);
                          v_244 = v_290;
                          continue;
                        } else {
                          v_238 = v_246;
                          v_239 = v_247;
                          break;
                        }

                        continuing {
                          let v_291 = v_244;
                          v_240 = v_243;
                          v_241 = v_291;
                          v_242 = (v_245 + 1i);
                        }
                      }
                    }
                    let v_292 = v_239;
                    v_226 = v_238;
                    v_227 = v_292;
                    break;
                  }
                  let v_293 = WaterFsUniforms.flagsD.y;
                  var v_294 : f32;
                  var v_295 : vec3<f32>;
                  {
                    var v_296 : vec3<f32>;
                    v_296 = vec3<f32>();
                    var v_297 : f32;
                    v_297 = 0.0f;
                    var v_298 : i32;
                    v_298 = 0i;
                    loop {
                      var v_299 : vec3<f32>;
                      var v_300 : f32;
                      let v_301 = v_298;
                      let v_302 = v_297;
                      let v_303 = v_296;
                      if ((v_301 < 256i)) {
                        if ((v_301 >= v_293)) {
                          v_294 = v_302;
                          v_295 = v_303;
                          break;
                        }
                        let v_304 = f32(v_301);
                        let v_305 = textureSampleLevel(objectWakeData, objectWakeSmp, ((vec2<f32>(v_304, 0.0f) + vec2<f32>(0.5f)) / v_229), 0.0f);
                        let v_306 = textureSampleLevel(objectWakeData, objectWakeSmp, ((vec2<f32>(v_304, 1.0f) + vec2<f32>(0.5f)) / v_229), 0.0f);
                        var v_307 : bool;
                        if ((v_301 >= WaterFsUniforms.flagsD.z)) {
                          v_307 = (WaterFsUniforms.objectLives_reflTexel.y > 0.0f);
                        } else {
                          v_307 = false;
                        }
                        var v_308 : f32;
                        if (v_307) {
                          v_308 = WaterFsUniforms.objectLives_reflTexel.y;
                        } else {
                          v_308 = WaterFsUniforms.objectLives_reflTexel.x;
                        }
                        let v_309 = v_308;
                        var v_310 : f32;
                        var v_311 : vec3<f32>;
                        switch(0u) {
                          default: {
                            let v_312 = (v_9 - v_305.xy);
                            let v_313 = v_305.zw;
                            let v_314 = dot(v_312, v_313);
                            let v_315 = v_306.x;
                            if ((abs(v_314) >= v_315)) {
                              v_310 = v_302;
                              v_311 = vec3<f32>();
                              break;
                            }
                            let v_316 = vec2<f32>(-(v_305.w), v_305.z);
                            let v_317 = dot(v_312, v_316);
                            let v_318 = sqrt(((v_317 * v_317) + 0.25f));
                            let v_319 = v_306.y;
                            let v_320 = v_306.w;
                            let v_321 = (v_319 - (v_314 * v_320));
                            let v_322 = ((v_318 - 0.89999997615814208984f) - (2.40000009536743164062f * v_321));
                            var v_323 : bool;
                            if (!((v_322 <= -7.0f))) {
                              v_323 = (v_322 >= 2.0f);
                            } else {
                              v_323 = true;
                            }
                            if (v_323) {
                              v_310 = v_302;
                              v_311 = vec3<f32>();
                              break;
                            }
                            let v_324 = (0.25f + (0.25f * step(0.0f, v_322)));
                            let v_325 = (v_322 * v_322);
                            let v_326 = max(0.0f, (1.0f - ((v_325 * v_324) * v_324)));
                            let v_327 = (v_322 + 4.5f);
                            let v_328 = max(0.0f, (1.0f - ((v_327 * v_327) * 0.15999999642372131348f)));
                            let v_329 = (((v_326 * v_326) * v_326) - (((0.28000000119209289551f * v_328) * v_328) * v_328));
                            let v_330 = clamp((v_321 * 1.53846156597137451172f), 0.0f, 1.0f);
                            let v_331 = (0.25f * v_309);
                            let v_332 = clamp(((v_321 - ((0.75f * v_309) - (v_315 * v_320))) / v_331), 0.0f, 1.0f);
                            let v_333 = ((v_330 * v_330) * (3.0f - (2.0f * v_330)));
                            let v_334 = (1.0f - ((v_332 * v_332) * (3.0f - (2.0f * v_332))));
                            let v_335 = smoothstep(0.0f, 0.30000001192092895508f, v_319);
                            let v_336 = ((v_335 * v_333) * v_334);
                            let v_337 = (1.57079637050628662109f * (v_314 / v_315));
                            let v_338 = cos(v_337);
                            let v_339 = (v_338 * v_338);
                            let v_340 = ((((v_313 * ((((-3.14159274101257324219f / v_315) * v_338) * sin(v_337)) * v_329)) + (((v_316 * (v_317 / v_318)) + (v_313 * (2.40000009536743164062f * v_320))) * (v_339 * ((((((-6.0f * v_322) * v_324) * v_324) * v_326) * v_326) + (((v_327 * 0.26879999041557312012f) * v_328) * v_328))))) * v_336) - (v_313 * (((v_320 * v_339) * v_329) * (v_335 * (((((6.0f * v_330) * (1.0f - v_330)) * 1.53846156597137451172f) * v_334) - ((((v_333 * 6.0f) * v_332) * (1.0f - v_332)) / v_331))))));
                            let v_341 = max(0.0f, (1.0f - (v_325 * 4.93827152252197265625f)));
                            let v_342 = ((0.55000001192092895508f + (0.22499999403953552246f * sin(((2.29999995231628417969f * v_314) + (3.0f * v_321))))) + (0.22499999403953552246f * sin(((5.09999990463256835938f * v_314) - (4.19999980926513671875f * v_321)))));
                            let v_343 = v_306.z;
                            v_310 = (v_302 + ((((((clamp((v_343 * 0.55555558204650878906f), 0.0f, 1.0f) * v_339) * v_336) * v_341) * v_341) * v_341) * v_342));
                            v_311 = (vec3<f32>(((v_336 * v_339) * v_329), v_340.x, v_340.y) * v_343);
                          }
                        }
                        let v_344 = v_311;
                        let v_345 = v_310;
                        v_299 = (v_303 + v_344);
                        v_300 = v_345;
                        continue;
                      } else {
                        v_294 = v_302;
                        v_295 = v_303;
                        break;
                      }

                      continuing {
                        let v_346 = v_300;
                        v_296 = v_299;
                        v_297 = v_346;
                        v_298 = (v_301 + 1i);
                      }
                    }
                  }
                  let v_347 = v_295;
                  v_226 = v_294;
                  v_227 = v_347;
                }
              }
              let v_348 = v_227;
              v_222 = v_226;
              v_223 = v_348;
              v_224 = v_225;
              break;
            }
            let v_349 = min(WaterFsUniforms.flagsD.y, 64i);
            var v_350 : f32;
            var v_351 : f32;
            var v_352 : vec2<f32>;
            var v_353 : vec2<f32>;
            {
              var v_354 : f32;
              v_354 = 0.0f;
              var v_355 : vec2<f32>;
              v_355 = vec2<f32>();
              var v_356 : vec2<f32>;
              v_356 = vec2<f32>();
              var v_357 : f32;
              v_357 = 0.0f;
              var v_358 : i32;
              v_358 = 0i;
              loop {
                var v_359 : f32;
                var v_360 : vec2<f32>;
                var v_361 : vec2<f32>;
                var v_362 : f32;
                let v_363 = v_358;
                let v_364 = v_357;
                let v_365 = v_356;
                let v_366 = v_355;
                let v_367 = v_354;
                if ((v_363 < v_349)) {
                  let v_368 = WaterFsLegacyWakes.playerWakeOrigins[v_363];
                  let v_369 = WaterFsLegacyWakes.playerWakeParameters[v_363];
                  let v_370 = (v_9 - v_368.xy);
                  let v_371 = v_368.zw;
                  let v_372 = vec2<f32>(-(v_368.w), v_368.z);
                  let v_373 = dot(v_370, v_371);
                  let v_374 = v_369.x;
                  if ((abs(v_373) >= v_374)) {
                    v_359 = v_367;
                    v_360 = v_366;
                    v_361 = v_365;
                    v_362 = v_364;
                    continue;
                  }
                  let v_375 = v_369.w;
                  let v_376 = (v_369.y - (v_373 * v_375));
                  var v_377 : bool;
                  if (!((v_376 <= 0.40000000596046447754f))) {
                    v_377 = (v_376 >= 20.0f);
                  } else {
                    v_377 = true;
                  }
                  if (v_377) {
                    v_359 = v_367;
                    v_360 = v_366;
                    v_361 = v_365;
                    v_362 = v_364;
                    continue;
                  }
                  let v_378 = dot(v_370, v_372);
                  let v_379 = sqrt(((v_378 * v_378) + 0.25f));
                  let v_380 = ((v_379 - 0.89999997615814208984f) - (1.60000002384185791016f * v_376));
                  if ((abs(v_380) >= 4.5f)) {
                    v_359 = v_367;
                    v_360 = v_366;
                    v_361 = v_365;
                    v_362 = v_364;
                    continue;
                  }
                  let v_381 = (v_374 * v_374);
                  let v_382 = (1.0f - ((v_373 * v_373) / v_381));
                  let v_383 = (1.0f - ((v_380 * v_380) * 0.04938271641731262207f));
                  let v_384 = ((v_382 * v_382) * v_382);
                  let v_385 = ((v_383 * v_383) * v_383);
                  let v_386 = (-(v_371) * v_375);
                  let v_387 = ((v_372 * (v_378 / v_379)) - (v_386 * 1.60000002384185791016f));
                  let v_388 = (v_384 * v_385);
                  let v_389 = ((v_371 * (((((-6.0f * v_373) / v_381) * v_382) * v_382) * v_385)) + (v_387 * (v_384 * (((v_380 * -0.29629629850387573242f) * v_383) * v_383))));
                  let v_390 = clamp((v_376 - 0.40000000596046447754f), 0.0f, 1.0f);
                  let v_391 = clamp(((v_376 - 14.0f) * 0.16666667163372039795f), 0.0f, 1.0f);
                  let v_392 = ((v_390 * v_390) * (3.0f - (2.0f * v_390)));
                  let v_393 = (1.0f - ((v_391 * v_391) * (3.0f - (2.0f * v_391))));
                  let v_394 = (v_392 * v_393);
                  let v_395 = (1.04719758033752441406f * (v_380 - (1.39999997615814208984f * v_376)));
                  let v_396 = sin(v_395);
                  let v_397 = v_369.z;
                  let v_398 = ((v_397 * v_394) * v_396);
                  let v_399 = (v_365 + ((v_389 * v_398) + ((((v_386 * (((((6.0f * v_390) * (1.0f - v_390)) * v_393) - ((v_392 * v_391) * (1.0f - v_391))) * v_396)) + ((v_387 - (v_386 * 1.39999997615814208984f)) * (v_394 * (1.04719758033752441406f * cos(v_395))))) * v_397) * v_388)));
                  v_359 = (v_367 + (v_388 * v_398));
                  v_360 = (v_366 + v_389);
                  v_361 = v_399;
                  v_362 = (v_364 + v_388);
                  continue;
                } else {
                  v_350 = v_364;
                  v_351 = v_367;
                  v_352 = v_366;
                  v_353 = v_365;
                  break;
                }

                continuing {
                  let v_400 = v_362;
                  let v_401 = v_361;
                  let v_402 = v_360;
                  v_354 = v_359;
                  v_355 = v_402;
                  v_356 = v_401;
                  v_357 = v_400;
                  v_358 = (v_363 + 1i);
                }
              }
            }
            let v_403 = v_353;
            let v_404 = v_352;
            let v_405 = v_351;
            let v_406 = v_350;
            let v_407 = (1.0f + (v_406 * v_406));
            let v_408 = sqrt(v_407);
            let v_409 = (v_403 - (v_404 * ((v_405 * v_406) / v_407)));
            v_222 = 0.0f;
            v_223 = (vec3<f32>(v_405, v_409.x, v_409.y) / vec3<f32>(v_408, v_408, v_408));
            v_224 = v_225;
          }
        }
        let v_410 = v_224;
        let v_411 = v_223;
        let v_412 = v_222;
        let v_413 = ((((v_221 + v_411) + v_92.xyz) + v_119.xyz) + v_137.xyz);
        let v_414 = (v_175.yz + v_413.yz);
        var v_415 : vec2<f32>;
        if ((v_13 != 0i)) {
          let v_416 = WaterFsUniforms.wavePatch.w;
          let v_417 = WaterFsUniforms.wavePatch.z;
          let v_418 = (v_416 - v_417);
          let v_419 = clamp(((v_12 - v_417) / v_418), 0.0f, 1.0f);
          let v_420 = max(v_12, 0.00100000004749745131f);
          v_415 = ((v_414 * (1.0f - ((v_419 * v_419) * (3.0f - (2.0f * v_419))))) + (((v_11 * (((-6.0f * v_419) * (1.0f - v_419)) / v_418)) / vec2<f32>(v_420, v_420)) * (v_175.x + v_413.x)));
        } else {
          v_415 = v_414;
        }
        let v_421 = v_415;
        var v_422 : bool;
        if ((v_139 != 0i)) {
          v_422 = (v_410 == 0i);
        } else {
          v_422 = false;
        }
        var v_423 : vec2<f32>;
        if (v_422) {
          v_423 = (v_421 * mix(0.55000001192092895508f, 1.0f, v_35));
        } else {
          v_423 = v_421;
        }
        let v_424 = v_423;
        let v_425 = normalize(vec3<f32>(-(v_424.x), 1.0f, -(v_424.y)));
        let v_426 = (v_17 * (vec3<f32>(0.77999997138977050781f, 0.93999999761581420898f, 1.0f) * (0.94999998807907104492f + (0.34999999403953552246f * dot(v_425.xz, vec2<f32>(0.69999998807907104492f))))));
        v_141 = v_413;
        v_142 = v_425;
        v_143 = v_194;
        v_144 = v_412;
        v_145 = v_426;
      } else {
        v_141 = vec3<f32>();
        v_142 = v_18;
        v_143 = 0.0f;
        v_144 = 0.0f;
        v_145 = (v_17 * vec3<f32>(0.72000002861022949219f, 0.89999997615814208984f, 1.0f));
      }
      let v_427 = v_145;
      let v_428 = v_144;
      let v_429 = v_143;
      let v_430 = v_142;
      let v_431 = v_141;
      let v_432 = (v_139 != 0i);
      var v_433 : vec3<f32>;
      var v_434 : vec3<f32>;
      if (v_432) {
        var v_435 : vec2<f32>;
        var v_436 : vec2<f32>;
        if ((v_138 == 2i)) {
          let v_437 = normalize(WaterFsUniforms.waveParameters[0i].xy);
          let v_438 = normalize((v_437 + (vec2<f32>(v_437.y, -(v_437.x)) * 0.15999999642372131348f)));
          v_435 = v_437;
          v_436 = v_438;
        } else {
          v_435 = vec2<f32>(-0.60000002384185791016f, -0.80000001192092895508f);
          v_436 = vec2<f32>(0.80000001192092895508f, -0.60000002384185791016f);
        }
        let v_439 = v_436;
        let v_440 = v_435;
        let v_441 = ((dot(v_440, v_9) * 1.64999997615814208984f) - WaterFsUniforms.detailPhase_wakeAmp_surfScale.x);
        let v_442 = ((dot(v_439, v_9) * 3.70000004768371582031f) - WaterFsUniforms.detailPhase_wakeAmp_surfScale.y);
        let v_443 = (v_430.xz + (((((v_440 * cos(v_441)) * (1.0f - smoothstep(0.64999997615814208984f, 2.5f, (1.64999997615814208984f * v_10)))) + (((v_439 * cos(v_442)) * 0.44999998807907104492f) * (1.0f - smoothstep(0.64999997615814208984f, 2.5f, (3.70000004768371582031f * v_10))))) * mix(0.00400000018998980522f, 0.03500000014901161194f, v_35)) * (1.0f + (1.20000004768371582031f * v_54))));
        let v_444 = normalize(vec3<f32>(v_443.x, v_430.y, v_443.y));
        let v_445 = (v_427 * mix(vec3<f32>(0.97000002861022949219f, 1.00999999046325683594f, 1.0f), vec3<f32>(1.03999996185302734375f, 1.07000005245208740234f, 0.98000001907348632812f), vec3<f32>(v_35, v_35, v_35)));
        let v_446 = ((1.0f - smoothstep(0.80000001192092895508f, 2.0f, v_29.y)) * v_30);
        let v_447 = ((1.0f - smoothstep(0.5f, 4.0f, v_29.x)) * v_30);
        let v_448 = (0.34999999403953552246f * v_446);
        let v_449 = ((mix(v_445, ((v_445 * vec3<f32>(1.05999994277954101562f, 1.10000002384185791016f, 1.0f)) + vec3<f32>(0.01999999955296516418f, 0.02999999932944774628f, 0.00999999977648258209f)), vec3<f32>(v_448, v_448, v_448)) * (1.0f + (0.05999999865889549255f * v_447))) * (1.0f - (0.14000000059604644775f * v_54)));
        v_433 = v_444;
        v_434 = v_449;
      } else {
        v_433 = v_430;
        v_434 = v_427;
      }
      let v_450 = v_434;
      let v_451 = v_433;
      var v_452 : f32;
      var v_453 : vec2<f32>;
      var v_454 : i32;
      switch(0u) {
        default: {
          let v_455 = WaterFsUniforms.flagsE.y;
          if ((v_455 == 0i)) {
            v_452 = 0.0f;
            v_453 = vec2<f32>();
            v_454 = v_455;
            break;
          }
          let v_456 = (v_9 - WaterFsUniforms.historyRect.xy);
          let v_457 = WaterFsUniforms.historyRect.z;
          let v_458 = (v_456 * v_457);
          let v_459 = (min(v_458, (vec2<f32>(1.0f) - v_458)) * (1.0f / v_457));
          let v_460 = smoothstep(0.0f, WaterFsUniforms.historyRect.w, min(v_459.x, v_459.y));
          if ((v_460 <= 0.0f)) {
            v_452 = 0.0f;
            v_453 = vec2<f32>();
            v_454 = v_455;
            break;
          }
          let v_461 = max(f32(textureDimensions(historyField, 0i).x), 1.0f);
          let v_462 = (1.0f / v_461);
          let v_463 = textureSampleLevel(historyField, historyFieldSmp, v_458, 0.0f);
          let v_464 = vec2<f32>(v_462, 0.0f);
          let v_465 = textureSampleLevel(historyField, historyFieldSmp, (v_458 + v_464), 0.0f).y;
          let v_466 = WaterFsUniforms.historyDecode.x;
          let v_467 = WaterFsUniforms.historyDecode.y;
          let v_468 = (textureSampleLevel(historyField, historyFieldSmp, (v_458 - v_464), 0.0f).y - v_466);
          let v_469 = vec2<f32>(0.0f, v_462);
          let v_470 = (textureSampleLevel(historyField, historyFieldSmp, (v_458 + v_469), 0.0f).y - v_466);
          let v_471 = (textureSampleLevel(historyField, historyFieldSmp, (v_458 - v_469), 0.0f).y - v_466);
          let v_472 = dot(v_9, vec2<f32>(-0.60000002384185791016f, -0.80000001192092895508f));
          let v_473 = dot(v_9, vec2<f32>(0.80000001192092895508f, -0.60000002384185791016f));
          let v_474 = ((0.25f * sin((((v_473 * 3.40000009536743164062f) + (1.60000002384185791016f * sin((v_472 * 0.44999998807907104492f)))) + (0.80000001192092895508f * sin(((v_472 * 1.29999995231628417969f) + (v_473 * 0.69999998807907104492f))))))) * (0.60000002384185791016f + (0.40000000596046447754f * sin(((v_472 * 0.89999997615814208984f) + (2.0f * sin((v_473 * 1.10000002384185791016f))))))));
          let v_475 = (v_460 * smoothstep((v_474 + 0.30000001192092895508f), (v_474 + 0.64999997615814208984f), v_463.x));
          let v_476 = (1.0f - smoothstep(0.34999999403953552246f, 0.89999997615814208984f, v_10));
          let v_477 = (2.0f / (v_461 * v_457));
          let v_478 = ((((vec2<f32>((v_467 * ((v_465 - v_466) - v_468)), (v_467 * (v_470 - v_471))) / vec2<f32>(v_477, v_477)) * WaterFsUniforms.wakeOffset_presScale_histGain.w) * v_460) * v_476);
          v_452 = v_475;
          v_453 = v_478;
          v_454 = v_455;
        }
      }
      let v_479 = v_454;
      let v_480 = v_453;
      let v_481 = v_452;
      var v_482 : f32;
      if (v_432) {
        v_482 = mix(1.25f, 0.85000002384185791016f, v_35);
      } else {
        v_482 = 1.0f;
      }
      let v_483 = (v_480 * v_482);
      var v_484 : vec3<f32>;
      var v_485 : vec3<f32>;
      if ((v_479 != 0i)) {
        let v_486 = v_451.y;
        let v_487 = normalize(vec3<f32>((v_451.x - (v_483.x * v_486)), v_486, (v_451.z - (v_483.y * v_486))));
        let v_488 = (v_450 * (1.0f + (0.34999999403953552246f * dot(v_483, vec2<f32>(0.69999998807907104492f)))));
        v_484 = v_487;
        v_485 = v_488;
      } else {
        v_484 = v_451;
        v_485 = v_450;
      }
      let v_489 = v_485;
      let v_490 = v_484;
      let v_491 = (WaterFsUniforms.flagsC.y != 0i);
      var v_492 : vec3<f32>;
      var v_493 : vec3<f32>;
      if (v_491) {
        let v_494 = max(f32(textureDimensions(nordicTile, 0i).x), 1.0f);
        let v_495 = vec2<f32>(v_494, v_494);
        let v_496 = (((v_9 * vec2<f32>(0.28000000119209289551f, 0.18000000715255737305f)) - WaterFsUniforms.shoreFoam_gustOffset.zw) / v_495);
        let v_497 = smoothstep(0.20000000298023223877f, 0.69999998807907104492f, textureSampleLevel(nordicTile, nordicTileSmp, v_496, 0.0f).z);
        var v_498 : vec2<f32>;
        var v_499 : vec2<f32>;
        var v_500 : vec2<f32>;
        var v_501 : vec2<f32>;
        if ((v_138 == 2i)) {
          let v_502 = normalize(WaterFsUniforms.waveParameters[0i].xy);
          let v_503 = vec2<f32>(-(v_502.y), v_502.x);
          let v_504 = normalize((v_502 + (v_503 * 0.14000000059604644775f)));
          let v_505 = normalize((v_502 - (v_503 * 0.18000000715255737305f)));
          v_498 = v_502;
          v_499 = v_502;
          v_500 = v_505;
          v_501 = v_504;
        } else {
          v_498 = vec2<f32>(0.28000000119209289551f, 0.95999997854232788086f);
          v_499 = vec2<f32>(0.05999999865889549255f, 0.99800002574920654297f);
          v_500 = vec2<f32>(0.70999997854232788086f, 0.70399999618530273438f);
          v_501 = vec2<f32>(-0.81999999284744262695f, 0.57200002670288085938f);
        }
        let v_506 = v_501;
        let v_507 = v_500;
        let v_508 = v_499;
        let v_509 = v_498;
        let v_510 = WaterFsUniforms.nordicPhase.x;
        let v_511 = vec2<f32>(v_509.y, -(v_509.x));
        let v_512 = ((vec2<f32>((0.63999998569488525391f * dot(v_9, v_511)), dot(v_9, v_509)) * 4.0f) - vec2<f32>(0.0f, v_510));
        let v_513 = log2(max(1.0f, (v_10 * 4.0f)));
        let v_514 = (textureSampleLevel(nordicTile, nordicTileSmp, (v_512 / v_495), v_513).xy - vec2<f32>(0.50196081399917602539f));
        let v_515 = WaterFsUniforms.nordicPhase.y;
        let v_516 = vec2<f32>(v_506.y, -(v_506.x));
        let v_517 = ((vec2<f32>((0.63999998569488525391f * dot(v_9, v_516)), dot(v_9, v_506)) * 10.0f) - vec2<f32>(0.0f, v_515));
        let v_518 = log2(max(1.0f, (v_10 * 10.0f)));
        let v_519 = (textureSampleLevel(nordicTile, nordicTileSmp, (v_517 / v_495), v_518).xy - vec2<f32>(0.50196081399917602539f));
        let v_520 = WaterFsUniforms.nordicPhase.z;
        let v_521 = vec2<f32>(v_507.y, -(v_507.x));
        let v_522 = ((vec2<f32>((0.63999998569488525391f * dot(v_9, v_521)), dot(v_9, v_507)) * 17.0f) - vec2<f32>(0.0f, v_520));
        let v_523 = log2(max(1.0f, (v_10 * 17.0f)));
        let v_524 = (textureSampleLevel(nordicTile, nordicTileSmp, (v_522 / v_495), v_523).xy - vec2<f32>(0.50196081399917602539f));
        let v_525 = WaterFsUniforms.nordicPhase.w;
        let v_526 = vec2<f32>(v_508.y, -(v_508.x));
        let v_527 = ((vec2<f32>((0.63999998569488525391f * dot(v_9, v_526)), dot(v_9, v_508)) * 32.0f) - vec2<f32>(0.0f, v_525));
        let v_528 = log2(max(1.0f, (v_10 * 32.0f)));
        let v_529 = (textureSampleLevel(nordicTile, nordicTileSmp, (v_527 / v_495), v_528).xy - vec2<f32>(0.50196081399917602539f));
        let v_530 = (((((v_511 * (0.63999998569488525391f * v_514.x)) + (v_509 * v_514.y)) + ((((v_516 * (0.63999998569488525391f * v_519.x)) + (v_506 * v_519.y)) + ((v_521 * (0.63999998569488525391f * v_524.x)) + (v_507 * v_524.y))) * 0.87000000476837158203f)) + (((v_526 * (0.63999998569488525391f * v_529.x)) + (v_508 * v_529.y)) * 0.55000001192092895508f)) * (0.31999999284744262695f + (0.75999999046325683594f * v_497)));
        let v_531 = WaterFsUniforms.nordicOptions.x;
        var v_532 : vec2<f32>;
        if ((v_531 == 1.0f)) {
          v_532 = (v_530 * 0.5f);
        } else {
          v_532 = v_530;
        }
        let v_533 = v_532;
        var v_534 : vec2<f32>;
        if ((v_531 == 2.0f)) {
          v_534 = (v_533 * 1.5f);
        } else {
          v_534 = v_533;
        }
        let v_535 = v_534;
        var v_536 : vec2<f32>;
        if (v_432) {
          v_536 = (v_535 * mix(0.44999998807907104492f, 1.0f, v_35));
        } else {
          v_536 = v_535;
        }
        let v_537 = v_536;
        let v_538 = normalize((v_490 - (vec3<f32>(v_537.x, 0.0f, v_537.y) * v_490.y)));
        let v_539 = WaterFsUniforms.nordicOptions.z;
        let v_540 = (v_539 == 1.0f);
        let v_541 = (v_539 == 2.0f);
        let v_542 = select(select(vec3<f32>(0.02500000037252902985f, 0.28999999165534973145f, 0.36000001430511474609f), vec3<f32>(0.04500000178813934326f, 0.25f, 0.43999999761581420898f), vec3<bool>(v_540, v_540, v_540)), vec3<f32>(0.05000000074505805969f, 0.33000001311302185059f, 0.28999999165534973145f), vec3<bool>(v_541, v_541, v_541));
        var v_543 : bool;
        if (v_432) {
          v_543 = (v_28 != 0i);
        } else {
          v_543 = false;
        }
        var v_544 : vec3<f32>;
        if (v_543) {
          v_544 = (v_542 + ((vec3<f32>(0.15999999642372131348f, 0.15000000596046447754f, 0.03999999910593032837f) * exp((vec3<f32>(-1.12999999523162841797f, -0.41999998688697814941f, -0.28999999165534973145f) * v_29.y))) * v_30));
        } else {
          v_544 = v_542;
        }
        let v_545 = ((v_544 * v_16) * (1.0f + clamp(dot(v_537, vec2<f32>(0.64999997615814208984f, 1.14999997615814208984f)), -0.36000001430511474609f, 0.43999999761581420898f)));
        v_492 = v_538;
        v_493 = v_545;
      } else {
        v_492 = v_490;
        v_493 = v_489;
      }
      let v_546 = v_493;
      let v_547 = v_492;
      let v_548 = (WaterFsUniforms.cameraPosition_crossingTime.xyz - v_3);
      let v_549 = normalize(v_548);
      var v_550 : vec3<f32>;
      var v_551 : f32;
      switch(0u) {
        default: {
          let v_552 = WaterFsUniforms.highlightTint_windowLight.w;
          let v_553 = WaterFsUniforms.flagsC.z;
          var v_554 : bool;
          if ((v_553 != 0i)) {
            v_554 = (v_552 <= 0.0f);
          } else {
            v_554 = true;
          }
          if (v_554) {
            v_550 = vec3<f32>();
            v_551 = v_552;
            break;
          }
          let v_555 = textureDimensions(lightClusters, 0i);
          let v_556 = vec2<f32>(f32(v_555.x), f32(v_555.y));
          var v_557 : vec2<i32>;
          var v_558 : bool;
          switch(0u) {
            default: {
              let v_559 = (v_553 == 2i);
              if (v_559) {
                v_557 = vec2<i32>(0i, WaterFsUniforms.flagsC.w);
                v_558 = v_559;
                break;
              }
              let v_560 = WaterFsUniforms.lightClusterLayout.x;
              let v_561 = floor((v_9 / vec2<f32>(v_560, v_560)));
              let v_562 = WaterFsUniforms.lightClusterLayout.y;
              let v_563 = vec2<f32>(v_562, v_562);
              let v_564 = (v_561 - (v_563 * floor((v_561 / v_563))));
              let v_565 = (i32(WaterFsUniforms.lightClusterLayout.z) + ((i32(v_564.y) * i32(v_562)) + i32(v_564.x)));
              let v_566 = textureSampleLevel(lightClusters, lightClustersSmp, ((vec2<f32>(vec2<i32>((v_565 % 256i), (v_565 / 256i))) + vec2<f32>(0.5f)) / v_556), 0.0f);
              v_557 = vec2<i32>(i32(v_566.x), i32(v_566.y));
              v_558 = v_559;
            }
          }
          let v_567 = v_558;
          let v_568 = v_557;
          let v_569 = reflect(-(v_549), v_547);
          var v_570 : vec3<f32>;
          {
            var v_571 : vec3<f32>;
            v_571 = vec3<f32>();
            var v_572 : i32;
            v_572 = 0i;
            loop {
              var v_573 : vec3<f32>;
              let v_574 = v_572;
              let v_575 = v_571;
              if ((v_574 < v_568.y)) {
                var v_576 : i32;
                switch(0u) {
                  default: {
                    if (v_567) {
                      v_576 = v_574;
                      break;
                    }
                    let v_577 = (v_568.x + v_574);
                    let v_578 = (i32(WaterFsUniforms.lightClusterLayout.w) + (v_577 / 4i));
                    let v_579 = textureSampleLevel(lightClusters, lightClustersSmp, ((vec2<f32>(vec2<i32>((v_578 % 256i), (v_578 / 256i))) + vec2<f32>(0.5f)) / v_556), 0.0f);
                    let v_580 = (v_577 % 4i);
                    if ((v_580 == 0i)) {
                      v_576 = i32(v_579.x);
                      break;
                    }
                    if ((v_580 == 1i)) {
                      v_576 = i32(v_579.y);
                      break;
                    }
                    if ((v_580 == 2i)) {
                      v_576 = i32(v_579.z);
                      break;
                    }
                    v_576 = i32(v_579.w);
                  }
                }
                let v_581 = (v_576 * 4i);
                let v_582 = textureSampleLevel(lightClusters, lightClustersSmp, ((vec2<f32>(vec2<i32>((v_581 % 256i), (v_581 / 256i))) + vec2<f32>(0.5f)) / v_556), 0.0f);
                let v_583 = (v_582.xyz - v_3);
                let v_584 = length(v_583);
                let v_585 = v_582.w;
                if ((v_584 >= v_585)) {
                  v_573 = v_575;
                  continue;
                }
                let v_586 = max(v_584, 0.00100000004749745131f);
                let v_587 = (v_583 / vec3<f32>(v_586, v_586, v_586));
                let v_588 = (v_581 + 1i);
                let v_589 = textureSampleLevel(lightClusters, lightClustersSmp, ((vec2<f32>(vec2<i32>((v_588 % 256i), (v_588 / 256i))) + vec2<f32>(0.5f)) / v_556), 0.0f);
                let v_590 = (v_581 + 3i);
                let v_591 = textureSampleLevel(lightClusters, lightClustersSmp, ((vec2<f32>(vec2<i32>((v_590 % 256i), (v_590 / 256i))) + vec2<f32>(0.5f)) / v_556), 0.0f);
                let v_592 = v_591.y;
                var v_593 : f32;
                if ((v_592 >= 0.0f)) {
                  let v_594 = (v_581 + 2i);
                  v_593 = smoothstep(v_592, v_591.x, dot(normalize(textureSampleLevel(lightClusters, lightClustersSmp, ((vec2<f32>(vec2<i32>((v_594 % 256i), (v_594 / 256i))) + vec2<f32>(0.5f)) / v_556), 0.0f).xyz), -(v_587)));
                } else {
                  v_593 = 1.0f;
                }
                let v_595 = v_593;
                let v_596 = (1.0f - (v_584 / v_585));
                let v_597 = pow(max(dot(v_569, v_587), 0.0f), 48.0f);
                v_573 = (v_575 + (v_589.xyz * ((((v_589.w * v_596) * v_596) * v_595) * ((0.15999999642372131348f * max(v_587.y, 0.0f)) + (1.20000004768371582031f * v_597)))));
                continue;
              } else {
                v_570 = v_575;
                break;
              }

              continuing {
                v_571 = v_573;
                v_572 = (v_574 + 1i);
              }
            }
          }
          v_550 = (v_570 * v_552);
          v_551 = v_552;
        }
      }
      let v_598 = v_551;
      let v_599 = v_550;
      if ((WaterFsUniforms.flagsA.w == 0i)) {
        let v_600 = (0.55000001192092895508f * v_481);
        let v_601 = mix(v_546, (vec3<f32>(0.64999997615814208984f, 0.77999997138977050781f, 0.80000001192092895508f) * v_16), vec3<f32>(v_600, v_600, v_600));
        var v_602 : vec3<f32>;
        switch(0u) {
          default: {
            var v_603 : f32;
            switch(0u) {
              default: {
                if ((WaterFsUniforms.flagsB.w == 0i)) {
                  v_603 = -1.0f;
                  break;
                }
                let v_604 = textureSampleLevel(sceneDepth, sceneDepthSmp, (v_1.xy * WaterFsUniforms.sceneDepthParams.zw), 0.0f).x;
                if ((v_604 >= 1.0f)) {
                  v_603 = -1.0f;
                  break;
                }
                let v_605 = WaterFsUniforms.sceneDepthParams.x;
                let v_606 = WaterFsUniforms.sceneDepthParams.y;
                let v_607 = (v_605 * v_606);
                let v_608 = (v_606 - v_605);
                let v_609 = ((v_607 / max((v_606 - (v_604 * v_608)), 0.00000099999999747524f)) - (v_607 / max((v_606 - (v_1.z * v_608)), 0.00000099999999747524f)));
                v_603 = select(v_609, -1.0f, (v_609 < 0.0f));
              }
            }
            let v_610 = v_603;
            if ((v_610 < 0.0f)) {
              v_602 = v_601;
              break;
            }
            let v_611 = length(v_548);
            let v_612 = ((1.0f - smoothstep(0.20000000298023223877f, (2.0f + (0.01499999966472387314f * v_611)), v_610)) * (1.0f - smoothstep(250.0f, 400.0f, v_611)));
            let v_613 = v_3.x;
            let v_614 = v_3.z;
            let v_615 = (v_612 * smoothstep(0.25f, 0.69999998807907104492f, (0.5f + (0.5f * sin(((((v_613 * 1.89999997615814208984f) + (v_614 * 1.29999995231628417969f)) + (1.5f * sin(((v_614 * 0.69999998807907104492f) - (v_613 * 0.40000000596046447754f))))) + WaterFsUniforms.detailPhase_wakeAmp_surfScale.x))))));
            var v_616 : f32;
            var v_617 : f32;
            if ((WaterFsUniforms.wakeOffset_presScale_histGain.z > 1.0f)) {
              let v_618 = (floor(((v_612 * 3.0f) + 0.5f)) * 0.3333333432674407959f);
              v_616 = (floor(((v_615 * 3.0f) + 0.5f)) * 0.3333333432674407959f);
              v_617 = v_618;
            } else {
              v_616 = v_615;
              v_617 = v_612;
            }
            let v_619 = v_617;
            let v_620 = (0.55000001192092895508f * v_616);
            v_602 = mix((v_601 * (1.0f + (0.10000000149011611938f * v_619))), (vec3<f32>(0.69999998807907104492f, 0.81999999284744262695f, 0.83999997377395629883f) * v_16), vec3<f32>(v_620, v_620, v_620));
          }
        }
        let v_621 = v_602;
        var v_622 : vec2<f32>;
        switch(0u) {
          default: {
            var v_623 : bool;
            if ((v_28 != 0i)) {
              v_623 = (WaterFsUniforms.shoreFoam_gustOffset.x <= 0.0f);
            } else {
              v_623 = true;
            }
            var v_624 : bool;
            if (!(v_623)) {
              v_624 = (v_30 <= 0.0f);
            } else {
              v_624 = true;
            }
            if (v_624) {
              v_622 = vec2<f32>();
              break;
            }
            let v_625 = max((v_29.x - WaterFsUniforms.shoreFoam_gustOffset.y), 0.0f);
            let v_626 = (1.0f - smoothstep(0.30000001192092895508f, 1.60000002384185791016f, v_625));
            let v_627 = (v_9 * 0.44999998807907104492f);
            let v_628 = floor(v_627);
            let v_629 = fract(v_627);
            let v_630 = ((v_629 * v_629) * (vec2<f32>(3.0f) - (v_629 * 2.0f)));
            let v_631 = v_630.x;
            let v_632 = (0.64999997615814208984f * mix(mix(fract((sin(dot(v_628, vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_628 + vec2<f32>(1.0f, 0.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_631), mix(fract((sin(dot((v_628 + vec2<f32>(0.0f, 1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_628 + vec2<f32>(1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_631), v_630.y));
            let v_633 = ((v_9 * 1.29999995231628417969f) + vec2<f32>(17.0f));
            let v_634 = floor(v_633);
            let v_635 = fract(v_633);
            let v_636 = ((v_635 * v_635) * (vec2<f32>(3.0f) - (v_635 * 2.0f)));
            let v_637 = v_636.x;
            let v_638 = (v_632 + (0.34999999403953552246f * mix(mix(fract((sin(dot(v_634, vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_634 + vec2<f32>(1.0f, 0.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_637), mix(fract((sin(dot((v_634 + vec2<f32>(0.0f, 1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_634 + vec2<f32>(1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_637), v_636.y)));
            v_622 = ((vec2<f32>(v_626, (((1.0f - smoothstep(0.05000000074505805969f, 0.40000000596046447754f, v_625)) * smoothstep(0.44999998807907104492f, 0.69999998807907104492f, v_638)) * (1.0f - smoothstep(150.0f, 350.0f, length(v_548))))) * v_30) * WaterFsUniforms.shoreFoam_gustOffset.x);
          }
        }
        let v_639 = v_622;
        let v_640 = (0.40000000596046447754f * v_639.y);
        let v_641 = mix((v_621 * (1.0f - (0.11999999731779098511f * v_639.x))), (vec3<f32>(0.66000002622604370117f, 0.80000001192092895508f, 0.81999999284744262695f) * v_16), vec3<f32>(v_640, v_640, v_640));
        var v_642 : f32;
        switch(0u) {
          default: {
            if ((WaterFsUniforms.flagsB.x == 0i)) {
              v_642 = 1.0f;
              break;
            }
            let v_643 = WaterFsUniforms.sunDirection_waterShadowFloor.w;
            var v_644 : f32;
            switch(0u) {
              default: {
                let v_645 = vec4<f32>(v_33, v_3.y, v_32, 1.0f);
                let v_646 = (v_645 * transpose(WaterFsUniforms.lightViewProjection));
                let v_647 = v_646.w;
                let v_648 = (v_646.xyz / vec3<f32>(v_647, v_647, v_647));
                let v_649 = v_648.x;
                let v_650 = ((v_649 * 0.5f) + 0.5f);
                let v_651 = v_648.y;
                let v_652 = (0.5f - (v_651 * 0.5f));
                let v_653 = v_648.z;
                let v_654 = max(abs(v_649), abs(v_651));
                var v_655 : bool;
                if ((v_650 > 0.0f)) {
                  v_655 = (v_650 < 1.0f);
                } else {
                  v_655 = false;
                }
                var v_656 : bool;
                if (v_655) {
                  v_656 = (v_652 > 0.0f);
                } else {
                  v_656 = false;
                }
                var v_657 : bool;
                if (v_656) {
                  v_657 = (v_652 < 1.0f);
                } else {
                  v_657 = false;
                }
                var v_658 : bool;
                if (v_657) {
                  v_658 = (v_653 > 0.0f);
                } else {
                  v_658 = false;
                }
                var v_659 : bool;
                if (v_658) {
                  v_659 = (v_653 < 1.0f);
                } else {
                  v_659 = false;
                }
                var v_660 : f32;
                if (v_659) {
                  v_660 = select(1.0f, 0.0f, ((v_653 - 0.00018000000272877514f) > textureSampleLevel(shadowMap, shadowSmp, vec2<f32>(v_650, v_652), 0.0f).x));
                } else {
                  v_660 = 1.0f;
                }
                let v_661 = v_660;
                if ((WaterFsUniforms.flagsB.y == 0i)) {
                  v_644 = v_661;
                  break;
                }
                let v_662 = (1.0f - smoothstep(0.69999998807907104492f, 0.94999998807907104492f, v_654));
                if ((v_662 >= 1.0f)) {
                  v_644 = v_661;
                  break;
                }
                let v_663 = (v_645 * transpose(WaterFsUniforms.farLightViewProjection));
                let v_664 = v_663.w;
                let v_665 = (v_663.xyz / vec3<f32>(v_664, v_664, v_664));
                let v_666 = v_665.x;
                let v_667 = ((v_666 * 0.5f) + 0.5f);
                let v_668 = v_665.y;
                let v_669 = (0.5f - (v_668 * 0.5f));
                let v_670 = v_665.z;
                var v_671 : bool;
                if ((v_667 > 0.0f)) {
                  v_671 = (v_667 < 1.0f);
                } else {
                  v_671 = false;
                }
                var v_672 : bool;
                if (v_671) {
                  v_672 = (v_669 > 0.0f);
                } else {
                  v_672 = false;
                }
                var v_673 : bool;
                if (v_672) {
                  v_673 = (v_669 < 1.0f);
                } else {
                  v_673 = false;
                }
                var v_674 : bool;
                if (v_673) {
                  v_674 = (v_670 > 0.0f);
                } else {
                  v_674 = false;
                }
                var v_675 : bool;
                if (v_674) {
                  v_675 = (v_670 < 1.0f);
                } else {
                  v_675 = false;
                }
                var v_676 : f32;
                if (v_675) {
                  v_676 = mix(select(1.0f, 0.0f, ((v_670 - 0.00011454545165179297f) > textureSampleLevel(farShadowMap, farShadowSmp, vec2<f32>(v_667, v_669), 0.0f).x)), 1.0f, smoothstep(0.80000001192092895508f, 0.98000001907348632812f, max(abs(v_666), abs(v_668))));
                } else {
                  v_676 = 1.0f;
                }
                v_644 = mix(v_676, v_661, v_662);
              }
            }
            v_642 = mix(v_643, 1.0f, v_644);
          }
        }
        let v_677 = ((v_641 * v_642) + v_599);
        v_8 = vec4<f32>(v_677.x, v_677.y, v_677.z, 1.0f);
        break;
      }
      let v_678 = vec4<f32>(v_33, v_3.y, v_32, 1.0f);
      let v_679 = (v_678 * transpose(WaterFsUniforms.reflectionViewProjection));
      let v_680 = v_679.w;
      let v_681 = max(v_680, 0.00009999999747378752f);
      let v_682 = (v_679.xy / vec2<f32>(v_681, v_681));
      let v_683 = v_3.x;
      let v_684 = v_3.z;
      let v_685 = (vec2<f32>((sin(((v_683 * 0.09000000357627868652f) + WaterFsUniforms.reflectionRipplePhase.x)) + sin(((v_684 * 0.05000000074505805969f) - WaterFsUniforms.reflectionRipplePhase.y))), (sin(((v_684 * 0.07999999821186065674f) + WaterFsUniforms.reflectionRipplePhase.z)) + sin(((v_683 * 0.03999999910593032837f) + WaterFsUniforms.reflectionRipplePhase.w)))) * 0.00249999994412064552f);
      var v_686 : vec2<f32>;
      if (v_140) {
        v_686 = (v_547.xz * 0.07999999821186065674f);
      } else {
        v_686 = v_685;
      }
      let v_687 = v_686;
      var v_688 : bool;
      if (v_432) {
        v_688 = (v_138 == 0i);
      } else {
        v_688 = false;
      }
      var v_689 : vec2<f32>;
      if (v_688) {
        v_689 = ((v_547.xz * 0.05999999865889549255f) + (v_687 * mix(0.25f, 0.75f, v_35)));
      } else {
        v_689 = v_687;
      }
      let v_690 = v_689;
      var v_691 : vec2<f32>;
      var v_692 : f32;
      if (v_491) {
        var v_693 : f32;
        if (v_432) {
          v_693 = (1.0f - smoothstep(0.10000000149011611938f, 0.30000001192092895508f, v_549.y));
        } else {
          v_693 = 0.0f;
        }
        let v_694 = v_693;
        let v_695 = v_547.xz;
        let v_696 = (v_695 * vec2<f32>(-0.09000000357627868652f, -0.23999999463558197021f));
        let v_697 = (v_695 * vec2<f32>(-28.8000011444091796875f, -48.0f));
        let v_698 = vec2<f32>(v_694, v_694);
        let v_699 = mix(((round((v_697 * 0.5f)) * 2.0f) * vec2<f32>(0.00312500004656612873f, 0.00499999988824129105f)), v_696, v_698);
        let v_700 = WaterFsUniforms.nordicOptions.w;
        var v_701 : vec2<f32>;
        if ((v_700 == 1.0f)) {
          v_701 = mix((round(v_697) * vec2<f32>(0.00312500004656612873f, 0.00499999988824129105f)), v_696, v_698);
        } else {
          v_701 = v_699;
        }
        let v_702 = (v_700 == 2.0f);
        v_691 = select(v_701, v_696, vec2<bool>(v_702, v_702));
        v_692 = v_694;
      } else {
        v_691 = v_690;
        v_692 = 0.0f;
      }
      let v_703 = v_692;
      let v_704 = v_691;
      let v_705 = (vec2<f32>(((v_682.x * 0.5f) + 0.5f), (0.5f - (v_682.y * 0.5f))) + vec2<f32>(v_704.x, -(v_704.y)));
      let v_706 = min(v_705, (vec2<f32>(1.0f) - v_705));
      let v_707 = select(smoothstep(0.0f, 0.02500000037252902985f, min(v_706.x, v_706.y)), 0.0f, (v_680 <= 0.0f));
      let v_708 = clamp(v_705, vec2<f32>(0.00400000018998980522f), vec2<f32>(0.99599999189376831055f));
      let v_709 = textureSampleLevel(reflectionTexture, reflectionSmp, v_708, 0.0f);
      let v_710 = v_709.xyz;
      let v_711 = dot(v_547, v_549);
      let v_712 = max(0.0f, v_711);
      let v_713 = (1.0f - v_712);
      let v_714 = (v_713 * v_713);
      let v_715 = mix(0.10000000149011611938f, select(0.41999998688697814941f, 0.29999998211860656738f, v_140), v_714);
      var v_716 : f32;
      if (v_432) {
        v_716 = mix(0.12999999523162841797f, mix(0.37999999523162841797f, 0.25f, v_35), v_714);
      } else {
        v_716 = v_715;
      }
      let v_717 = ((v_716 * (1.0f - (0.5f * v_54))) * v_707);
      let v_718 = mix(v_546, (v_710 * vec3<f32>(0.95999997854232788086f, 0.99000000953674316406f, 1.0f)), vec3<f32>(v_717, v_717, v_717));
      let v_719 = WaterFsUniforms.glintColor_glintSparkle.xyz;
      var v_720 : f32;
      if (any((v_719 > vec3<f32>()))) {
        var v_721 : f32;
        switch(0u) {
          default: {
            var v_722 : bool;
            if (v_53) {
              v_722 = (v_139 == 0i);
            } else {
              v_722 = true;
            }
            if (v_722) {
              v_721 = 0.0f;
              break;
            }
            let v_723 = normalize(WaterFsUniforms.sunDirection_waterShadowFloor.xyz);
            let v_724 = -(v_549);
            let v_725 = smoothstep(0.89999997615814208984f, 0.98500001430511474609f, dot(reflect(v_724, v_547), v_723));
            if ((v_725 <= 0.0f)) {
              v_721 = 0.0f;
              break;
            }
            let v_726 = (v_9 + (vec2<f32>(sin(((v_32 * 0.82999998331069946289f) + (2.0f * sin((v_33 * 0.31000000238418579102f))))), sin(((v_33 * 0.70999997854232788086f) + (2.0f * sin((v_32 * 0.37000000476837158203f)))))) * 0.89999997615814208984f));
            var v_727 : vec2<f32>;
            {
              var v_728 : vec2<f32>;
              v_728 = vec2<f32>();
              var v_729 : i32;
              v_729 = 0i;
              loop {
                let v_730 = v_729;
                let v_731 = v_728;
                if ((v_730 < 5i)) {
                  continue;
                } else {
                  v_727 = v_731;
                  break;
                }

                continuing {
                  let v_732 = WaterFsUniforms.glitterWaves[v_730].xy;
                  let v_733 = length(v_732);
                  v_728 = (v_731 + ((v_732 / vec2<f32>(v_733, v_733)) * cos((dot(v_732, v_726) - WaterFsUniforms.glitterWaves[v_730].z))));
                  v_729 = (v_730 + 1i);
                }
              }
            }
            let v_734 = v_727;
            let v_735 = dot(reflect(v_724, normalize(vec3<f32>((v_547.x - (0.10999999940395355225f * v_734.x)), v_547.y, (v_547.z - (0.10999999940395355225f * v_734.y))))), v_723);
            let v_736 = (1.0f - (0.00120000005699694157f * (1.0f + (3.0f * min(v_10, 4.0f)))));
            let v_737 = length(v_548);
            let v_738 = ((((v_725 * step(v_736, v_735)) * mix(0.34999999403953552246f, 1.0f, v_35)) * smoothstep(10.0f, 35.0f, v_737)) * (1.0f - (0.89999997615814208984f * WaterFsUniforms.squallWater.w)));
            let v_739 = WaterFsUniforms.glintColor_glintSparkle.w;
            if ((v_739 >= 1.0f)) {
              v_721 = v_738;
              break;
            }
            v_721 = ((v_738 * step(fract((dot(floor((v_726 * 1.70000004768371582031f)), vec2<f32>(0.61799997091293334961f, 0.38190001249313354492f)) * 7.30999994277954101562f)), v_739)) * (1.0f - smoothstep(1.5f, 4.5f, v_10)));
          }
        }
        let v_740 = (0.75f * v_721);
        var v_741 : f32;
        switch(0u) {
          default: {
            let v_742 = WaterFsUniforms.waterLight_glintSheen.w;
            var v_743 : bool;
            if (!((v_742 <= 0.0f))) {
              v_743 = (v_52 == 0i);
            } else {
              v_743 = true;
            }
            var v_744 : bool;
            if (!(v_743)) {
              v_744 = (v_139 == 0i);
            } else {
              v_744 = true;
            }
            if (v_744) {
              v_741 = 0.0f;
              break;
            }
            let v_745 = normalize(WaterFsUniforms.sunDirection_waterShadowFloor.xyz);
            let v_746 = reflect(-(v_549), normalize(mix(v_547, vec3<f32>(0.0f, 1.0f, 0.0f), vec3<f32>(0.34999999403953552246f))));
            let v_747 = normalize(v_746.xz);
            let v_748 = normalize(v_745.xz);
            let v_749 = v_748.y;
            let v_750 = v_748.x;
            let v_751 = abs(atan2(((v_747.x * v_749) - (v_747.y * v_750)), dot(v_747, v_748)));
            let v_752 = abs((asin(clamp(v_746.y, -1.0f, 1.0f)) - asin(clamp(v_745.y, -1.0f, 1.0f))));
            let v_753 = ((1.0f - smoothstep(0.03500000014901161194f, 0.09000000357627868652f, v_751)) * (1.0f - smoothstep(0.05999999865889549255f, 0.40000000596046447754f, v_752)));
            let v_754 = length(v_548);
            v_741 = ((v_742 * floor(((((v_753 * mix(0.40000000596046447754f, 1.0f, step(-0.25f, sin((((dot(v_9, v_748) * 1.29999995231628417969f) + (1.60000002384185791016f * sin((dot(v_9, vec2<f32>(-(v_749), v_750)) * 0.44999998807907104492f)))) + WaterFsUniforms.detailPhase_wakeAmp_surfScale.x))))) * ((mix(0.60000002384185791016f, 1.0f, v_35) * smoothstep(10.0f, 35.0f, v_754)) * (1.0f - (0.89999997615814208984f * WaterFsUniforms.squallWater.w)))) * 3.0f) + 0.34999999403953552246f))) * 0.3333333432674407959f);
          }
        }
        v_720 = max(v_740, v_741);
      } else {
        v_720 = 0.0f;
      }
      let v_755 = v_720;
      var v_756 : vec3<f32>;
      var v_757 : vec3<f32>;
      var v_758 : f32;
      if (v_491) {
        let v_759 = (0.03999999910593032837f + (0.95999997854232788086f * pow((1.0f - clamp(v_711, 0.0f, 1.0f)), 3.79999995231628417969f)));
        var v_760 : vec3<f32> = v_710;
        v_760.y = max(v_709.y, (0.83999997377395629883f * v_709.z));
        let v_761 = v_760;
        let v_762 = (v_707 * v_759);
        let v_763 = sqrt(mix((v_546 * v_546), (v_761 * v_761), vec3<f32>(v_762, v_762, v_762)));
        let v_764 = dot(v_763, vec3<f32>(0.23999999463558197021f, 0.66000002622604370117f, 0.10000000149011611938f));
        let v_765 = mix((round((v_764 * 13.0f)) * 0.07692307978868484497f), v_764, v_703);
        let v_766 = WaterFsUniforms.nordicOptions.w;
        var v_767 : f32;
        if ((v_766 == 1.0f)) {
          v_767 = mix((round((v_764 * 26.0f)) * 0.03846153989434242249f), v_764, v_703);
        } else {
          v_767 = v_765;
        }
        let v_768 = select(v_767, v_764, (v_766 == 2.0f));
        let v_769 = vec3<f32>(v_768, v_768, v_768);
        let v_770 = mix(((v_763 + v_769) - vec3<f32>(v_764, v_764, v_764)), mix(vec3<f32>(0.01600000075995922089f, 0.09000000357627868652f, 0.18999999761581420898f), vec3<f32>(0.61000001430511474609f, 0.86000001430511474609f, 0.91000002622604370117f), v_769), vec3<f32>(0.18000000715255737305f));
        let v_771 = min(1.0f, (round((pow(max(0.0f, dot(v_547, normalize((v_549 + normalize(WaterFsUniforms.sunDirection_waterShadowFloor.xyz))))), 940.0f) * 4.0f)) * 0.375f));
        let v_772 = WaterFsUniforms.nordicOptions.y;
        var v_773 : f32;
        if ((v_772 == 1.0f)) {
          v_773 = (v_771 * 0.40000000596046447754f);
        } else {
          v_773 = v_771;
        }
        let v_774 = select(v_773, 0.0f, (v_772 == 2.0f));
        v_756 = v_770;
        v_757 = vec3<f32>();
        v_758 = v_774;
      } else {
        var v_775 : vec3<f32>;
        var v_776 : f32;
        if (v_140) {
          let v_777 = normalize((v_549 + normalize(WaterFsUniforms.sunDirection_waterShadowFloor.xyz)));
          var v_778 : vec3<f32>;
          if (v_432) {
            v_778 = (vec3<f32>(0.09000000357627868652f, 0.10000000149011611938f, 0.08500000089406967163f) * mix(0.25f, 1.0f, v_35));
          } else {
            v_778 = vec3<f32>(0.28000000119209289551f, 0.25f, 0.17000000178813934326f);
          }
          let v_779 = v_778;
          let v_780 = pow(max(dot(v_547, v_777), 0.0f), 96.0f);
          v_775 = v_779;
          v_776 = v_780;
        } else {
          v_775 = vec3<f32>();
          v_776 = 0.0f;
        }
        let v_781 = v_776;
        let v_782 = v_775;
        v_756 = v_718;
        v_757 = v_782;
        v_758 = v_781;
      }
      let v_783 = v_758;
      let v_784 = v_757;
      let v_785 = v_756;
      let v_786 = max(v_755, v_783);
      var v_787 : f32;
      switch(0u) {
        default: {
          var v_788 : bool;
          if (!((WaterFsUniforms.terrainRect.z == 0.0f))) {
            v_788 = (v_786 < 0.00100000004749745131f);
          } else {
            v_788 = true;
          }
          if (v_788) {
            v_787 = 1.0f;
            break;
          }
          let v_789 = WaterFsUniforms.sunDirection_waterShadowFloor;
          let v_790 = WaterFsUniforms.terrainRect;
          let v_791 = v_790.zw;
          let v_792 = (normalize(vec2<f32>(-(v_789.x), v_789.z)) * v_791);
          let v_793 = asin(v_789.y);
          let v_794 = tan((v_793 - 0.04699999839067459106f));
          let v_795 = tan((v_793 + 0.04699999839067459106f));
          var v_796 : f32;
          var v_797 : f32;
          var v_798 : bool;
          {
            var v_799 : f32;
            v_799 = v_794;
            var v_800 : f32;
            v_800 = 32.0f;
            var v_801 : i32;
            v_801 = 0i;
            loop {
              var v_802 : f32;
              var v_803 : f32;
              let v_804 = v_801;
              let v_805 = v_800;
              let v_806 = v_799;
              if ((v_804 < 48i)) {
                let v_807 = v_3.y;
                if (((v_805 * v_806) > (655.3499755859375f - v_807))) {
                  v_796 = 0.0f;
                  v_797 = v_806;
                  v_798 = false;
                  break;
                }
                let v_808 = (((vec2<f32>(-(v_683), v_684) - v_790.xy) * v_791) + (v_792 * v_805));
                var v_809 : bool;
                if (!(any((v_808 < vec2<f32>())))) {
                  v_809 = any((v_808 > vec2<f32>(1.0f)));
                } else {
                  v_809 = true;
                }
                if (v_809) {
                  v_796 = 0.0f;
                  v_797 = v_806;
                  v_798 = false;
                  break;
                }
                let v_810 = dot(textureSampleLevel(terrainHeights, terrainSmp, v_808, 0.0f).xy, vec2<f32>(652.79998779296875f, 2.54999995231628417969f));
                var v_811 : f32;
                if ((v_810 > 0.0f)) {
                  let v_812 = max(v_806, ((v_810 - v_807) / v_805));
                  if ((v_812 >= v_795)) {
                    v_796 = 0.0f;
                    v_797 = v_812;
                    v_798 = true;
                    break;
                  }
                  v_811 = v_812;
                } else {
                  v_811 = v_806;
                }
                let v_813 = v_811;
                let v_814 = (v_805 + max(32.0f, (v_805 * 0.10999999940395355225f)));
                v_802 = v_813;
                v_803 = v_814;
                continue;
              } else {
                v_796 = 0.0f;
                v_797 = v_806;
                v_798 = false;
                break;
              }

              continuing {
                let v_815 = v_803;
                v_799 = v_802;
                v_800 = v_815;
                v_801 = (v_804 + 1i);
              }
            }
          }
          let v_816 = v_798;
          let v_817 = v_797;
          let v_818 = v_796;
          if (v_816) {
            v_787 = v_818;
            break;
          }
          v_787 = (1.0f - smoothstep(v_794, v_795, v_817));
        }
      }
      let v_819 = v_787;
      let v_820 = (WaterFsUniforms.highlightTint_windowLight.xyz * (v_783 * v_819));
      var v_821 : vec3<f32>;
      if (v_491) {
        v_821 = (mix(v_785, vec3<f32>(0.94999998807907104492f, 0.99000000953674316406f, 1.0f), v_820) + ((vec3<f32>(0.11999999731779098511f, 0.21999999880790710449f, 0.18000000715255737305f) * clamp(v_431.x, 0.0f, 1.0f)) * v_16));
      } else {
        v_821 = (v_785 + (v_784 * v_820));
      }
      let v_822 = v_821;
      var v_823 : bool;
      if (!((WaterFsUniforms.detailPhase_wakeAmp_surfScale.z > 0.0f))) {
        v_823 = (WaterFsUniforms.flagsD.y > 0i);
      } else {
        v_823 = true;
      }
      var v_824 : bool;
      if (!(v_823)) {
        v_824 = (WaterFsUniforms.vesselMotion.y > 0.0f);
      } else {
        v_824 = true;
      }
      var v_825 : bool;
      if (!(v_824)) {
        v_825 = (WaterFsUniforms.stormArea.w > 0.0f);
      } else {
        v_825 = true;
      }
      var v_826 : bool;
      if (!(v_825)) {
        v_826 = (v_137.x > 0.0f);
      } else {
        v_826 = true;
      }
      var v_827 : vec3<f32>;
      if (v_826) {
        let v_828 = v_92.x;
        let v_829 = v_119.x;
        let v_830 = ((v_431.x - v_828) - v_829);
        var v_831 : f32;
        if ((WaterFsUniforms.flagsD.x != 0i)) {
          v_831 = (clamp(v_428, 0.0f, 1.0f) * clamp((v_830 * 3.33333325386047363281f), 0.0f, 1.0f));
        } else {
          v_831 = clamp((v_830 * 2.63157892227172851562f), 0.0f, 1.0f);
        }
        let v_832 = (v_831 * 0.64999997615814208984f);
        let v_833 = ((6.28318548202514648438f / max(WaterFsUniforms.vesselShape.y, 0.00100000004749745131f)) * v_828);
        let v_834 = length(vec3<f32>(v_833, v_92.y, v_92.z));
        let v_835 = max(v_832, (0.37999999523162841797f * (smoothstep(0.89999997615814208984f, 0.99000000953674316406f, (v_833 / max(v_834, 0.00009999999747378752f))) * smoothstep(0.11999999731779098511f, 0.5f, v_834))));
        let v_836 = (0.41999998688697814941f * v_829);
        let v_837 = length(vec3<f32>(v_836, v_119.y, v_119.z));
        let v_838 = max(v_835, (0.28000000119209289551f * (smoothstep(0.89999997615814208984f, 0.99000000953674316406f, (v_836 / max(v_837, 0.00009999999747378752f))) * smoothstep(0.11999999731779098511f, 0.5f, v_837))));
        let v_839 = (0.40000000596046447754f * v_137.x);
        let v_840 = length(vec3<f32>(v_839, v_137.y, v_137.z));
        let v_841 = max(v_838, (0.80000001192092895508f * (smoothstep(0.89999997615814208984f, 0.99000000953674316406f, (v_839 / max(v_840, 0.00009999999747378752f))) * smoothstep(0.11999999731779098511f, 0.5f, v_840))));
        let v_842 = (v_9 - WaterFsUniforms.stormArea.xy);
        let v_843 = max(v_118, 1.0f);
        let v_844 = (v_842 / vec2<f32>(v_843, v_843));
        let v_845 = max(0.0f, (1.0f - dot(v_844, v_844)));
        var v_846 : vec3<f32>;
        if ((WaterFsUniforms.stormArea.w > 0.0f)) {
          v_846 = (v_822 * (1.0f - (0.31999999284744262695f * (v_845 * v_845))));
        } else {
          v_846 = v_822;
        }
        v_827 = mix(v_846, (vec3<f32>(0.64999997615814208984f, 0.77999997138977050781f, 0.80000001192092895508f) * v_16), vec3<f32>(v_841, v_841, v_841));
      } else {
        v_827 = v_822;
      }
      let v_847 = (0.55000001192092895508f * v_481);
      let v_848 = mix(v_827, (vec3<f32>(0.64999997615814208984f, 0.77999997138977050781f, 0.80000001192092895508f) * v_16), vec3<f32>(v_847, v_847, v_847));
      var v_849 : vec3<f32>;
      if ((v_138 == 2i)) {
        v_849 = mix(v_848, (vec3<f32>(0.89999997615814208984f, 0.98000001907348632812f, 1.0f) * v_16), vec3<f32>(v_429, v_429, v_429));
      } else {
        v_849 = v_848;
      }
      let v_850 = v_849;
      var v_851 : vec3<f32>;
      switch(0u) {
        default: {
          var v_852 : f32;
          switch(0u) {
            default: {
              if ((WaterFsUniforms.flagsB.w == 0i)) {
                v_852 = -1.0f;
                break;
              }
              let v_853 = textureSampleLevel(sceneDepth, sceneDepthSmp, (v_1.xy * WaterFsUniforms.sceneDepthParams.zw), 0.0f).x;
              if ((v_853 >= 1.0f)) {
                v_852 = -1.0f;
                break;
              }
              let v_854 = WaterFsUniforms.sceneDepthParams.x;
              let v_855 = WaterFsUniforms.sceneDepthParams.y;
              let v_856 = (v_854 * v_855);
              let v_857 = (v_855 - v_854);
              let v_858 = ((v_856 / max((v_855 - (v_853 * v_857)), 0.00000099999999747524f)) - (v_856 / max((v_855 - (v_1.z * v_857)), 0.00000099999999747524f)));
              v_852 = select(v_858, -1.0f, (v_858 < 0.0f));
            }
          }
          let v_859 = v_852;
          if ((v_859 < 0.0f)) {
            v_851 = v_850;
            break;
          }
          let v_860 = length(v_548);
          let v_861 = ((1.0f - smoothstep(0.20000000298023223877f, (2.0f + (0.01499999966472387314f * v_860)), v_859)) * (1.0f - smoothstep(250.0f, 400.0f, v_860)));
          let v_862 = (v_861 * smoothstep(0.25f, 0.69999998807907104492f, (0.5f + (0.5f * sin(((((v_683 * 1.89999997615814208984f) + (v_684 * 1.29999995231628417969f)) + (1.5f * sin(((v_684 * 0.69999998807907104492f) - (v_683 * 0.40000000596046447754f))))) + WaterFsUniforms.detailPhase_wakeAmp_surfScale.x))))));
          var v_863 : f32;
          var v_864 : f32;
          if ((WaterFsUniforms.wakeOffset_presScale_histGain.z > 1.0f)) {
            let v_865 = (floor(((v_861 * 3.0f) + 0.5f)) * 0.3333333432674407959f);
            v_863 = (floor(((v_862 * 3.0f) + 0.5f)) * 0.3333333432674407959f);
            v_864 = v_865;
          } else {
            v_863 = v_862;
            v_864 = v_861;
          }
          let v_866 = v_864;
          let v_867 = (0.55000001192092895508f * v_863);
          v_851 = mix((v_850 * (1.0f + (0.10000000149011611938f * v_866))), (vec3<f32>(0.69999998807907104492f, 0.81999999284744262695f, 0.83999997377395629883f) * v_16), vec3<f32>(v_867, v_867, v_867));
        }
      }
      let v_868 = v_851;
      var v_869 : vec2<f32>;
      switch(0u) {
        default: {
          var v_870 : bool;
          if ((v_28 != 0i)) {
            v_870 = (WaterFsUniforms.shoreFoam_gustOffset.x <= 0.0f);
          } else {
            v_870 = true;
          }
          var v_871 : bool;
          if (!(v_870)) {
            v_871 = (v_30 <= 0.0f);
          } else {
            v_871 = true;
          }
          if (v_871) {
            v_869 = vec2<f32>();
            break;
          }
          let v_872 = max((v_29.x - WaterFsUniforms.shoreFoam_gustOffset.y), 0.0f);
          let v_873 = (1.0f - smoothstep(0.30000001192092895508f, 1.60000002384185791016f, v_872));
          let v_874 = (v_9 * 0.44999998807907104492f);
          let v_875 = floor(v_874);
          let v_876 = fract(v_874);
          let v_877 = ((v_876 * v_876) * (vec2<f32>(3.0f) - (v_876 * 2.0f)));
          let v_878 = v_877.x;
          let v_879 = (0.64999997615814208984f * mix(mix(fract((sin(dot(v_875, vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_875 + vec2<f32>(1.0f, 0.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_878), mix(fract((sin(dot((v_875 + vec2<f32>(0.0f, 1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_875 + vec2<f32>(1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_878), v_877.y));
          let v_880 = ((v_9 * 1.29999995231628417969f) + vec2<f32>(17.0f));
          let v_881 = floor(v_880);
          let v_882 = fract(v_880);
          let v_883 = ((v_882 * v_882) * (vec2<f32>(3.0f) - (v_882 * 2.0f)));
          let v_884 = v_883.x;
          let v_885 = (v_879 + (0.34999999403953552246f * mix(mix(fract((sin(dot(v_881, vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_881 + vec2<f32>(1.0f, 0.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_884), mix(fract((sin(dot((v_881 + vec2<f32>(0.0f, 1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_881 + vec2<f32>(1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_884), v_883.y)));
          v_869 = ((vec2<f32>(v_873, (((1.0f - smoothstep(0.05000000074505805969f, 0.40000000596046447754f, v_872)) * smoothstep(0.44999998807907104492f, 0.69999998807907104492f, v_885)) * (1.0f - smoothstep(150.0f, 350.0f, length(v_548))))) * v_30) * WaterFsUniforms.shoreFoam_gustOffset.x);
        }
      }
      let v_886 = v_869;
      let v_887 = (0.40000000596046447754f * v_886.y);
      let v_888 = (v_755 * v_819);
      let v_889 = mix(mix((v_868 * (1.0f - (0.11999999731779098511f * v_886.x))), (vec3<f32>(0.66000002622604370117f, 0.80000001192092895508f, 0.81999999284744262695f) * v_16), vec3<f32>(v_887, v_887, v_887)), v_719, vec3<f32>(v_888, v_888, v_888));
      var v_890 : vec4<f32>;
      switch(0u) {
        default: {
          let v_891 = smoothstep(0.5f, 1.0f, v_598);
          if ((v_891 <= 0.0f)) {
            v_890 = vec4<f32>();
            break;
          }
          var v_892 : f32;
          var v_893 : vec3<f32>;
          {
            var v_894 : vec3<f32>;
            v_894 = vec3<f32>();
            var v_895 : f32;
            v_895 = 0.0f;
            var v_896 : i32;
            v_896 = -4i;
            loop {
              var v_897 : vec3<f32>;
              var v_898 : f32;
              let v_899 = v_896;
              let v_900 = v_895;
              let v_901 = v_894;
              if ((v_899 <= 10i)) {
                let v_902 = f32(v_899);
                let v_903 = (v_708.y - ((v_902 * 2.0f) * WaterFsUniforms.objectLives_reflTexel.w));
                var v_904 : bool;
                if (!((v_903 < 0.0f))) {
                  v_904 = (v_903 > 1.0f);
                } else {
                  v_904 = true;
                }
                if (v_904) {
                  v_897 = v_901;
                  v_898 = v_900;
                  continue;
                }
                let v_905 = textureSampleLevel(reflectionTexture, reflectionSmp, vec2<f32>(v_708.x, v_903), 0.0f);
                let v_906 = ((smoothstep(0.20000000298023223877f, 0.36000001430511474609f, (v_905.x - v_905.z)) * smoothstep(0.51999998092651367188f, 0.69999998807907104492f, v_905.y)) * (1.0f - (abs(v_902) / select(12.0f, 6.0f, (v_899 < 0i)))));
                let v_907 = (v_906 > v_900);
                let v_908 = select(v_901, v_905.xyz, vec3<bool>(v_907, v_907, v_907));
                let v_909 = select(v_900, v_906, v_907);
                v_897 = v_908;
                v_898 = v_909;
                continue;
              } else {
                v_892 = v_900;
                v_893 = v_901;
                break;
              }

              continuing {
                let v_910 = v_898;
                v_894 = v_897;
                v_895 = v_910;
                v_896 = (v_899 + 1i);
              }
            }
          }
          let v_911 = v_893;
          v_890 = vec4<f32>(v_911.x, v_911.y, v_911.z, ((floor((((v_892 * (mix(0.25f, 1.0f, step(-0.34999999403953552246f, (sin((((v_32 * 1.89999997615814208984f) + (1.39999997615814208984f * sin((v_33 * 0.55000001192092895508f)))) + WaterFsUniforms.detailPhase_wakeAmp_surfScale.x)) + (0.60000002384185791016f * sin((((v_33 * 2.70000004768371582031f) - (v_32 * 0.80000001192092895508f)) + WaterFsUniforms.detailPhase_wakeAmp_surfScale.y)))))) * mix(1.0f, 0.75f, v_35))) * 3.0f) + 0.30000001192092895508f)) * 0.3333333432674407959f) * v_891));
        }
      }
      let v_912 = v_890;
      let v_913 = (v_912.w * v_707);
      let v_914 = mix(v_889, v_912.xyz, vec3<f32>(v_913, v_913, v_913));
      var v_915 : f32;
      switch(0u) {
        default: {
          if ((WaterFsUniforms.flagsB.x == 0i)) {
            v_915 = 1.0f;
            break;
          }
          let v_916 = WaterFsUniforms.sunDirection_waterShadowFloor.w;
          var v_917 : f32;
          switch(0u) {
            default: {
              let v_918 = (v_678 * transpose(WaterFsUniforms.lightViewProjection));
              let v_919 = v_918.w;
              let v_920 = (v_918.xyz / vec3<f32>(v_919, v_919, v_919));
              let v_921 = v_920.x;
              let v_922 = ((v_921 * 0.5f) + 0.5f);
              let v_923 = v_920.y;
              let v_924 = (0.5f - (v_923 * 0.5f));
              let v_925 = v_920.z;
              let v_926 = max(abs(v_921), abs(v_923));
              var v_927 : bool;
              if ((v_922 > 0.0f)) {
                v_927 = (v_922 < 1.0f);
              } else {
                v_927 = false;
              }
              var v_928 : bool;
              if (v_927) {
                v_928 = (v_924 > 0.0f);
              } else {
                v_928 = false;
              }
              var v_929 : bool;
              if (v_928) {
                v_929 = (v_924 < 1.0f);
              } else {
                v_929 = false;
              }
              var v_930 : bool;
              if (v_929) {
                v_930 = (v_925 > 0.0f);
              } else {
                v_930 = false;
              }
              var v_931 : bool;
              if (v_930) {
                v_931 = (v_925 < 1.0f);
              } else {
                v_931 = false;
              }
              var v_932 : f32;
              if (v_931) {
                v_932 = select(1.0f, 0.0f, ((v_925 - 0.00018000000272877514f) > textureSampleLevel(shadowMap, shadowSmp, vec2<f32>(v_922, v_924), 0.0f).x));
              } else {
                v_932 = 1.0f;
              }
              let v_933 = v_932;
              if ((WaterFsUniforms.flagsB.y == 0i)) {
                v_917 = v_933;
                break;
              }
              let v_934 = (1.0f - smoothstep(0.69999998807907104492f, 0.94999998807907104492f, v_926));
              if ((v_934 >= 1.0f)) {
                v_917 = v_933;
                break;
              }
              let v_935 = (v_678 * transpose(WaterFsUniforms.farLightViewProjection));
              let v_936 = v_935.w;
              let v_937 = (v_935.xyz / vec3<f32>(v_936, v_936, v_936));
              let v_938 = v_937.x;
              let v_939 = ((v_938 * 0.5f) + 0.5f);
              let v_940 = v_937.y;
              let v_941 = (0.5f - (v_940 * 0.5f));
              let v_942 = v_937.z;
              var v_943 : bool;
              if ((v_939 > 0.0f)) {
                v_943 = (v_939 < 1.0f);
              } else {
                v_943 = false;
              }
              var v_944 : bool;
              if (v_943) {
                v_944 = (v_941 > 0.0f);
              } else {
                v_944 = false;
              }
              var v_945 : bool;
              if (v_944) {
                v_945 = (v_941 < 1.0f);
              } else {
                v_945 = false;
              }
              var v_946 : bool;
              if (v_945) {
                v_946 = (v_942 > 0.0f);
              } else {
                v_946 = false;
              }
              var v_947 : bool;
              if (v_946) {
                v_947 = (v_942 < 1.0f);
              } else {
                v_947 = false;
              }
              var v_948 : f32;
              if (v_947) {
                v_948 = mix(select(1.0f, 0.0f, ((v_942 - 0.00011454545165179297f) > textureSampleLevel(farShadowMap, farShadowSmp, vec2<f32>(v_939, v_941), 0.0f).x)), 1.0f, smoothstep(0.80000001192092895508f, 0.98000001907348632812f, max(abs(v_938), abs(v_940))));
              } else {
                v_948 = 1.0f;
              }
              v_917 = mix(v_948, v_933, v_934);
            }
          }
          v_915 = mix(v_916, 1.0f, v_917);
        }
      }
      let v_949 = ((v_914 * v_915) + v_599);
      v_8 = vec4<f32>(v_949.x, v_949.y, v_949.z, 1.0f);
    }
  }
  v = v_8;
}

@fragment
fn main(@builtin(position) v_950 : vec4<f32>, @location(1u) v_951 : vec4<f32>, @location(2u) v_952 : vec3<f32>, @location(3u) v_953 : vec3<f32>) -> @location(0u) vec4<f32> {
  main_inner(v_950, v_951, v_952, v_953);
  return v;
}
