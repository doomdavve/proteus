diagnostic(off, derivative_uniformity);

@group(0u) @binding(0u) var objectWakeData : texture_2d<f32>;

@group(0u) @binding(1u) var objectWakeSmp : sampler;

@group(0u) @binding(2u) var stampField : texture_2d<f32>;

@group(0u) @binding(3u) var stampFieldSmp : sampler;

struct S {
  viewProjection : mat4x4<f32>,
  matModel : mat4x4<f32>,
  matNormal : mat4x4<f32>,
  waveFlags : vec4<i32>,
  objectFlags : vec4<i32>,
  wakeParams : vec4<f32>,
  objectLives : vec4<f32>,
  stampRect : vec4<f32>,
  wavePatch : vec4<f32>,
  waveParameters : array<vec4<f32>, 10u>,
  radialOrigin : array<vec4<f32>, 4u>,
  radialMotion : array<vec4<f32>, 4u>,
  stormArea : vec4<f32>,
  stormPhase : vec4<f32>,
  stormMotion : vec4<f32>,
  vesselOrigin : vec4<f32>,
  vesselMotion : vec4<f32>,
  vesselShape : vec4<f32>,
  coastRect : vec4<f32>,
  coastNodes : array<vec4<u32>, 288u>,
}

@group(1u) @binding(0u) var<uniform> WaterVsUniforms : S;

struct S_1 {
  playerWakeOrigins : array<vec4<f32>, 64u>,
  playerWakeParameters : array<vec4<f32>, 64u>,
}

@group(1u) @binding(1u) var<uniform> WaterVsLegacyWakes : S_1;

var<private> v : vec4<f32>;

var<private> v_1 : vec2<f32>;

var<private> v_2 : vec4<f32>;

var<private> v_3 : vec3<f32>;

var<private> v_4 : vec3<f32>;

fn main_inner(v_5 : vec3<f32>, v_6 : vec4<f32>, v_7 : vec2<f32>, v_8 : vec4<f32>) {
  var v_9 : array<vec2<f32>, 4u>;
  var v_10 : array<f32, 4u>;
  var v_11 : array<f32, 4u>;
  let v_12 = WaterVsUniforms.waveFlags.x;
  let v_13 = WaterVsUniforms.waveFlags.y;
  let v_14 = (v_12 != 0i);
  var v_15 : bool;
  if (v_14) {
    v_15 = (v_13 != 1i);
  } else {
    v_15 = false;
  }
  var v_16 : vec3<f32>;
  if (v_15) {
    var v_17 : vec3<f32>;
    if ((v_12 == 2i)) {
      let v_18 = v_5.xz;
      let v_19 = WaterVsUniforms.coastRect.z;
      var v_20 : vec2<f32>;
      if ((v_19 > 0.0f)) {
        let v_21 = clamp(((v_18 - WaterVsUniforms.coastRect.xy) * v_19), vec2<f32>(), vec2<f32>(46.99900054931640625f));
        let v_22 = vec2<u32>(v_21);
        let v_23 = fract(v_21);
        let v_24 = ((v_22.y * 48u) + v_22.x);
        let v_25 = (WaterVsUniforms.coastNodes[(v_24 / 8u)][((v_24 / 2u) % 4u)] >> ((16u * (v_24 % 2u)) & 31u));
        let v_26 = (v_22 + vec2<u32>(1u, 0u));
        let v_27 = ((v_26.y * 48u) + v_26.x);
        let v_28 = (WaterVsUniforms.coastNodes[(v_27 / 8u)][((v_27 / 2u) % 4u)] >> ((16u * (v_27 % 2u)) & 31u));
        let v_29 = (v_22 + vec2<u32>(0u, 1u));
        let v_30 = ((v_29.y * 48u) + v_29.x);
        let v_31 = (WaterVsUniforms.coastNodes[(v_30 / 8u)][((v_30 / 2u) % 4u)] >> ((16u * (v_30 % 2u)) & 31u));
        let v_32 = (v_22 + vec2<u32>(1u));
        let v_33 = ((v_32.y * 48u) + v_32.x);
        let v_34 = (WaterVsUniforms.coastNodes[(v_33 / 8u)][((v_33 / 2u) % 4u)] >> ((16u * (v_33 % 2u)) & 31u));
        let v_35 = v_23.x;
        let v_36 = vec2<f32>(v_35, v_35);
        let v_37 = v_23.y;
        v_20 = mix(mix((vec2<f32>(f32((v_25 & 255u)), f32(((v_25 >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f)), (vec2<f32>(f32((v_28 & 255u)), f32(((v_28 >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f)), v_36), mix((vec2<f32>(f32((v_31 & 255u)), f32(((v_31 >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f)), (vec2<f32>(f32((v_34 & 255u)), f32(((v_34 >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f)), v_36), vec2<f32>(v_37, v_37));
      } else {
        v_20 = vec2<f32>(1.0f, 0.0f);
      }
      let v_38 = v_20;
      let v_39 = WaterVsUniforms.coastRect.w;
      let v_40 = v_38.y;
      let v_41 = (v_18 + (vec2<f32>(cos(v_39), sin(v_39)) * v_40));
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
            let v_48 = WaterVsUniforms.waveParameters[v_46];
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
      let v_55 = v_38.x;
      let v_56 = (v_42.x * v_55);
      var v_57 : vec3<f32> = vec3<f32>();
      v_57.x = v_56;
      let v_58 = v_57;
      let v_59 = clamp(((v_55 - 0.20000000298023223877f) * 2.08333325386047363281f), 0.0f, 1.0f);
      let v_60 = clamp((v_40 * 0.40000000596046447754f), 0.0f, 1.0f);
      let v_61 = (((v_59 * v_59) * (3.0f - (2.0f * v_59))) * ((v_60 * v_60) * (3.0f - (2.0f * v_60))));
      var v_62 : vec3<f32>;
      if ((v_61 > 0.0f)) {
        let v_63 = WaterVsUniforms.waveParameters[0i];
        let v_64 = vec2<f32>((-1.0f * v_63.x), (-1.0f * v_63.y));
        let v_65 = (v_63.z * 0.18000000715255737305f);
        let v_66 = ((dot(v_64, v_41) - v_63.w) + 1.10000002384185791016f);
        let v_67 = (v_65 * sin(v_66));
        let v_68 = (v_64 * (v_65 * cos(v_66)));
        let v_69 = WaterVsUniforms.waveParameters[3i];
        let v_70 = v_69.x;
        let v_71 = v_69.y;
        let v_72 = vec2<f32>(((-0.92718398571014404297f * v_70) - (0.37460699677467346191f * v_71)), ((0.37460699677467346191f * v_70) + (-0.92718398571014404297f * v_71)));
        let v_73 = (v_69.z * 0.28000000119209289551f);
        let v_74 = ((dot(v_72, v_41) - v_69.w) + 2.5f);
        let v_75 = (v_73 * sin(v_74));
        let v_76 = (v_72 * (v_73 * cos(v_74)));
        let v_77 = WaterVsUniforms.waveParameters[5i];
        let v_78 = v_77.x;
        let v_79 = v_77.y;
        let v_80 = vec2<f32>(((-0.90630799531936645508f * v_78) - (-0.42261800169944763184f * v_79)), ((-0.42261800169944763184f * v_78) + (-0.90630799531936645508f * v_79)));
        let v_81 = (v_77.z * 0.37999999523162841797f);
        let v_82 = ((dot(v_80, v_41) - v_77.w) + 4.0f);
        let v_83 = (v_81 * sin(v_82));
        let v_84 = (v_80 * (v_81 * cos(v_82)));
        let v_85 = WaterVsUniforms.waveParameters[7i];
        let v_86 = v_85.x;
        let v_87 = v_85.y;
        let v_88 = vec2<f32>(((-0.97029602527618408203f * v_86) - (0.24192200601100921631f * v_87)), ((0.24192200601100921631f * v_86) + (-0.97029602527618408203f * v_87)));
        let v_89 = (v_85.z * 0.55000001192092895508f);
        let v_90 = ((dot(v_88, v_41) - v_85.w) + 0.69999998807907104492f);
        let v_91 = (v_89 * sin(v_90));
        let v_92 = (v_88 * (v_89 * cos(v_90)));
        var v_93 : vec3<f32> = vec3<f32>();
        v_93.x = (v_56 + (v_61 * ((((vec3<f32>(v_67, v_68.x, v_68.y) + vec3<f32>(v_75, v_76.x, v_76.y)) + vec3<f32>(v_83, v_84.x, v_84.y)) + vec3<f32>(v_91, v_92.x, v_92.y))).x));
        v_62 = vec3<f32>(v_93.x, vec2<f32>());
      } else {
        v_62 = v_58;
      }
      var v_94 : vec3<f32> = v_5;
      v_94.y = v_62.x;
      v_17 = v_94;
    } else {
      var v_95 : vec3<f32> = v_5;
      v_95.y = 0.0f;
      let v_96 = v_95;
      var v_97 : vec3<f32>;
      {
        var v_98 : vec3<f32>;
        v_98 = v_96;
        var v_99 : i32;
        v_99 = 0i;
        loop {
          let v_100 = v_99;
          let v_101 = v_98;
          if ((v_100 < 3i)) {
            continue;
          } else {
            v_97 = v_101;
            break;
          }

          continuing {
            let v_102 = WaterVsUniforms.waveParameters[v_100];
            var v_103 : vec3<f32> = v_101;
            v_103.y = (v_101.y + (v_102.z * sin((dot(v_102.xy, v_101.xz) - v_102.w))));
            v_98 = v_103;
            v_99 = (v_100 + 1i);
          }
        }
      }
      v_17 = v_97;
    }
    let v_104 = v_17;
    let v_105 = v_104.xz;
    let v_106 = WaterVsUniforms.wakeParams.y;
    var v_107 : vec3<f32>;
    switch(0u) {
      default: {
        let v_108 = (v_105 - WaterVsUniforms.wakeParams.zw);
        let v_109 = (24.0f - v_108.x);
        let v_110 = (v_109 * 0.25f);
        let v_111 = (v_106 - v_110);
        let v_112 = WaterVsUniforms.wakeParams.x;
        var v_113 : bool;
        if (!((v_112 == 0.0f))) {
          v_113 = (v_110 <= 0.0f);
        } else {
          v_113 = true;
        }
        var v_114 : bool;
        if (!(v_113)) {
          v_114 = (v_110 >= 12.0f);
        } else {
          v_114 = true;
        }
        var v_115 : bool;
        if (!(v_114)) {
          v_115 = (v_111 <= 0.0f);
        } else {
          v_115 = true;
        }
        var v_116 : bool;
        if (!(v_115)) {
          v_116 = (v_111 >= 12.0f);
        } else {
          v_116 = true;
        }
        if (v_116) {
          v_107 = vec3<f32>();
          break;
        }
        let v_117 = (v_108.y + 8.0f);
        let v_118 = (sqrt(((v_117 * v_117) + 0.25f)) - (2.40000009536743164062f * v_111));
        if ((abs(v_118) >= 5.0f)) {
          v_107 = vec3<f32>();
          break;
        }
        let v_119 = (1.0f - ((v_118 * v_118) * 0.03999999910593032837f));
        let v_120 = (((sin((1.04719758033752441406f * v_118)) * v_119) * v_119) * v_119);
        let v_121 = sin((v_109 * 0.06544984877109527588f));
        let v_122 = sin((v_111 * 0.26179939508438110352f));
        v_107 = (vec3<f32>((((v_121 * v_121) * (v_122 * v_122)) * v_120), 0.0f, 0.0f) * v_112);
      }
    }
    let v_123 = v_107.x;
    var v_124 : vec3<f32>;
    switch(0u) {
      default: {
        if ((WaterVsUniforms.waveFlags.w != 0i)) {
          var v_125 : vec3<f32>;
          switch(0u) {
            default: {
              if ((WaterVsUniforms.objectFlags.y != 0i)) {
                let v_126 = ((v_105 - WaterVsUniforms.stampRect.xy) * WaterVsUniforms.stampRect.z);
                let v_127 = WaterVsUniforms.stampRect.w;
                var v_128 : bool;
                if (all((v_126 >= vec2<f32>(v_127, v_127)))) {
                  let v_129 = (1.0f - v_127);
                  v_128 = all((v_126 <= vec2<f32>(v_129, v_129)));
                } else {
                  v_128 = false;
                }
                if (v_128) {
                  v_125 = textureSampleLevel(stampField, stampFieldSmp, v_126, 0.0f).xyz;
                  break;
                }
              }
              let v_130 = textureDimensions(objectWakeData, 0i);
              let v_131 = vec2<f32>(f32(v_130.x), f32(v_130.y));
              let v_132 = WaterVsUniforms.waveFlags.z;
              var v_133 : vec3<f32>;
              {
                var v_134 : vec3<f32>;
                v_134 = vec3<f32>();
                var v_135 : i32;
                v_135 = 0i;
                loop {
                  var v_136 : vec3<f32>;
                  let v_137 = v_135;
                  let v_138 = v_134;
                  if ((v_137 < 256i)) {
                    if ((v_137 >= v_132)) {
                      v_133 = v_138;
                      break;
                    }
                    let v_139 = f32(v_137);
                    let v_140 = textureSampleLevel(objectWakeData, objectWakeSmp, ((vec2<f32>(v_139, 0.0f) + vec2<f32>(0.5f)) / v_131), 0.0f);
                    let v_141 = textureSampleLevel(objectWakeData, objectWakeSmp, ((vec2<f32>(v_139, 1.0f) + vec2<f32>(0.5f)) / v_131), 0.0f);
                    var v_142 : bool;
                    if ((v_137 >= WaterVsUniforms.objectFlags.x)) {
                      v_142 = (WaterVsUniforms.objectLives.y > 0.0f);
                    } else {
                      v_142 = false;
                    }
                    var v_143 : f32;
                    if (v_142) {
                      v_143 = WaterVsUniforms.objectLives.y;
                    } else {
                      v_143 = WaterVsUniforms.objectLives.x;
                    }
                    let v_144 = v_143;
                    var v_145 : vec3<f32>;
                    switch(0u) {
                      default: {
                        let v_146 = (v_105 - v_140.xy);
                        let v_147 = dot(v_146, v_140.zw);
                        let v_148 = v_141.x;
                        if ((abs(v_147) >= v_148)) {
                          v_145 = vec3<f32>();
                          break;
                        }
                        let v_149 = dot(v_146, vec2<f32>(-(v_140.w), v_140.z));
                        let v_150 = v_141.y;
                        let v_151 = v_141.w;
                        let v_152 = (v_150 - (v_147 * v_151));
                        let v_153 = ((sqrt(((v_149 * v_149) + 0.25f)) - 0.89999997615814208984f) - (2.40000009536743164062f * v_152));
                        var v_154 : bool;
                        if (!((v_153 <= -7.0f))) {
                          v_154 = (v_153 >= 2.0f);
                        } else {
                          v_154 = true;
                        }
                        if (v_154) {
                          v_145 = vec3<f32>();
                          break;
                        }
                        let v_155 = (0.25f + (0.25f * step(0.0f, v_153)));
                        let v_156 = max(0.0f, (1.0f - (((v_153 * v_153) * v_155) * v_155)));
                        let v_157 = (v_153 + 4.5f);
                        let v_158 = max(0.0f, (1.0f - ((v_157 * v_157) * 0.15999999642372131348f)));
                        let v_159 = clamp((v_152 * 1.53846156597137451172f), 0.0f, 1.0f);
                        let v_160 = clamp(((v_152 - ((0.75f * v_144) - (v_148 * v_151))) / (0.25f * v_144)), 0.0f, 1.0f);
                        let v_161 = ((smoothstep(0.0f, 0.30000001192092895508f, v_150) * ((v_159 * v_159) * (3.0f - (2.0f * v_159)))) * (1.0f - ((v_160 * v_160) * (3.0f - (2.0f * v_160)))));
                        let v_162 = cos((1.57079637050628662109f * (v_147 / v_148)));
                        v_145 = (vec3<f32>(((v_161 * (v_162 * v_162)) * (((v_156 * v_156) * v_156) - (((0.28000000119209289551f * v_158) * v_158) * v_158))), 0.0f, 0.0f) * v_141.z);
                      }
                    }
                    v_136 = (v_138 + v_145);
                    continue;
                  } else {
                    v_133 = v_138;
                    break;
                  }

                  continuing {
                    v_134 = v_136;
                    v_135 = (v_137 + 1i);
                  }
                }
              }
              v_125 = v_133;
            }
          }
          v_124 = v_125;
          break;
        }
        let v_163 = min(WaterVsUniforms.waveFlags.z, 64i);
        var v_164 : f32;
        var v_165 : f32;
        {
          var v_166 : f32;
          v_166 = 0.0f;
          var v_167 : f32;
          v_167 = 0.0f;
          var v_168 : i32;
          v_168 = 0i;
          loop {
            var v_169 : f32;
            var v_170 : f32;
            let v_171 = v_168;
            let v_172 = v_167;
            let v_173 = v_166;
            if ((v_171 < v_163)) {
              let v_174 = WaterVsLegacyWakes.playerWakeOrigins[v_171];
              let v_175 = WaterVsLegacyWakes.playerWakeParameters[v_171];
              let v_176 = (v_105 - v_174.xy);
              let v_177 = dot(v_176, v_174.zw);
              let v_178 = v_175.x;
              if ((abs(v_177) >= v_178)) {
                v_169 = v_173;
                v_170 = v_172;
                continue;
              }
              let v_179 = (v_175.y - (v_177 * v_175.w));
              var v_180 : bool;
              if (!((v_179 <= 0.40000000596046447754f))) {
                v_180 = (v_179 >= 20.0f);
              } else {
                v_180 = true;
              }
              if (v_180) {
                v_169 = v_173;
                v_170 = v_172;
                continue;
              }
              let v_181 = dot(v_176, vec2<f32>(-(v_174.w), v_174.z));
              let v_182 = ((sqrt(((v_181 * v_181) + 0.25f)) - 0.89999997615814208984f) - (1.60000002384185791016f * v_179));
              if ((abs(v_182) >= 4.5f)) {
                v_169 = v_173;
                v_170 = v_172;
                continue;
              }
              let v_183 = (1.0f - ((v_177 * v_177) / (v_178 * v_178)));
              let v_184 = (1.0f - ((v_182 * v_182) * 0.04938271641731262207f));
              let v_185 = (((v_183 * v_183) * v_183) * ((v_184 * v_184) * v_184));
              let v_186 = clamp((v_179 - 0.40000000596046447754f), 0.0f, 1.0f);
              let v_187 = clamp(((v_179 - 14.0f) * 0.16666667163372039795f), 0.0f, 1.0f);
              v_169 = (v_173 + (v_185 * ((v_175.z * (((v_186 * v_186) * (3.0f - (2.0f * v_186))) * (1.0f - ((v_187 * v_187) * (3.0f - (2.0f * v_187)))))) * sin((1.04719758033752441406f * (v_182 - (1.39999997615814208984f * v_179)))))));
              v_170 = (v_172 + v_185);
              continue;
            } else {
              v_164 = v_172;
              v_165 = v_173;
              break;
            }

            continuing {
              let v_188 = v_170;
              v_166 = v_169;
              v_167 = v_188;
              v_168 = (v_171 + 1i);
            }
          }
        }
        let v_189 = v_165;
        let v_190 = v_164;
        let v_191 = sqrt((1.0f + (v_190 * v_190)));
        v_124 = (vec3<f32>(v_189, 0.0f, 0.0f) / vec3<f32>(v_191, v_191, v_191));
      }
    }
    let v_192 = (v_123 + v_124.x);
    var v_193 : vec4<f32>;
    switch(0u) {
      default: {
        let v_194 = WaterVsUniforms.vesselShape.x;
        var v_195 : bool;
        if (!((v_194 < 0.0f))) {
          v_195 = (WaterVsUniforms.vesselMotion.y <= 0.0f);
        } else {
          v_195 = true;
        }
        if (v_195) {
          v_193 = vec4<f32>();
          break;
        }
        let v_196 = WaterVsUniforms.vesselOrigin;
        let v_197 = (v_105 - v_196.xy);
        let v_198 = vec2<f32>(-(WaterVsUniforms.vesselOrigin.w), WaterVsUniforms.vesselOrigin.z);
        let v_199 = (dot(v_197, v_196.zw) / WaterVsUniforms.vesselMotion.x);
        let v_200 = (v_194 - v_199);
        var v_201 : bool;
        if (!((v_199 <= 0.0f))) {
          v_201 = (v_199 >= WaterVsUniforms.vesselMotion.z);
        } else {
          v_201 = true;
        }
        var v_202 : bool;
        if (!(v_201)) {
          v_202 = (v_200 <= 0.0f);
        } else {
          v_202 = true;
        }
        var v_203 : bool;
        if (!(v_202)) {
          v_203 = (v_200 >= WaterVsUniforms.vesselMotion.w);
        } else {
          v_203 = true;
        }
        if (v_203) {
          v_193 = vec4<f32>();
          break;
        }
        let v_204 = dot(v_197, v_198);
        let v_205 = (sqrt(((v_204 * v_204) + 4.0f)) - (WaterVsUniforms.vesselShape.z * v_200));
        let v_206 = abs(v_205);
        let v_207 = WaterVsUniforms.vesselShape.w;
        if ((v_206 >= v_207)) {
          v_193 = vec4<f32>();
          break;
        }
        let v_208 = (1.0f - ((v_205 * v_205) / (v_207 * v_207)));
        let v_209 = (((cos(((6.28318548202514648438f / WaterVsUniforms.vesselShape.y) * v_205)) * v_208) * v_208) * v_208);
        let v_210 = sin(((3.14159274101257324219f * v_199) / WaterVsUniforms.vesselMotion.z));
        let v_211 = sin(((3.14159274101257324219f * v_200) / WaterVsUniforms.vesselMotion.w));
        v_193 = (vec4<f32>((((v_210 * v_210) * (v_211 * v_211)) * v_209), 0.0f, 0.0f, 0.0f) * WaterVsUniforms.vesselMotion.y);
      }
    }
    let v_212 = (v_192 + v_193.x);
    var v_213 : vec4<f32>;
    switch(0u) {
      default: {
        let v_214 = WaterVsUniforms.stormArea.z;
        var v_215 : bool;
        if (!((v_214 <= 0.0f))) {
          v_215 = (WaterVsUniforms.stormArea.w <= 0.0f);
        } else {
          v_215 = true;
        }
        if (v_215) {
          v_213 = vec4<f32>();
          break;
        }
        let v_216 = (v_105 - WaterVsUniforms.stormArea.xy);
        let v_217 = (dot(v_216, v_216) / (v_214 * v_214));
        if ((v_217 >= 1.0f)) {
          v_213 = vec4<f32>();
          break;
        }
        let v_218 = (1.0f - v_217);
        v_9 = array<vec2<f32>, 4u>(vec2<f32>(-0.27000001072883605957f, -0.31999999284744262695f), vec2<f32>(-0.37999999523162841797f, -0.25999999046325683594f), vec2<f32>(-0.15999999642372131348f, -0.30000001192092895508f), vec2<f32>(-0.46999999880790710449f, -0.18000000715255737305f));
        v_10 = array<f32, 4u>(0.80000001192092895508f, 0.40000000596046447754f, 0.21999999880790710449f, 0.11999999731779098511f);
        v_11 = array<f32, 4u>(0.0f, 1.10000002384185791016f, 2.70000004768371582031f, 4.19999980926513671875f);
        let v_219 = (dot(v_216, vec2<f32>(-0.01300000026822090149f, 0.01700000092387199402f)) - WaterVsUniforms.stormMotion.z);
        var v_220 : vec4<f32>;
        {
          var v_221 : vec4<f32>;
          v_221 = vec4<f32>();
          var v_222 : i32;
          v_222 = 0i;
          loop {
            let v_223 = v_222;
            let v_224 = v_221;
            if ((v_223 < 4i)) {
              continue;
            } else {
              v_220 = v_224;
              break;
            }

            continuing {
              let v_225 = &(v_11[v_223]);
              let v_226 = (v_219 + (*(v_225) * 0.73000001907348632812f));
              let v_227 = (((dot(v_216, v_9[v_223]) + (0.85000002384185791016f * sin(v_226))) + *(v_225)) - WaterVsUniforms.stormPhase[v_223]);
              v_221 = (v_224 + vec4<f32>((((v_218 * v_218) * v_218) * ((WaterVsUniforms.stormArea.w * v_10[v_223]) * (sin(v_227) + (0.11999999731779098511f * sin(((2.0f * v_227) + 0.40000000596046447754f)))))), 0.0f, 0.0f, 0.0f));
              v_222 = (v_223 + 1i);
            }
          }
        }
        v_213 = v_220;
      }
    }
    let v_228 = (v_212 + v_213.x);
    var v_229 : vec4<f32>;
    {
      var v_230 : vec4<f32>;
      v_230 = vec4<f32>();
      var v_231 : i32;
      v_231 = 0i;
      loop {
        var v_232 : vec4<f32>;
        let v_233 = v_231;
        let v_234 = v_230;
        if ((v_233 < 4i)) {
          let v_235 = WaterVsUniforms.radialOrigin[v_233];
          let v_236 = v_235.w;
          if ((v_236 <= 0.0f)) {
            v_232 = v_234;
            continue;
          }
          let v_237 = v_235.z;
          let v_238 = (length((v_105 - v_235.xy)) - v_237);
          if ((abs((v_238 * 0.5f)) >= 1.0f)) {
            v_232 = v_234;
            continue;
          }
          let v_239 = (1.0f - (0.25f * (v_238 * v_238)));
          let v_240 = (1.0f - (v_237 / WaterVsUniforms.radialMotion[v_233].y));
          v_232 = (v_234 + vec4<f32>(((((v_236 * v_240) * v_240) * v_239) * v_239), 0.0f, 0.0f, 0.0f));
          continue;
        } else {
          v_229 = v_234;
          break;
        }

        continuing {
          v_230 = v_232;
          v_231 = (v_233 + 1i);
        }
      }
    }
    let v_241 = (v_228 + v_229.x);
    var v_242 : vec3<f32>;
    if ((v_241 != 0.0f)) {
      var v_243 : vec3<f32>;
      switch(0u) {
        default: {
          let v_244 = WaterVsUniforms.coastRect.z;
          if ((v_244 <= 0.0f)) {
            v_243 = vec3<f32>(1.0f, 0.0f, 0.0f);
            break;
          }
          var v_245 : vec2<f32>;
          if ((v_244 > 0.0f)) {
            let v_246 = clamp(((v_105 - WaterVsUniforms.coastRect.xy) * v_244), vec2<f32>(), vec2<f32>(46.99900054931640625f));
            let v_247 = vec2<u32>(v_246);
            let v_248 = fract(v_246);
            let v_249 = ((v_247.y * 48u) + v_247.x);
            let v_250 = (vec2<f32>(0.0f, f32((((WaterVsUniforms.coastNodes[(v_249 / 8u)][((v_249 / 2u) % 4u)] >> ((16u * (v_249 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
            let v_251 = (v_247 + vec2<u32>(1u, 0u));
            let v_252 = ((v_251.y * 48u) + v_251.x);
            let v_253 = (vec2<f32>(0.0f, f32((((WaterVsUniforms.coastNodes[(v_252 / 8u)][((v_252 / 2u) % 4u)] >> ((16u * (v_252 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
            let v_254 = (v_247 + vec2<u32>(0u, 1u));
            let v_255 = ((v_254.y * 48u) + v_254.x);
            let v_256 = (vec2<f32>(0.0f, f32((((WaterVsUniforms.coastNodes[(v_255 / 8u)][((v_255 / 2u) % 4u)] >> ((16u * (v_255 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
            let v_257 = (v_247 + vec2<u32>(1u));
            let v_258 = ((v_257.y * 48u) + v_257.x);
            let v_259 = (vec2<f32>(0.0f, f32((((WaterVsUniforms.coastNodes[(v_258 / 8u)][((v_258 / 2u) % 4u)] >> ((16u * (v_258 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
            let v_260 = v_248.x;
            let v_261 = vec2<f32>(v_260, v_260);
            let v_262 = v_248.y;
            v_245 = mix(mix(v_250, v_253, v_261), mix(v_256, v_259, v_261), vec2<f32>(v_262, v_262));
          } else {
            v_245 = vec2<f32>(1.0f, 0.0f);
          }
          let v_263 = clamp((4.0f * (1.0f - (v_245.y * 0.20000000298023223877f))), 0.0f, 1.0f);
          v_243 = vec3<f32>(((v_263 * v_263) * (3.0f - (2.0f * v_263))), 0.0f, 0.0f);
        }
      }
      var v_264 : vec3<f32> = v_104;
      v_264.y = (v_104.y + (v_241 * v_243.x));
      v_242 = v_264;
    } else {
      v_242 = v_104;
    }
    let v_265 = v_242;
    var v_266 : vec3<f32>;
    if ((v_13 == 2i)) {
      var v_267 : vec3<f32> = v_265;
      v_267.y = (v_265.y * (1.0f - smoothstep(WaterVsUniforms.wavePatch.z, WaterVsUniforms.wavePatch.w, length((v_265.xz - WaterVsUniforms.wavePatch.xy)))));
      v_266 = v_267;
    } else {
      v_266 = v_265;
    }
    v_16 = v_266;
  } else {
    v_16 = v_5;
  }
  let v_268 = v_16;
  let v_269 = (vec4<f32>(v_268.x, v_268.y, v_268.z, 1.0f) * transpose(WaterVsUniforms.matModel));
  let v_270 = (v_269 * transpose(WaterVsUniforms.viewProjection));
  var v_271 : bool;
  if (v_14) {
    v_271 = (v_13 != 0i);
  } else {
    v_271 = false;
  }
  let v_272 = v_271;
  let v_273 = select(v_8, vec4<f32>(0.17647059261798858643f, 0.30980393290519714355f, 0.40784314274787902832f, 1.0f), vec4<bool>(v_272, v_272, v_272, v_272));
  var v_274 : vec3<f32>;
  if (v_14) {
    v_274 = vec3<f32>(0.0f, 1.0f, 0.0f);
  } else {
    let v_275 = ((vec4<f32>(v_6.x, v_6.y, v_6.z, 0.0f) * transpose(WaterVsUniforms.matNormal))).xyz;
    let v_276 = length(v_275);
    var v_277 : vec3<f32>;
    if ((v_276 > 0.00000099999999747524f)) {
      v_277 = (v_275 / vec3<f32>(v_276, v_276, v_276));
    } else {
      v_277 = vec3<f32>(0.0f, 1.0f, 0.0f);
    }
    v_274 = v_277;
  }
  let v_278 = v_274;
  v = v_270;
  v_1 = v_7;
  v_2 = v_273;
  v_3 = v_269.xyz;
  v_4 = v_278;
}

struct tint_symbol_1 {
  @builtin(position)
  tint_symbol : vec4<f32>,
  @location(0u)
  m : vec2<f32>,
  @location(1u)
  m_1 : vec4<f32>,
  @location(2u)
  m_2 : vec3<f32>,
  @location(3u)
  m_3 : vec3<f32>,
}

@vertex
fn main(@location(0u) v_279 : vec3<f32>, @location(1u) v_280 : vec4<f32>, @location(2u) v_281 : vec2<f32>, @location(3u) v_282 : vec4<f32>) -> tint_symbol_1 {
  main_inner(v_279, v_280, v_281, v_282);
  return tint_symbol_1(v, v_1, v_2, v_3, v_4);
}
