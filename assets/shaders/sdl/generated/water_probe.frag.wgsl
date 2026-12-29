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

@group(2u) @binding(6u) var objectWakeSmp : sampler;

@group(2u) @binding(7u) var stampField : texture_2d<f32>;

@group(2u) @binding(16u) var stampFieldSmp : sampler;

@group(2u) @binding(7u) var historyField : texture_2d<f32>;

@group(2u) @binding(17u) var historyFieldSmp : sampler;

@group(2u) @binding(8u) var sceneDepth : texture_2d<f32>;

@group(2u) @binding(18u) var sceneDepthSmp : sampler;

@group(2u) @binding(9u) var lightClusters : texture_2d<f32>;

@group(2u) @binding(19u) var lightClustersSmp : sampler;

@group(2u) @binding(10u) var nordicTile : texture_2d<f32>;

@group(2u) @binding(20u) var nordicTileSmp : sampler;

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
  var v_2 : array<vec2<f32>, 4u>;
  var v_3 : array<f32, 4u>;
  var v_4 : array<f32, 4u>;
  let v_5 = v_1.xz;
  var v_6 : vec3<f32>;
  switch(0u) {
    default: {
      if ((WaterFsUniforms.flagsA.x == 2i)) {
        let v_7 = WaterFsUniforms.coastRect.z;
        var v_8 : vec2<f32>;
        var v_9 : vec2<f32>;
        var v_10 : vec2<f32>;
        if ((v_7 > 0.0f)) {
          let v_11 = clamp(((v_5 - WaterFsUniforms.coastRect.xy) * v_7), vec2<f32>(), vec2<f32>(46.99900054931640625f));
          let v_12 = vec2<u32>(v_11);
          let v_13 = fract(v_11);
          let v_14 = ((v_12.y * 48u) + v_12.x);
          let v_15 = (WaterFsUniforms.coastNodes[(v_14 / 8u)][((v_14 / 2u) % 4u)] >> ((16u * (v_14 % 2u)) & 31u));
          let v_16 = (vec2<f32>(f32((v_15 & 255u)), f32(((v_15 >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
          let v_17 = (v_12 + vec2<u32>(1u, 0u));
          let v_18 = ((v_17.y * 48u) + v_17.x);
          let v_19 = (WaterFsUniforms.coastNodes[(v_18 / 8u)][((v_18 / 2u) % 4u)] >> ((16u * (v_18 % 2u)) & 31u));
          let v_20 = (vec2<f32>(f32((v_19 & 255u)), f32(((v_19 >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
          let v_21 = (v_12 + vec2<u32>(0u, 1u));
          let v_22 = ((v_21.y * 48u) + v_21.x);
          let v_23 = (WaterFsUniforms.coastNodes[(v_22 / 8u)][((v_22 / 2u) % 4u)] >> ((16u * (v_22 % 2u)) & 31u));
          let v_24 = (vec2<f32>(f32((v_23 & 255u)), f32(((v_23 >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
          let v_25 = (v_12 + vec2<u32>(1u));
          let v_26 = ((v_25.y * 48u) + v_25.x);
          let v_27 = (WaterFsUniforms.coastNodes[(v_26 / 8u)][((v_26 / 2u) % 4u)] >> ((16u * (v_26 % 2u)) & 31u));
          let v_28 = (vec2<f32>(f32((v_27 & 255u)), f32(((v_27 >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
          let v_29 = v_13.x;
          let v_30 = vec2<f32>(v_29, v_29);
          let v_31 = v_13.y;
          let v_32 = vec2<f32>(v_31, v_31);
          let v_33 = mix(mix(v_16, v_20, v_30), mix(v_24, v_28, v_30), v_32);
          let v_34 = (mix((v_20 - v_16), (v_28 - v_24), v_32) * v_7);
          v_8 = (mix((v_24 - v_16), (v_28 - v_20), v_30) * v_7);
          v_9 = v_34;
          v_10 = v_33;
        } else {
          v_8 = vec2<f32>();
          v_9 = vec2<f32>();
          v_10 = vec2<f32>(1.0f, 0.0f);
        }
        let v_35 = v_10;
        let v_36 = v_9;
        let v_37 = v_8;
        let v_38 = WaterFsUniforms.coastRect.w;
        let v_39 = vec2<f32>(cos(v_38), sin(v_38));
        let v_40 = v_35.y;
        let v_41 = (v_5 + (v_39 * v_40));
        var v_42 : vec3<f32>;
        {
          var v_43 : vec3<f32>;
          v_43 = vec3<f32>();
          var v_44 : i32;
          v_44 = 0i;
          loop {
            var v_45 : vec3<f32>;
            let v_46 = v_44;
            let v_47 = v_43;
            if ((v_46 < 10i)) {
              let v_48 = WaterFsUniforms.waveParameters[v_46];
              let v_49 = v_48.z;
              if ((v_49 == 0.0f)) {
                v_45 = v_47;
                continue;
              }
              let v_50 = v_48.xy;
              let v_51 = (dot(v_50, v_41) - v_48.w);
              let v_52 = sin(v_51);
              let v_53 = (length(v_50) * v_49);
              let v_54 = (v_50 * ((v_49 * cos(v_51)) * (1.0f + ((2.0f * v_53) * v_52))));
              v_45 = (v_47 + vec3<f32>((v_49 * (v_52 + (v_53 * ((v_52 * v_52) - 0.5f)))), v_54.x, v_54.y));
              continue;
            } else {
              v_42 = v_47;
              break;
            }

            continuing {
              v_43 = v_45;
              v_44 = (v_46 + 1i);
            }
          }
        }
        let v_55 = v_42;
        let v_56 = vec2<f32>(v_36.y, v_37.y);
        let v_57 = v_55.yz;
        let v_58 = v_35.x;
        let v_59 = vec2<f32>(v_36.x, v_37.x);
        let v_60 = ((((v_57 + (v_56 * dot(v_57, v_39)))).xy * v_58) + (v_59 * v_55.x));
        let v_61 = clamp(((v_58 - 0.20000000298023223877f) * 2.08333325386047363281f), 0.0f, 1.0f);
        let v_62 = ((v_61 * v_61) * (3.0f - (2.0f * v_61)));
        var v_63 : bool;
        if ((v_61 > 0.0f)) {
          v_63 = (v_61 < 1.0f);
        } else {
          v_63 = false;
        }
        var v_64 : f32;
        if (v_63) {
          v_64 = (((6.0f * v_61) * (1.0f - v_61)) * 2.08333325386047363281f);
        } else {
          v_64 = 0.0f;
        }
        let v_65 = v_64;
        let v_66 = clamp((v_40 * 0.40000000596046447754f), 0.0f, 1.0f);
        let v_67 = ((v_66 * v_66) * (3.0f - (2.0f * v_66)));
        var v_68 : bool;
        if ((v_66 > 0.0f)) {
          v_68 = (v_66 < 1.0f);
        } else {
          v_68 = false;
        }
        var v_69 : f32;
        if (v_68) {
          v_69 = (((6.0f * v_66) * (1.0f - v_66)) * 0.40000000596046447754f);
        } else {
          v_69 = 0.0f;
        }
        let v_70 = v_69;
        let v_71 = (v_62 * v_67);
        var v_72 : vec3<f32>;
        if ((v_71 > 0.0f)) {
          let v_73 = WaterFsUniforms.waveParameters[0i];
          let v_74 = vec2<f32>((-1.0f * v_73.x), (-1.0f * v_73.y));
          let v_75 = (v_73.z * 0.18000000715255737305f);
          let v_76 = ((dot(v_74, v_41) - v_73.w) + 1.10000002384185791016f);
          let v_77 = (v_75 * sin(v_76));
          let v_78 = (v_74 * (v_75 * cos(v_76)));
          let v_79 = WaterFsUniforms.waveParameters[3i];
          let v_80 = v_79.x;
          let v_81 = v_79.y;
          let v_82 = vec2<f32>(((-0.92718398571014404297f * v_80) - (0.37460699677467346191f * v_81)), ((0.37460699677467346191f * v_80) + (-0.92718398571014404297f * v_81)));
          let v_83 = (v_79.z * 0.28000000119209289551f);
          let v_84 = ((dot(v_82, v_41) - v_79.w) + 2.5f);
          let v_85 = (v_83 * sin(v_84));
          let v_86 = (v_82 * (v_83 * cos(v_84)));
          let v_87 = WaterFsUniforms.waveParameters[5i];
          let v_88 = v_87.x;
          let v_89 = v_87.y;
          let v_90 = vec2<f32>(((-0.90630799531936645508f * v_88) - (-0.42261800169944763184f * v_89)), ((-0.42261800169944763184f * v_88) + (-0.90630799531936645508f * v_89)));
          let v_91 = (v_87.z * 0.37999999523162841797f);
          let v_92 = ((dot(v_90, v_41) - v_87.w) + 4.0f);
          let v_93 = (v_91 * sin(v_92));
          let v_94 = (v_90 * (v_91 * cos(v_92)));
          let v_95 = WaterFsUniforms.waveParameters[7i];
          let v_96 = v_95.x;
          let v_97 = v_95.y;
          let v_98 = vec2<f32>(((-0.97029602527618408203f * v_96) - (0.24192200601100921631f * v_97)), ((0.24192200601100921631f * v_96) + (-0.97029602527618408203f * v_97)));
          let v_99 = (v_95.z * 0.55000001192092895508f);
          let v_100 = ((dot(v_98, v_41) - v_95.w) + 0.69999998807907104492f);
          let v_101 = (v_99 * sin(v_100));
          let v_102 = (v_98 * (v_99 * cos(v_100)));
          let v_103 = (((vec3<f32>(v_77, v_78.x, v_78.y) + vec3<f32>(v_85, v_86.x, v_86.y)) + vec3<f32>(v_93, v_94.x, v_94.y)) + vec3<f32>(v_101, v_102.x, v_102.y));
          let v_104 = v_103.yz;
          v_72 = vec3<f32>(v_55.x, ((v_60.xy + ((((v_104 + (v_56 * dot(v_104, v_39)))).xy * v_71) + (((v_59 * (v_65 * v_67)) + (v_56 * (v_62 * v_70))) * v_103.x)))).xy);
        } else {
          v_72 = vec3<f32>(v_55.x, v_60.xy);
        }
        v_6 = v_72;
        break;
      }
      var v_105 : vec3<f32>;
      {
        var v_106 : vec3<f32>;
        v_106 = vec3<f32>();
        var v_107 : i32;
        v_107 = 0i;
        loop {
          var v_108 : vec3<f32>;
          let v_109 = v_107;
          let v_110 = v_106;
          if ((v_109 < 3i)) {
            let v_111 = WaterFsUniforms.waveParameters[v_109];
            var v_112 : f32;
            if ((WaterFsUniforms.flagsA.z != 0i)) {
              v_112 = 1.0f;
            } else {
              v_112 = 1.0f;
            }
            let v_113 = v_112;
            let v_114 = v_111.xy;
            let v_115 = (v_114 * ((v_111.z * cos((dot(v_114, v_5) - v_111.w))) * v_113));
            v_108 = (v_110 + vec3<f32>(0.0f, v_115.x, v_115.y));
            continue;
          } else {
            v_105 = v_110;
            break;
          }

          continuing {
            v_106 = v_108;
            v_107 = (v_109 + 1i);
          }
        }
      }
      v_6 = v_105;
    }
  }
  let v_116 = v_6.yz;
  let v_117 = WaterFsUniforms.cameraPosition_crossingTime.w;
  var v_118 : vec3<f32>;
  switch(0u) {
    default: {
      let v_119 = (v_5 - WaterFsUniforms.wakeOffset_presScale_histGain.xy);
      let v_120 = (24.0f - v_119.x);
      let v_121 = (v_120 * 0.25f);
      let v_122 = (v_117 - v_121);
      let v_123 = WaterFsUniforms.detailPhase_wakeAmp_surfScale.z;
      var v_124 : bool;
      if (!((v_123 == 0.0f))) {
        v_124 = (v_121 <= 0.0f);
      } else {
        v_124 = true;
      }
      var v_125 : bool;
      if (!(v_124)) {
        v_125 = (v_121 >= 12.0f);
      } else {
        v_125 = true;
      }
      var v_126 : bool;
      if (!(v_125)) {
        v_126 = (v_122 <= 0.0f);
      } else {
        v_126 = true;
      }
      var v_127 : bool;
      if (!(v_126)) {
        v_127 = (v_122 >= 12.0f);
      } else {
        v_127 = true;
      }
      if (v_127) {
        v_118 = vec3<f32>();
        break;
      }
      let v_128 = (v_119.y + 8.0f);
      let v_129 = sqrt(((v_128 * v_128) + 0.25f));
      let v_130 = (v_129 - (2.40000009536743164062f * v_122));
      if ((abs(v_130) >= 5.0f)) {
        v_118 = vec3<f32>();
        break;
      }
      let v_131 = (1.0f - ((v_130 * v_130) * 0.03999999910593032837f));
      let v_132 = (1.04719758033752441406f * v_130);
      let v_133 = sin(v_132);
      let v_134 = (((v_133 * v_131) * v_131) * v_131);
      let v_135 = (v_131 * (v_131 * (((1.04719758033752441406f * cos(v_132)) * v_131) - (((v_133 * 6.0f) * v_130) * 0.03999999910593032837f))));
      let v_136 = sin((v_120 * 0.06544984877109527588f));
      let v_137 = sin((v_122 * 0.26179939508438110352f));
      let v_138 = (v_136 * v_136);
      let v_139 = (v_137 * v_137);
      let v_140 = (0.26179939508438110352f * sin((v_120 * 0.13089969754219055176f)));
      let v_141 = (v_138 * v_139);
      let v_142 = (v_141 * v_135);
      v_118 = (vec3<f32>((v_141 * v_134), (((((v_140 * v_139) - (v_138 * (0.26179939508438110352f * sin((v_122 * 0.52359879016876220703f))))) * v_134) + (v_142 * 2.40000009536743164062f)) * -0.25f), ((v_142 * v_128) / v_129)) * v_123);
    }
  }
  let v_143 = v_118;
  var v_144 : vec3<f32>;
  switch(0u) {
    default: {
      if ((WaterFsUniforms.flagsD.x != 0i)) {
        var v_145 : vec3<f32>;
        switch(0u) {
          default: {
            let v_146 = textureDimensions(objectWakeData, 0i);
            let v_147 = vec2<f32>(f32(v_146.x), f32(v_146.y));
            if ((WaterFsUniforms.flagsD.w != 0i)) {
              let v_148 = ((v_5 - WaterFsUniforms.stampRect.xy) * WaterFsUniforms.stampRect.z);
              let v_149 = v_148.x;
              let v_150 = WaterFsUniforms.stampRect.w;
              var v_151 : bool;
              if ((v_149 >= v_150)) {
                v_151 = (v_148.y >= v_150);
              } else {
                v_151 = false;
              }
              var v_152 : bool;
              if (v_151) {
                v_152 = (v_149 <= (1.0f - v_150));
              } else {
                v_152 = false;
              }
              var v_153 : bool;
              if (v_152) {
                v_153 = (v_148.y <= (1.0f - v_150));
              } else {
                v_153 = false;
              }
              if (v_153) {
                v_145 = textureSampleLevel(stampField, stampFieldSmp, v_148, 0.0f).xyz;
                break;
              }
              let v_154 = WaterFsUniforms.flagsE.x;
              var v_155 : vec3<f32>;
              {
                var v_156 : vec3<f32>;
                v_156 = vec3<f32>();
                var v_157 : i32;
                v_157 = 0i;
                loop {
                  var v_158 : vec3<f32>;
                  let v_159 = v_157;
                  let v_160 = v_156;
                  if ((v_159 < 256i)) {
                    if ((v_159 >= v_154)) {
                      v_155 = v_160;
                      break;
                    }
                    let v_161 = i32((textureSampleLevel(objectWakeData, objectWakeSmp, ((vec2<f32>(f32(v_159), 2.0f) + vec2<f32>(0.5f)) / v_147), 0.0f).x + 0.5f));
                    let v_162 = f32(v_161);
                    let v_163 = textureSampleLevel(objectWakeData, objectWakeSmp, ((vec2<f32>(v_162, 0.0f) + vec2<f32>(0.5f)) / v_147), 0.0f);
                    let v_164 = textureSampleLevel(objectWakeData, objectWakeSmp, ((vec2<f32>(v_162, 1.0f) + vec2<f32>(0.5f)) / v_147), 0.0f);
                    var v_165 : bool;
                    if ((v_161 >= WaterFsUniforms.flagsD.z)) {
                      v_165 = (WaterFsUniforms.objectLives_reflTexel.y > 0.0f);
                    } else {
                      v_165 = false;
                    }
                    var v_166 : f32;
                    if (v_165) {
                      v_166 = WaterFsUniforms.objectLives_reflTexel.y;
                    } else {
                      v_166 = WaterFsUniforms.objectLives_reflTexel.x;
                    }
                    let v_167 = v_166;
                    var v_168 : vec3<f32>;
                    switch(0u) {
                      default: {
                        let v_169 = (v_5 - v_163.xy);
                        let v_170 = v_163.zw;
                        let v_171 = dot(v_169, v_170);
                        let v_172 = v_164.x;
                        if ((abs(v_171) >= v_172)) {
                          v_168 = vec3<f32>();
                          break;
                        }
                        let v_173 = vec2<f32>(-(v_163.w), v_163.z);
                        let v_174 = dot(v_169, v_173);
                        let v_175 = sqrt(((v_174 * v_174) + 0.25f));
                        let v_176 = v_164.y;
                        let v_177 = v_164.w;
                        let v_178 = (v_176 - (v_171 * v_177));
                        let v_179 = ((v_175 - 0.89999997615814208984f) - (2.40000009536743164062f * v_178));
                        var v_180 : bool;
                        if (!((v_179 <= -7.0f))) {
                          v_180 = (v_179 >= 2.0f);
                        } else {
                          v_180 = true;
                        }
                        if (v_180) {
                          v_168 = vec3<f32>();
                          break;
                        }
                        let v_181 = (0.25f + (0.25f * step(0.0f, v_179)));
                        let v_182 = max(0.0f, (1.0f - (((v_179 * v_179) * v_181) * v_181)));
                        let v_183 = (v_179 + 4.5f);
                        let v_184 = max(0.0f, (1.0f - ((v_183 * v_183) * 0.15999999642372131348f)));
                        let v_185 = (((v_182 * v_182) * v_182) - (((0.28000000119209289551f * v_184) * v_184) * v_184));
                        let v_186 = clamp((v_178 * 1.53846156597137451172f), 0.0f, 1.0f);
                        let v_187 = (0.25f * v_167);
                        let v_188 = clamp(((v_178 - ((0.75f * v_167) - (v_172 * v_177))) / v_187), 0.0f, 1.0f);
                        let v_189 = ((v_186 * v_186) * (3.0f - (2.0f * v_186)));
                        let v_190 = (1.0f - ((v_188 * v_188) * (3.0f - (2.0f * v_188))));
                        let v_191 = smoothstep(0.0f, 0.30000001192092895508f, v_176);
                        let v_192 = ((v_191 * v_189) * v_190);
                        let v_193 = (1.57079637050628662109f * (v_171 / v_172));
                        let v_194 = cos(v_193);
                        let v_195 = (v_194 * v_194);
                        let v_196 = ((((v_170 * ((((-3.14159274101257324219f / v_172) * v_194) * sin(v_193)) * v_185)) + (((v_173 * (v_174 / v_175)) + (v_170 * (2.40000009536743164062f * v_177))) * (v_195 * ((((((-6.0f * v_179) * v_181) * v_181) * v_182) * v_182) + (((v_183 * 0.26879999041557312012f) * v_184) * v_184))))) * v_192) - (v_170 * (((v_177 * v_195) * v_185) * (v_191 * (((((6.0f * v_186) * (1.0f - v_186)) * 1.53846156597137451172f) * v_190) - ((((v_189 * 6.0f) * v_188) * (1.0f - v_188)) / v_187))))));
                        v_168 = (vec3<f32>(((v_192 * v_195) * v_185), v_196.x, v_196.y) * v_164.z);
                      }
                    }
                    v_158 = (v_160 + v_168);
                    continue;
                  } else {
                    v_155 = v_160;
                    break;
                  }

                  continuing {
                    v_156 = v_158;
                    v_157 = (v_159 + 1i);
                  }
                }
              }
              v_145 = v_155;
              break;
            }
            let v_197 = WaterFsUniforms.flagsD.y;
            var v_198 : vec3<f32>;
            {
              var v_199 : vec3<f32>;
              v_199 = vec3<f32>();
              var v_200 : i32;
              v_200 = 0i;
              loop {
                var v_201 : vec3<f32>;
                let v_202 = v_200;
                let v_203 = v_199;
                if ((v_202 < 256i)) {
                  if ((v_202 >= v_197)) {
                    v_198 = v_203;
                    break;
                  }
                  let v_204 = f32(v_202);
                  let v_205 = textureSampleLevel(objectWakeData, objectWakeSmp, ((vec2<f32>(v_204, 0.0f) + vec2<f32>(0.5f)) / v_147), 0.0f);
                  let v_206 = textureSampleLevel(objectWakeData, objectWakeSmp, ((vec2<f32>(v_204, 1.0f) + vec2<f32>(0.5f)) / v_147), 0.0f);
                  var v_207 : bool;
                  if ((v_202 >= WaterFsUniforms.flagsD.z)) {
                    v_207 = (WaterFsUniforms.objectLives_reflTexel.y > 0.0f);
                  } else {
                    v_207 = false;
                  }
                  var v_208 : f32;
                  if (v_207) {
                    v_208 = WaterFsUniforms.objectLives_reflTexel.y;
                  } else {
                    v_208 = WaterFsUniforms.objectLives_reflTexel.x;
                  }
                  let v_209 = v_208;
                  var v_210 : vec3<f32>;
                  switch(0u) {
                    default: {
                      let v_211 = (v_5 - v_205.xy);
                      let v_212 = v_205.zw;
                      let v_213 = dot(v_211, v_212);
                      let v_214 = v_206.x;
                      if ((abs(v_213) >= v_214)) {
                        v_210 = vec3<f32>();
                        break;
                      }
                      let v_215 = vec2<f32>(-(v_205.w), v_205.z);
                      let v_216 = dot(v_211, v_215);
                      let v_217 = sqrt(((v_216 * v_216) + 0.25f));
                      let v_218 = v_206.y;
                      let v_219 = v_206.w;
                      let v_220 = (v_218 - (v_213 * v_219));
                      let v_221 = ((v_217 - 0.89999997615814208984f) - (2.40000009536743164062f * v_220));
                      var v_222 : bool;
                      if (!((v_221 <= -7.0f))) {
                        v_222 = (v_221 >= 2.0f);
                      } else {
                        v_222 = true;
                      }
                      if (v_222) {
                        v_210 = vec3<f32>();
                        break;
                      }
                      let v_223 = (0.25f + (0.25f * step(0.0f, v_221)));
                      let v_224 = max(0.0f, (1.0f - (((v_221 * v_221) * v_223) * v_223)));
                      let v_225 = (v_221 + 4.5f);
                      let v_226 = max(0.0f, (1.0f - ((v_225 * v_225) * 0.15999999642372131348f)));
                      let v_227 = (((v_224 * v_224) * v_224) - (((0.28000000119209289551f * v_226) * v_226) * v_226));
                      let v_228 = clamp((v_220 * 1.53846156597137451172f), 0.0f, 1.0f);
                      let v_229 = (0.25f * v_209);
                      let v_230 = clamp(((v_220 - ((0.75f * v_209) - (v_214 * v_219))) / v_229), 0.0f, 1.0f);
                      let v_231 = ((v_228 * v_228) * (3.0f - (2.0f * v_228)));
                      let v_232 = (1.0f - ((v_230 * v_230) * (3.0f - (2.0f * v_230))));
                      let v_233 = smoothstep(0.0f, 0.30000001192092895508f, v_218);
                      let v_234 = ((v_233 * v_231) * v_232);
                      let v_235 = (1.57079637050628662109f * (v_213 / v_214));
                      let v_236 = cos(v_235);
                      let v_237 = (v_236 * v_236);
                      let v_238 = ((((v_212 * ((((-3.14159274101257324219f / v_214) * v_236) * sin(v_235)) * v_227)) + (((v_215 * (v_216 / v_217)) + (v_212 * (2.40000009536743164062f * v_219))) * (v_237 * ((((((-6.0f * v_221) * v_223) * v_223) * v_224) * v_224) + (((v_225 * 0.26879999041557312012f) * v_226) * v_226))))) * v_234) - (v_212 * (((v_219 * v_237) * v_227) * (v_233 * (((((6.0f * v_228) * (1.0f - v_228)) * 1.53846156597137451172f) * v_232) - ((((v_231 * 6.0f) * v_230) * (1.0f - v_230)) / v_229))))));
                      v_210 = (vec3<f32>(((v_234 * v_237) * v_227), v_238.x, v_238.y) * v_206.z);
                    }
                  }
                  v_201 = (v_203 + v_210);
                  continue;
                } else {
                  v_198 = v_203;
                  break;
                }

                continuing {
                  v_199 = v_201;
                  v_200 = (v_202 + 1i);
                }
              }
            }
            v_145 = v_198;
          }
        }
        v_144 = v_145;
        break;
      }
      let v_239 = min(WaterFsUniforms.flagsD.y, 64i);
      var v_240 : f32;
      var v_241 : f32;
      var v_242 : vec2<f32>;
      var v_243 : vec2<f32>;
      {
        var v_244 : f32;
        v_244 = 0.0f;
        var v_245 : vec2<f32>;
        v_245 = vec2<f32>();
        var v_246 : vec2<f32>;
        v_246 = vec2<f32>();
        var v_247 : f32;
        v_247 = 0.0f;
        var v_248 : i32;
        v_248 = 0i;
        loop {
          var v_249 : f32;
          var v_250 : vec2<f32>;
          var v_251 : vec2<f32>;
          var v_252 : f32;
          let v_253 = v_248;
          let v_254 = v_247;
          let v_255 = v_246;
          let v_256 = v_245;
          let v_257 = v_244;
          if ((v_253 < v_239)) {
            let v_258 = WaterFsLegacyWakes.playerWakeOrigins[v_253];
            let v_259 = WaterFsLegacyWakes.playerWakeParameters[v_253];
            let v_260 = (v_5 - v_258.xy);
            let v_261 = v_258.zw;
            let v_262 = vec2<f32>(-(v_258.w), v_258.z);
            let v_263 = dot(v_260, v_261);
            let v_264 = v_259.x;
            if ((abs(v_263) >= v_264)) {
              v_249 = v_257;
              v_250 = v_256;
              v_251 = v_255;
              v_252 = v_254;
              continue;
            }
            let v_265 = v_259.w;
            let v_266 = (v_259.y - (v_263 * v_265));
            var v_267 : bool;
            if (!((v_266 <= 0.40000000596046447754f))) {
              v_267 = (v_266 >= 20.0f);
            } else {
              v_267 = true;
            }
            if (v_267) {
              v_249 = v_257;
              v_250 = v_256;
              v_251 = v_255;
              v_252 = v_254;
              continue;
            }
            let v_268 = dot(v_260, v_262);
            let v_269 = sqrt(((v_268 * v_268) + 0.25f));
            let v_270 = ((v_269 - 0.89999997615814208984f) - (1.60000002384185791016f * v_266));
            if ((abs(v_270) >= 4.5f)) {
              v_249 = v_257;
              v_250 = v_256;
              v_251 = v_255;
              v_252 = v_254;
              continue;
            }
            let v_271 = (v_264 * v_264);
            let v_272 = (1.0f - ((v_263 * v_263) / v_271));
            let v_273 = (1.0f - ((v_270 * v_270) * 0.04938271641731262207f));
            let v_274 = ((v_272 * v_272) * v_272);
            let v_275 = ((v_273 * v_273) * v_273);
            let v_276 = (-(v_261) * v_265);
            let v_277 = ((v_262 * (v_268 / v_269)) - (v_276 * 1.60000002384185791016f));
            let v_278 = (v_274 * v_275);
            let v_279 = ((v_261 * (((((-6.0f * v_263) / v_271) * v_272) * v_272) * v_275)) + (v_277 * (v_274 * (((v_270 * -0.29629629850387573242f) * v_273) * v_273))));
            let v_280 = clamp((v_266 - 0.40000000596046447754f), 0.0f, 1.0f);
            let v_281 = clamp(((v_266 - 14.0f) * 0.16666667163372039795f), 0.0f, 1.0f);
            let v_282 = ((v_280 * v_280) * (3.0f - (2.0f * v_280)));
            let v_283 = (1.0f - ((v_281 * v_281) * (3.0f - (2.0f * v_281))));
            let v_284 = (v_282 * v_283);
            let v_285 = (1.04719758033752441406f * (v_270 - (1.39999997615814208984f * v_266)));
            let v_286 = sin(v_285);
            let v_287 = v_259.z;
            let v_288 = ((v_287 * v_284) * v_286);
            let v_289 = (v_255 + ((v_279 * v_288) + ((((v_276 * (((((6.0f * v_280) * (1.0f - v_280)) * v_283) - ((v_282 * v_281) * (1.0f - v_281))) * v_286)) + ((v_277 - (v_276 * 1.39999997615814208984f)) * (v_284 * (1.04719758033752441406f * cos(v_285))))) * v_287) * v_278)));
            v_249 = (v_257 + (v_278 * v_288));
            v_250 = (v_256 + v_279);
            v_251 = v_289;
            v_252 = (v_254 + v_278);
            continue;
          } else {
            v_240 = v_254;
            v_241 = v_257;
            v_242 = v_256;
            v_243 = v_255;
            break;
          }

          continuing {
            let v_290 = v_252;
            let v_291 = v_251;
            let v_292 = v_250;
            v_244 = v_249;
            v_245 = v_292;
            v_246 = v_291;
            v_247 = v_290;
            v_248 = (v_253 + 1i);
          }
        }
      }
      let v_293 = v_243;
      let v_294 = v_242;
      let v_295 = v_241;
      let v_296 = v_240;
      let v_297 = (1.0f + (v_296 * v_296));
      let v_298 = sqrt(v_297);
      let v_299 = (v_293 - (v_294 * ((v_295 * v_296) / v_297)));
      v_144 = (vec3<f32>(v_295, v_299.x, v_299.y) / vec3<f32>(v_298, v_298, v_298));
    }
  }
  let v_300 = (v_143 + v_144);
  var v_301 : vec4<f32>;
  switch(0u) {
    default: {
      let v_302 = WaterFsUniforms.vesselShape.x;
      var v_303 : bool;
      if (!((v_302 < 0.0f))) {
        v_303 = (WaterFsUniforms.vesselMotion.y <= 0.0f);
      } else {
        v_303 = true;
      }
      if (v_303) {
        v_301 = vec4<f32>();
        break;
      }
      let v_304 = WaterFsUniforms.vesselOrigin;
      let v_305 = (v_5 - v_304.xy);
      let v_306 = vec2<f32>(-(WaterFsUniforms.vesselOrigin.w), WaterFsUniforms.vesselOrigin.z);
      let v_307 = v_304.zw;
      let v_308 = dot(v_305, v_307);
      let v_309 = WaterFsUniforms.vesselMotion.x;
      let v_310 = (v_308 / v_309);
      let v_311 = (v_302 - v_310);
      var v_312 : bool;
      if (!((v_310 <= 0.0f))) {
        v_312 = (v_310 >= WaterFsUniforms.vesselMotion.z);
      } else {
        v_312 = true;
      }
      var v_313 : bool;
      if (!(v_312)) {
        v_313 = (v_311 <= 0.0f);
      } else {
        v_313 = true;
      }
      var v_314 : bool;
      if (!(v_313)) {
        v_314 = (v_311 >= WaterFsUniforms.vesselMotion.w);
      } else {
        v_314 = true;
      }
      if (v_314) {
        v_301 = vec4<f32>();
        break;
      }
      let v_315 = dot(v_305, v_306);
      let v_316 = sqrt(((v_315 * v_315) + 4.0f));
      let v_317 = WaterFsUniforms.vesselShape.z;
      let v_318 = (v_316 - (v_317 * v_311));
      let v_319 = abs(v_318);
      let v_320 = WaterFsUniforms.vesselShape.w;
      if ((v_319 >= v_320)) {
        v_301 = vec4<f32>();
        break;
      }
      let v_321 = WaterFsUniforms.vesselShape.y;
      let v_322 = (v_320 * v_320);
      let v_323 = (1.0f - ((v_318 * v_318) / v_322));
      let v_324 = ((6.28318548202514648438f / v_321) * v_318);
      let v_325 = cos(v_324);
      let v_326 = (((v_325 * v_323) * v_323) * v_323);
      let v_327 = (v_323 * (v_323 * ((((-6.28318548202514648438f / v_321) * sin(v_324)) * v_323) - (((v_325 * 6.0f) * v_318) / v_322))));
      let v_328 = WaterFsUniforms.vesselMotion.z;
      let v_329 = sin(((3.14159274101257324219f * v_310) / v_328));
      let v_330 = WaterFsUniforms.vesselMotion.w;
      let v_331 = sin(((3.14159274101257324219f * v_311) / v_330));
      let v_332 = (v_329 * v_329);
      let v_333 = (v_331 * v_331);
      let v_334 = ((3.14159274101257324219f / v_328) * sin(((6.28318548202514648438f * v_310) / v_328)));
      let v_335 = (v_332 * v_333);
      let v_336 = (v_335 * v_327);
      let v_337 = ((v_307 * (((((v_334 * v_333) - (v_332 * ((3.14159274101257324219f / v_330) * sin(((6.28318548202514648438f * v_311) / v_330))))) * v_326) + (v_336 * v_317)) / v_309)) + (v_306 * ((v_336 * v_315) / v_316)));
      v_301 = (vec4<f32>((v_335 * v_326), v_337.x, v_337.y, 0.0f) * WaterFsUniforms.vesselMotion.y);
    }
  }
  let v_338 = (v_300 + v_301.xyz);
  var v_339 : vec4<f32>;
  switch(0u) {
    default: {
      let v_340 = WaterFsUniforms.stormArea.z;
      var v_341 : bool;
      if (!((v_340 <= 0.0f))) {
        v_341 = (WaterFsUniforms.stormArea.w <= 0.0f);
      } else {
        v_341 = true;
      }
      if (v_341) {
        v_339 = vec4<f32>();
        break;
      }
      let v_342 = (v_5 - WaterFsUniforms.stormArea.xy);
      let v_343 = (v_340 * v_340);
      let v_344 = (dot(v_342, v_342) / v_343);
      if ((v_344 >= 1.0f)) {
        v_339 = vec4<f32>();
        break;
      }
      let v_345 = (1.0f - v_344);
      let v_346 = ((v_345 * v_345) * v_345);
      v_2 = array<vec2<f32>, 4u>(vec2<f32>(-0.27000001072883605957f, -0.31999999284744262695f), vec2<f32>(-0.37999999523162841797f, -0.25999999046325683594f), vec2<f32>(-0.15999999642372131348f, -0.30000001192092895508f), vec2<f32>(-0.46999999880790710449f, -0.18000000715255737305f));
      v_3 = array<f32, 4u>(0.80000001192092895508f, 0.40000000596046447754f, 0.21999999880790710449f, 0.11999999731779098511f);
      v_4 = array<f32, 4u>(0.0f, 1.10000002384185791016f, 2.70000004768371582031f, 4.19999980926513671875f);
      let v_347 = (dot(v_342, vec2<f32>(-0.01300000026822090149f, 0.01700000092387199402f)) - WaterFsUniforms.stormMotion.z);
      var v_348 : vec4<f32>;
      {
        var v_349 : vec4<f32>;
        v_349 = vec4<f32>();
        var v_350 : i32;
        v_350 = 0i;
        loop {
          let v_351 = v_350;
          let v_352 = v_349;
          if ((v_351 < 4i)) {
            continue;
          } else {
            v_348 = v_352;
            break;
          }

          continuing {
            let v_353 = &(v_4[v_351]);
            let v_354 = (v_347 + (*(v_353) * 0.73000001907348632812f));
            let v_355 = (0.85000002384185791016f * cos(v_354));
            let v_356 = &(v_2[v_351]);
            let v_357 = (((dot(v_342, *(v_356)) + (0.85000002384185791016f * sin(v_354))) + *(v_353)) - WaterFsUniforms.stormPhase[v_351]);
            let v_358 = (WaterFsUniforms.stormArea.w * v_3[v_351]);
            let v_359 = ((2.0f * v_357) + 0.40000000596046447754f);
            let v_360 = (v_358 * (sin(v_357) + (0.11999999731779098511f * sin(v_359))));
            let v_361 = (v_358 * (cos(v_357) + (0.23999999463558197021f * cos(v_359))));
            let v_362 = ((((v_342 * ((-6.0f * v_345) * v_345)) / vec2<f32>(v_343, v_343)) * v_360) + ((*(v_356) + (vec2<f32>(-0.01300000026822090149f, 0.01700000092387199402f) * v_355)) * (v_346 * v_361)));
            v_349 = (v_352 + vec4<f32>((v_346 * v_360), v_362.x, v_362.y, 0.0f));
            v_350 = (v_351 + 1i);
          }
        }
      }
      v_339 = v_348;
    }
  }
  let v_363 = (v_338 + v_339.xyz);
  var v_364 : vec4<f32>;
  {
    var v_365 : vec4<f32>;
    v_365 = vec4<f32>();
    var v_366 : i32;
    v_366 = 0i;
    loop {
      var v_367 : vec4<f32>;
      let v_368 = v_366;
      let v_369 = v_365;
      if ((v_368 < 4i)) {
        let v_370 = WaterFsUniforms.radialOrigin[v_368];
        let v_371 = v_370.w;
        if ((v_371 <= 0.0f)) {
          v_367 = v_369;
          continue;
        }
        let v_372 = (v_5 - v_370.xy);
        let v_373 = length(v_372);
        let v_374 = v_370.z;
        let v_375 = (v_373 - v_374);
        let v_376 = (v_375 * 0.5f);
        if ((abs(v_376) >= 1.0f)) {
          v_367 = v_369;
          continue;
        }
        let v_377 = (1.0f - (0.25f * (v_375 * v_375)));
        let v_378 = (1.0f - (v_374 / WaterFsUniforms.radialMotion[v_368].y));
        var v_379 : vec2<f32>;
        if ((v_373 > 0.00000999999974737875f)) {
          v_379 = ((v_372 * (((((-2.0f * v_371) * v_378) * v_378) * v_376) * v_377)) / vec2<f32>(v_373, v_373));
        } else {
          v_379 = vec2<f32>();
        }
        let v_380 = v_379;
        v_367 = (v_369 + vec4<f32>(((((v_371 * v_378) * v_378) * v_377) * v_377), v_380.x, v_380.y, 0.0f));
        continue;
      } else {
        v_364 = v_369;
        break;
      }

      continuing {
        v_365 = v_367;
        v_366 = (v_368 + 1i);
      }
    }
  }
  let v_381 = (v_363 + v_364.xyz);
  var v_382 : vec3<f32>;
  switch(0u) {
    default: {
      let v_383 = WaterFsUniforms.coastRect.z;
      if ((v_383 <= 0.0f)) {
        v_382 = vec3<f32>(1.0f, 0.0f, 0.0f);
        break;
      }
      var v_384 : vec2<f32>;
      var v_385 : vec2<f32>;
      var v_386 : vec2<f32>;
      if ((v_383 > 0.0f)) {
        let v_387 = clamp(((v_5 - WaterFsUniforms.coastRect.xy) * v_383), vec2<f32>(), vec2<f32>(46.99900054931640625f));
        let v_388 = vec2<u32>(v_387);
        let v_389 = fract(v_387);
        let v_390 = ((v_388.y * 48u) + v_388.x);
        let v_391 = (vec2<f32>(0.0f, f32((((WaterFsUniforms.coastNodes[(v_390 / 8u)][((v_390 / 2u) % 4u)] >> ((16u * (v_390 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
        let v_392 = (v_388 + vec2<u32>(1u, 0u));
        let v_393 = ((v_392.y * 48u) + v_392.x);
        let v_394 = (vec2<f32>(0.0f, f32((((WaterFsUniforms.coastNodes[(v_393 / 8u)][((v_393 / 2u) % 4u)] >> ((16u * (v_393 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
        let v_395 = (v_388 + vec2<u32>(0u, 1u));
        let v_396 = ((v_395.y * 48u) + v_395.x);
        let v_397 = (vec2<f32>(0.0f, f32((((WaterFsUniforms.coastNodes[(v_396 / 8u)][((v_396 / 2u) % 4u)] >> ((16u * (v_396 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
        let v_398 = (v_388 + vec2<u32>(1u));
        let v_399 = ((v_398.y * 48u) + v_398.x);
        let v_400 = (vec2<f32>(0.0f, f32((((WaterFsUniforms.coastNodes[(v_399 / 8u)][((v_399 / 2u) % 4u)] >> ((16u * (v_399 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
        let v_401 = v_389.x;
        let v_402 = vec2<f32>(v_401, v_401);
        let v_403 = v_389.y;
        let v_404 = vec2<f32>(v_403, v_403);
        let v_405 = mix(mix(v_391, v_394, v_402), mix(v_397, v_400, v_402), v_404);
        let v_406 = (mix((v_394 - v_391), (v_400 - v_397), v_404) * v_383);
        v_384 = (mix((v_397 - v_391), (v_400 - v_394), v_402) * v_383);
        v_385 = v_406;
        v_386 = v_405;
      } else {
        v_384 = vec2<f32>();
        v_385 = vec2<f32>();
        v_386 = vec2<f32>(1.0f, 0.0f);
      }
      let v_407 = v_386;
      let v_408 = v_385;
      let v_409 = v_384;
      let v_410 = clamp((4.0f * (1.0f - (v_407.y * 0.20000000298023223877f))), 0.0f, 1.0f);
      var v_411 : bool;
      if ((v_410 > 0.0f)) {
        v_411 = (v_410 < 1.0f);
      } else {
        v_411 = false;
      }
      var v_412 : f32;
      if (v_411) {
        v_412 = ((-4.80000019073486328125f * v_410) * (1.0f - v_410));
      } else {
        v_412 = 0.0f;
      }
      let v_413 = v_412;
      v_382 = vec3<f32>(((v_410 * v_410) * (3.0f - (2.0f * v_410))), (v_413 * v_408.y), (v_413 * v_409.y));
    }
  }
  let v_414 = v_382;
  let v_415 = (v_116 + ((v_381.yz * v_414.x) + (v_414.yz * v_381.x)));
  v = vec4<f32>(v_1.y, v_415.x, v_415.y, 1.0f);
}

@fragment
fn main(@location(2u) v_416 : vec3<f32>) -> @location(0u) vec4<f32> {
  main_inner(v_416);
  return v;
}
