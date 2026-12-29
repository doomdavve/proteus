diagnostic(off, derivative_uniformity);

@group(0u) @binding(0u) var objectWakeData : texture_2d<f32>;

@group(0u) @binding(1u) var objectWakeSmp : sampler;

struct S {
  viewProjection : mat4x4<f32>,
  matModel : mat4x4<f32>,
  matNormal : mat4x4<f32>,
  waveFlags : vec4<i32>,
  objectFlags : vec4<i32>,
  wakeParams : vec4<f32>,
  objectLives : vec4<f32>,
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
          let v_125 = textureDimensions(objectWakeData, 0i);
          let v_126 = vec2<f32>(f32(v_125.x), f32(v_125.y));
          let v_127 = WaterVsUniforms.waveFlags.z;
          var v_128 : vec3<f32>;
          {
            var v_129 : vec3<f32>;
            v_129 = vec3<f32>();
            var v_130 : i32;
            v_130 = 0i;
            loop {
              var v_131 : vec3<f32>;
              let v_132 = v_130;
              let v_133 = v_129;
              if ((v_132 < 256i)) {
                if ((v_132 >= v_127)) {
                  v_128 = v_133;
                  break;
                }
                let v_134 = f32(v_132);
                let v_135 = textureSampleLevel(objectWakeData, objectWakeSmp, ((vec2<f32>(v_134, 0.0f) + vec2<f32>(0.5f)) / v_126), 0.0f);
                let v_136 = textureSampleLevel(objectWakeData, objectWakeSmp, ((vec2<f32>(v_134, 1.0f) + vec2<f32>(0.5f)) / v_126), 0.0f);
                var v_137 : bool;
                if ((v_132 >= WaterVsUniforms.objectFlags.x)) {
                  v_137 = (WaterVsUniforms.objectLives.y > 0.0f);
                } else {
                  v_137 = false;
                }
                var v_138 : f32;
                if (v_137) {
                  v_138 = WaterVsUniforms.objectLives.y;
                } else {
                  v_138 = WaterVsUniforms.objectLives.x;
                }
                let v_139 = v_138;
                var v_140 : vec3<f32>;
                switch(0u) {
                  default: {
                    let v_141 = (v_105 - v_135.xy);
                    let v_142 = dot(v_141, v_135.zw);
                    let v_143 = v_136.x;
                    if ((abs(v_142) >= v_143)) {
                      v_140 = vec3<f32>();
                      break;
                    }
                    let v_144 = dot(v_141, vec2<f32>(-(v_135.w), v_135.z));
                    let v_145 = v_136.y;
                    let v_146 = v_136.w;
                    let v_147 = (v_145 - (v_142 * v_146));
                    let v_148 = ((sqrt(((v_144 * v_144) + 0.25f)) - 0.89999997615814208984f) - (2.40000009536743164062f * v_147));
                    var v_149 : bool;
                    if (!((v_148 <= -7.0f))) {
                      v_149 = (v_148 >= 2.0f);
                    } else {
                      v_149 = true;
                    }
                    if (v_149) {
                      v_140 = vec3<f32>();
                      break;
                    }
                    let v_150 = (0.25f + (0.25f * step(0.0f, v_148)));
                    let v_151 = max(0.0f, (1.0f - (((v_148 * v_148) * v_150) * v_150)));
                    let v_152 = (v_148 + 4.5f);
                    let v_153 = max(0.0f, (1.0f - ((v_152 * v_152) * 0.15999999642372131348f)));
                    let v_154 = clamp((v_147 * 1.53846156597137451172f), 0.0f, 1.0f);
                    let v_155 = clamp(((v_147 - ((0.75f * v_139) - (v_143 * v_146))) / (0.25f * v_139)), 0.0f, 1.0f);
                    let v_156 = ((smoothstep(0.0f, 0.30000001192092895508f, v_145) * ((v_154 * v_154) * (3.0f - (2.0f * v_154)))) * (1.0f - ((v_155 * v_155) * (3.0f - (2.0f * v_155)))));
                    let v_157 = cos((1.57079637050628662109f * (v_142 / v_143)));
                    v_140 = (vec3<f32>(((v_156 * (v_157 * v_157)) * (((v_151 * v_151) * v_151) - (((0.28000000119209289551f * v_153) * v_153) * v_153))), 0.0f, 0.0f) * v_136.z);
                  }
                }
                v_131 = (v_133 + v_140);
                continue;
              } else {
                v_128 = v_133;
                break;
              }

              continuing {
                v_129 = v_131;
                v_130 = (v_132 + 1i);
              }
            }
          }
          v_124 = v_128;
          break;
        }
        let v_158 = min(WaterVsUniforms.waveFlags.z, 64i);
        var v_159 : f32;
        var v_160 : f32;
        {
          var v_161 : f32;
          v_161 = 0.0f;
          var v_162 : f32;
          v_162 = 0.0f;
          var v_163 : i32;
          v_163 = 0i;
          loop {
            var v_164 : f32;
            var v_165 : f32;
            let v_166 = v_163;
            let v_167 = v_162;
            let v_168 = v_161;
            if ((v_166 < v_158)) {
              let v_169 = WaterVsLegacyWakes.playerWakeOrigins[v_166];
              let v_170 = WaterVsLegacyWakes.playerWakeParameters[v_166];
              let v_171 = (v_105 - v_169.xy);
              let v_172 = dot(v_171, v_169.zw);
              let v_173 = v_170.x;
              if ((abs(v_172) >= v_173)) {
                v_164 = v_168;
                v_165 = v_167;
                continue;
              }
              let v_174 = (v_170.y - (v_172 * v_170.w));
              var v_175 : bool;
              if (!((v_174 <= 0.40000000596046447754f))) {
                v_175 = (v_174 >= 20.0f);
              } else {
                v_175 = true;
              }
              if (v_175) {
                v_164 = v_168;
                v_165 = v_167;
                continue;
              }
              let v_176 = dot(v_171, vec2<f32>(-(v_169.w), v_169.z));
              let v_177 = ((sqrt(((v_176 * v_176) + 0.25f)) - 0.89999997615814208984f) - (1.60000002384185791016f * v_174));
              if ((abs(v_177) >= 4.5f)) {
                v_164 = v_168;
                v_165 = v_167;
                continue;
              }
              let v_178 = (1.0f - ((v_172 * v_172) / (v_173 * v_173)));
              let v_179 = (1.0f - ((v_177 * v_177) * 0.04938271641731262207f));
              let v_180 = (((v_178 * v_178) * v_178) * ((v_179 * v_179) * v_179));
              let v_181 = clamp((v_174 - 0.40000000596046447754f), 0.0f, 1.0f);
              let v_182 = clamp(((v_174 - 14.0f) * 0.16666667163372039795f), 0.0f, 1.0f);
              v_164 = (v_168 + (v_180 * ((v_170.z * (((v_181 * v_181) * (3.0f - (2.0f * v_181))) * (1.0f - ((v_182 * v_182) * (3.0f - (2.0f * v_182)))))) * sin((1.04719758033752441406f * (v_177 - (1.39999997615814208984f * v_174)))))));
              v_165 = (v_167 + v_180);
              continue;
            } else {
              v_159 = v_167;
              v_160 = v_168;
              break;
            }

            continuing {
              let v_183 = v_165;
              v_161 = v_164;
              v_162 = v_183;
              v_163 = (v_166 + 1i);
            }
          }
        }
        let v_184 = v_160;
        let v_185 = v_159;
        let v_186 = sqrt((1.0f + (v_185 * v_185)));
        v_124 = (vec3<f32>(v_184, 0.0f, 0.0f) / vec3<f32>(v_186, v_186, v_186));
      }
    }
    let v_187 = (v_123 + v_124.x);
    var v_188 : vec4<f32>;
    switch(0u) {
      default: {
        let v_189 = WaterVsUniforms.vesselShape.x;
        var v_190 : bool;
        if (!((v_189 < 0.0f))) {
          v_190 = (WaterVsUniforms.vesselMotion.y <= 0.0f);
        } else {
          v_190 = true;
        }
        if (v_190) {
          v_188 = vec4<f32>();
          break;
        }
        let v_191 = WaterVsUniforms.vesselOrigin;
        let v_192 = (v_105 - v_191.xy);
        let v_193 = vec2<f32>(-(WaterVsUniforms.vesselOrigin.w), WaterVsUniforms.vesselOrigin.z);
        let v_194 = (dot(v_192, v_191.zw) / WaterVsUniforms.vesselMotion.x);
        let v_195 = (v_189 - v_194);
        var v_196 : bool;
        if (!((v_194 <= 0.0f))) {
          v_196 = (v_194 >= WaterVsUniforms.vesselMotion.z);
        } else {
          v_196 = true;
        }
        var v_197 : bool;
        if (!(v_196)) {
          v_197 = (v_195 <= 0.0f);
        } else {
          v_197 = true;
        }
        var v_198 : bool;
        if (!(v_197)) {
          v_198 = (v_195 >= WaterVsUniforms.vesselMotion.w);
        } else {
          v_198 = true;
        }
        if (v_198) {
          v_188 = vec4<f32>();
          break;
        }
        let v_199 = dot(v_192, v_193);
        let v_200 = (sqrt(((v_199 * v_199) + 4.0f)) - (WaterVsUniforms.vesselShape.z * v_195));
        let v_201 = abs(v_200);
        let v_202 = WaterVsUniforms.vesselShape.w;
        if ((v_201 >= v_202)) {
          v_188 = vec4<f32>();
          break;
        }
        let v_203 = (1.0f - ((v_200 * v_200) / (v_202 * v_202)));
        let v_204 = (((cos(((6.28318548202514648438f / WaterVsUniforms.vesselShape.y) * v_200)) * v_203) * v_203) * v_203);
        let v_205 = sin(((3.14159274101257324219f * v_194) / WaterVsUniforms.vesselMotion.z));
        let v_206 = sin(((3.14159274101257324219f * v_195) / WaterVsUniforms.vesselMotion.w));
        v_188 = (vec4<f32>((((v_205 * v_205) * (v_206 * v_206)) * v_204), 0.0f, 0.0f, 0.0f) * WaterVsUniforms.vesselMotion.y);
      }
    }
    let v_207 = (v_187 + v_188.x);
    var v_208 : vec4<f32>;
    switch(0u) {
      default: {
        let v_209 = WaterVsUniforms.stormArea.z;
        var v_210 : bool;
        if (!((v_209 <= 0.0f))) {
          v_210 = (WaterVsUniforms.stormArea.w <= 0.0f);
        } else {
          v_210 = true;
        }
        if (v_210) {
          v_208 = vec4<f32>();
          break;
        }
        let v_211 = (v_105 - WaterVsUniforms.stormArea.xy);
        let v_212 = (dot(v_211, v_211) / (v_209 * v_209));
        if ((v_212 >= 1.0f)) {
          v_208 = vec4<f32>();
          break;
        }
        let v_213 = (1.0f - v_212);
        v_9 = array<vec2<f32>, 4u>(vec2<f32>(-0.27000001072883605957f, -0.31999999284744262695f), vec2<f32>(-0.37999999523162841797f, -0.25999999046325683594f), vec2<f32>(-0.15999999642372131348f, -0.30000001192092895508f), vec2<f32>(-0.46999999880790710449f, -0.18000000715255737305f));
        v_10 = array<f32, 4u>(0.80000001192092895508f, 0.40000000596046447754f, 0.21999999880790710449f, 0.11999999731779098511f);
        v_11 = array<f32, 4u>(0.0f, 1.10000002384185791016f, 2.70000004768371582031f, 4.19999980926513671875f);
        let v_214 = (dot(v_211, vec2<f32>(-0.01300000026822090149f, 0.01700000092387199402f)) - WaterVsUniforms.stormMotion.z);
        var v_215 : vec4<f32>;
        {
          var v_216 : vec4<f32>;
          v_216 = vec4<f32>();
          var v_217 : i32;
          v_217 = 0i;
          loop {
            let v_218 = v_217;
            let v_219 = v_216;
            if ((v_218 < 4i)) {
              continue;
            } else {
              v_215 = v_219;
              break;
            }

            continuing {
              let v_220 = &(v_11[v_218]);
              let v_221 = (v_214 + (*(v_220) * 0.73000001907348632812f));
              let v_222 = (((dot(v_211, v_9[v_218]) + (0.85000002384185791016f * sin(v_221))) + *(v_220)) - WaterVsUniforms.stormPhase[v_218]);
              v_216 = (v_219 + vec4<f32>((((v_213 * v_213) * v_213) * ((WaterVsUniforms.stormArea.w * v_10[v_218]) * (sin(v_222) + (0.11999999731779098511f * sin(((2.0f * v_222) + 0.40000000596046447754f)))))), 0.0f, 0.0f, 0.0f));
              v_217 = (v_218 + 1i);
            }
          }
        }
        v_208 = v_215;
      }
    }
    let v_223 = (v_207 + v_208.x);
    var v_224 : vec4<f32>;
    {
      var v_225 : vec4<f32>;
      v_225 = vec4<f32>();
      var v_226 : i32;
      v_226 = 0i;
      loop {
        var v_227 : vec4<f32>;
        let v_228 = v_226;
        let v_229 = v_225;
        if ((v_228 < 4i)) {
          let v_230 = WaterVsUniforms.radialOrigin[v_228];
          let v_231 = v_230.w;
          if ((v_231 <= 0.0f)) {
            v_227 = v_229;
            continue;
          }
          let v_232 = v_230.z;
          let v_233 = (length((v_105 - v_230.xy)) - v_232);
          if ((abs((v_233 * 0.5f)) >= 1.0f)) {
            v_227 = v_229;
            continue;
          }
          let v_234 = (1.0f - (0.25f * (v_233 * v_233)));
          let v_235 = (1.0f - (v_232 / WaterVsUniforms.radialMotion[v_228].y));
          v_227 = (v_229 + vec4<f32>(((((v_231 * v_235) * v_235) * v_234) * v_234), 0.0f, 0.0f, 0.0f));
          continue;
        } else {
          v_224 = v_229;
          break;
        }

        continuing {
          v_225 = v_227;
          v_226 = (v_228 + 1i);
        }
      }
    }
    let v_236 = (v_223 + v_224.x);
    var v_237 : vec3<f32>;
    if ((v_236 != 0.0f)) {
      var v_238 : vec3<f32>;
      switch(0u) {
        default: {
          let v_239 = WaterVsUniforms.coastRect.z;
          if ((v_239 <= 0.0f)) {
            v_238 = vec3<f32>(1.0f, 0.0f, 0.0f);
            break;
          }
          var v_240 : vec2<f32>;
          if ((v_239 > 0.0f)) {
            let v_241 = clamp(((v_105 - WaterVsUniforms.coastRect.xy) * v_239), vec2<f32>(), vec2<f32>(46.99900054931640625f));
            let v_242 = vec2<u32>(v_241);
            let v_243 = fract(v_241);
            let v_244 = ((v_242.y * 48u) + v_242.x);
            let v_245 = (vec2<f32>(0.0f, f32((((WaterVsUniforms.coastNodes[(v_244 / 8u)][((v_244 / 2u) % 4u)] >> ((16u * (v_244 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
            let v_246 = (v_242 + vec2<u32>(1u, 0u));
            let v_247 = ((v_246.y * 48u) + v_246.x);
            let v_248 = (vec2<f32>(0.0f, f32((((WaterVsUniforms.coastNodes[(v_247 / 8u)][((v_247 / 2u) % 4u)] >> ((16u * (v_247 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
            let v_249 = (v_242 + vec2<u32>(0u, 1u));
            let v_250 = ((v_249.y * 48u) + v_249.x);
            let v_251 = (vec2<f32>(0.0f, f32((((WaterVsUniforms.coastNodes[(v_250 / 8u)][((v_250 / 2u) % 4u)] >> ((16u * (v_250 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
            let v_252 = (v_242 + vec2<u32>(1u));
            let v_253 = ((v_252.y * 48u) + v_252.x);
            let v_254 = (vec2<f32>(0.0f, f32((((WaterVsUniforms.coastNodes[(v_253 / 8u)][((v_253 / 2u) % 4u)] >> ((16u * (v_253 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
            let v_255 = v_243.x;
            let v_256 = vec2<f32>(v_255, v_255);
            let v_257 = v_243.y;
            v_240 = mix(mix(v_245, v_248, v_256), mix(v_251, v_254, v_256), vec2<f32>(v_257, v_257));
          } else {
            v_240 = vec2<f32>(1.0f, 0.0f);
          }
          let v_258 = clamp((4.0f * (1.0f - (v_240.y * 0.20000000298023223877f))), 0.0f, 1.0f);
          v_238 = vec3<f32>(((v_258 * v_258) * (3.0f - (2.0f * v_258))), 0.0f, 0.0f);
        }
      }
      var v_259 : vec3<f32> = v_104;
      v_259.y = (v_104.y + (v_236 * v_238.x));
      v_237 = v_259;
    } else {
      v_237 = v_104;
    }
    let v_260 = v_237;
    var v_261 : vec3<f32>;
    if ((v_13 == 2i)) {
      var v_262 : vec3<f32> = v_260;
      v_262.y = (v_260.y * (1.0f - smoothstep(WaterVsUniforms.wavePatch.z, WaterVsUniforms.wavePatch.w, length((v_260.xz - WaterVsUniforms.wavePatch.xy)))));
      v_261 = v_262;
    } else {
      v_261 = v_260;
    }
    v_16 = v_261;
  } else {
    v_16 = v_5;
  }
  let v_263 = v_16;
  let v_264 = (vec4<f32>(v_263.x, v_263.y, v_263.z, 1.0f) * transpose(WaterVsUniforms.matModel));
  let v_265 = (v_264 * transpose(WaterVsUniforms.viewProjection));
  var v_266 : bool;
  if (v_14) {
    v_266 = (v_13 != 0i);
  } else {
    v_266 = false;
  }
  let v_267 = v_266;
  let v_268 = select(v_8, vec4<f32>(0.17647059261798858643f, 0.30980393290519714355f, 0.40784314274787902832f, 1.0f), vec4<bool>(v_267, v_267, v_267, v_267));
  var v_269 : vec3<f32>;
  if (v_14) {
    v_269 = vec3<f32>(0.0f, 1.0f, 0.0f);
  } else {
    let v_270 = ((vec4<f32>(v_6.x, v_6.y, v_6.z, 0.0f) * transpose(WaterVsUniforms.matNormal))).xyz;
    let v_271 = length(v_270);
    var v_272 : vec3<f32>;
    if ((v_271 > 0.00000099999999747524f)) {
      v_272 = (v_270 / vec3<f32>(v_271, v_271, v_271));
    } else {
      v_272 = vec3<f32>(0.0f, 1.0f, 0.0f);
    }
    v_269 = v_272;
  }
  let v_273 = v_269;
  v = v_265;
  v_1 = v_7;
  v_2 = v_268;
  v_3 = v_264.xyz;
  v_4 = v_273;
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
fn main(@location(0u) v_274 : vec3<f32>, @location(1u) v_275 : vec4<f32>, @location(2u) v_276 : vec2<f32>, @location(3u) v_277 : vec4<f32>) -> tint_symbol_1 {
  main_inner(v_274, v_275, v_276, v_277);
  return tint_symbol_1(v, v_1, v_2, v_3, v_4);
}
