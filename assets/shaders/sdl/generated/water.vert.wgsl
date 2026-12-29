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
      let v_39 = WaterVsUniforms.waveParameters[0i];
      let v_40 = v_38.y;
      let v_41 = (v_18 + (normalize(v_39.xy) * v_40));
      var v_42 : vec3<f32>;
      {
        var v_43 : vec3<f32>;
        v_43 = vec3<f32>();
        var v_44 : i32;
        v_44 = 0i;
        loop {
          let v_45 = v_44;
          let v_46 = v_43;
          if ((v_45 < 10i)) {
            continue;
          } else {
            v_42 = v_46;
            break;
          }

          continuing {
            let v_47 = WaterVsUniforms.waveParameters[v_45];
            let v_48 = v_47.xy;
            let v_49 = (dot(v_48, v_41) - v_47.w);
            let v_50 = sin(v_49);
            let v_51 = v_47.z;
            let v_52 = (length(v_48) * v_51);
            let v_53 = (v_48 * ((v_51 * cos(v_49)) * (1.0f + ((2.0f * v_52) * v_50))));
            v_43 = (v_46 + vec3<f32>((v_51 * (v_50 + (v_52 * ((v_50 * v_50) - 0.5f)))), v_53.x, v_53.y));
            v_44 = (v_45 + 1i);
          }
        }
      }
      let v_54 = v_38.x;
      let v_55 = (v_42.x * v_54);
      var v_56 : vec3<f32> = vec3<f32>();
      v_56.x = v_55;
      let v_57 = v_56;
      let v_58 = clamp(((v_54 - 0.20000000298023223877f) * 2.08333325386047363281f), 0.0f, 1.0f);
      let v_59 = clamp((v_40 * 0.40000000596046447754f), 0.0f, 1.0f);
      let v_60 = (((v_58 * v_58) * (3.0f - (2.0f * v_58))) * ((v_59 * v_59) * (3.0f - (2.0f * v_59))));
      var v_61 : vec3<f32>;
      if ((v_60 > 0.0f)) {
        let v_62 = vec2<f32>((-1.0f * v_39.x), (-1.0f * v_39.y));
        let v_63 = (v_39.z * 0.18000000715255737305f);
        let v_64 = ((dot(v_62, v_41) - v_39.w) + 1.10000002384185791016f);
        let v_65 = (v_63 * sin(v_64));
        let v_66 = (v_62 * (v_63 * cos(v_64)));
        let v_67 = WaterVsUniforms.waveParameters[3i];
        let v_68 = v_67.x;
        let v_69 = v_67.y;
        let v_70 = vec2<f32>(((-0.92718398571014404297f * v_68) - (0.37460699677467346191f * v_69)), ((0.37460699677467346191f * v_68) + (-0.92718398571014404297f * v_69)));
        let v_71 = (v_67.z * 0.28000000119209289551f);
        let v_72 = ((dot(v_70, v_41) - v_67.w) + 2.5f);
        let v_73 = (v_71 * sin(v_72));
        let v_74 = (v_70 * (v_71 * cos(v_72)));
        let v_75 = WaterVsUniforms.waveParameters[5i];
        let v_76 = v_75.x;
        let v_77 = v_75.y;
        let v_78 = vec2<f32>(((-0.90630799531936645508f * v_76) - (-0.42261800169944763184f * v_77)), ((-0.42261800169944763184f * v_76) + (-0.90630799531936645508f * v_77)));
        let v_79 = (v_75.z * 0.37999999523162841797f);
        let v_80 = ((dot(v_78, v_41) - v_75.w) + 4.0f);
        let v_81 = (v_79 * sin(v_80));
        let v_82 = (v_78 * (v_79 * cos(v_80)));
        let v_83 = WaterVsUniforms.waveParameters[7i];
        let v_84 = v_83.x;
        let v_85 = v_83.y;
        let v_86 = vec2<f32>(((-0.97029602527618408203f * v_84) - (0.24192200601100921631f * v_85)), ((0.24192200601100921631f * v_84) + (-0.97029602527618408203f * v_85)));
        let v_87 = (v_83.z * 0.55000001192092895508f);
        let v_88 = ((dot(v_86, v_41) - v_83.w) + 0.69999998807907104492f);
        let v_89 = (v_87 * sin(v_88));
        let v_90 = (v_86 * (v_87 * cos(v_88)));
        var v_91 : vec3<f32> = vec3<f32>();
        v_91.x = (v_55 + (v_60 * ((((vec3<f32>(v_65, v_66.x, v_66.y) + vec3<f32>(v_73, v_74.x, v_74.y)) + vec3<f32>(v_81, v_82.x, v_82.y)) + vec3<f32>(v_89, v_90.x, v_90.y))).x));
        v_61 = vec3<f32>(v_91.x, vec2<f32>());
      } else {
        v_61 = v_57;
      }
      var v_92 : vec3<f32> = v_5;
      v_92.y = v_61.x;
      v_17 = v_92;
    } else {
      var v_93 : vec3<f32> = v_5;
      v_93.y = 0.0f;
      let v_94 = v_93;
      var v_95 : vec3<f32>;
      {
        var v_96 : vec3<f32>;
        v_96 = v_94;
        var v_97 : i32;
        v_97 = 0i;
        loop {
          let v_98 = v_97;
          let v_99 = v_96;
          if ((v_98 < 3i)) {
            continue;
          } else {
            v_95 = v_99;
            break;
          }

          continuing {
            let v_100 = WaterVsUniforms.waveParameters[v_98];
            var v_101 : vec3<f32> = v_99;
            v_101.y = (v_99.y + (v_100.z * sin((dot(v_100.xy, v_99.xz) - v_100.w))));
            v_96 = v_101;
            v_97 = (v_98 + 1i);
          }
        }
      }
      v_17 = v_95;
    }
    let v_102 = v_17;
    let v_103 = v_102.xz;
    let v_104 = WaterVsUniforms.wakeParams.y;
    var v_105 : vec3<f32>;
    switch(0u) {
      default: {
        let v_106 = (v_103 - WaterVsUniforms.wakeParams.zw);
        let v_107 = (24.0f - v_106.x);
        let v_108 = (v_107 * 0.25f);
        let v_109 = (v_104 - v_108);
        let v_110 = WaterVsUniforms.wakeParams.x;
        var v_111 : bool;
        if (!((v_110 == 0.0f))) {
          v_111 = (v_108 <= 0.0f);
        } else {
          v_111 = true;
        }
        var v_112 : bool;
        if (!(v_111)) {
          v_112 = (v_108 >= 12.0f);
        } else {
          v_112 = true;
        }
        var v_113 : bool;
        if (!(v_112)) {
          v_113 = (v_109 <= 0.0f);
        } else {
          v_113 = true;
        }
        var v_114 : bool;
        if (!(v_113)) {
          v_114 = (v_109 >= 12.0f);
        } else {
          v_114 = true;
        }
        if (v_114) {
          v_105 = vec3<f32>();
          break;
        }
        let v_115 = (v_106.y + 8.0f);
        let v_116 = (sqrt(((v_115 * v_115) + 0.25f)) - (2.40000009536743164062f * v_109));
        if ((abs(v_116) >= 5.0f)) {
          v_105 = vec3<f32>();
          break;
        }
        let v_117 = (1.0f - ((v_116 * v_116) * 0.03999999910593032837f));
        let v_118 = (((sin((1.04719758033752441406f * v_116)) * v_117) * v_117) * v_117);
        let v_119 = sin((v_107 * 0.06544984877109527588f));
        let v_120 = sin((v_109 * 0.26179939508438110352f));
        v_105 = (vec3<f32>((((v_119 * v_119) * (v_120 * v_120)) * v_118), 0.0f, 0.0f) * v_110);
      }
    }
    let v_121 = v_105.x;
    var v_122 : vec3<f32>;
    switch(0u) {
      default: {
        if ((WaterVsUniforms.waveFlags.w != 0i)) {
          let v_123 = textureDimensions(objectWakeData, 0i);
          let v_124 = vec2<f32>(f32(v_123.x), f32(v_123.y));
          let v_125 = WaterVsUniforms.waveFlags.z;
          var v_126 : vec3<f32>;
          {
            var v_127 : vec3<f32>;
            v_127 = vec3<f32>();
            var v_128 : i32;
            v_128 = 0i;
            loop {
              var v_129 : vec3<f32>;
              let v_130 = v_128;
              let v_131 = v_127;
              if ((v_130 < 256i)) {
                if ((v_130 >= v_125)) {
                  v_126 = v_131;
                  break;
                }
                let v_132 = f32(v_130);
                let v_133 = textureSampleLevel(objectWakeData, objectWakeSmp, ((vec2<f32>(v_132, 0.0f) + vec2<f32>(0.5f)) / v_124), 0.0f);
                let v_134 = textureSampleLevel(objectWakeData, objectWakeSmp, ((vec2<f32>(v_132, 1.0f) + vec2<f32>(0.5f)) / v_124), 0.0f);
                var v_135 : bool;
                if ((v_130 >= WaterVsUniforms.objectFlags.x)) {
                  v_135 = (WaterVsUniforms.objectLives.y > 0.0f);
                } else {
                  v_135 = false;
                }
                var v_136 : f32;
                if (v_135) {
                  v_136 = WaterVsUniforms.objectLives.y;
                } else {
                  v_136 = WaterVsUniforms.objectLives.x;
                }
                let v_137 = v_136;
                var v_138 : vec3<f32>;
                switch(0u) {
                  default: {
                    let v_139 = (v_103 - v_133.xy);
                    let v_140 = dot(v_139, v_133.zw);
                    let v_141 = v_134.x;
                    if ((abs(v_140) >= v_141)) {
                      v_138 = vec3<f32>();
                      break;
                    }
                    let v_142 = dot(v_139, vec2<f32>(-(v_133.w), v_133.z));
                    let v_143 = v_134.y;
                    let v_144 = v_134.w;
                    let v_145 = (v_143 - (v_140 * v_144));
                    let v_146 = ((sqrt(((v_142 * v_142) + 0.25f)) - 0.89999997615814208984f) - (2.40000009536743164062f * v_145));
                    var v_147 : bool;
                    if (!((v_146 <= -7.0f))) {
                      v_147 = (v_146 >= 2.0f);
                    } else {
                      v_147 = true;
                    }
                    if (v_147) {
                      v_138 = vec3<f32>();
                      break;
                    }
                    let v_148 = (0.25f + (0.25f * step(0.0f, v_146)));
                    let v_149 = max(0.0f, (1.0f - (((v_146 * v_146) * v_148) * v_148)));
                    let v_150 = (v_146 + 4.5f);
                    let v_151 = max(0.0f, (1.0f - ((v_150 * v_150) * 0.15999999642372131348f)));
                    let v_152 = clamp((v_145 * 1.53846156597137451172f), 0.0f, 1.0f);
                    let v_153 = clamp(((v_145 - ((0.75f * v_137) - (v_141 * v_144))) / (0.25f * v_137)), 0.0f, 1.0f);
                    let v_154 = ((smoothstep(0.0f, 0.30000001192092895508f, v_143) * ((v_152 * v_152) * (3.0f - (2.0f * v_152)))) * (1.0f - ((v_153 * v_153) * (3.0f - (2.0f * v_153)))));
                    let v_155 = cos((1.57079637050628662109f * (v_140 / v_141)));
                    v_138 = (vec3<f32>(((v_154 * (v_155 * v_155)) * (((v_149 * v_149) * v_149) - (((0.28000000119209289551f * v_151) * v_151) * v_151))), 0.0f, 0.0f) * v_134.z);
                  }
                }
                v_129 = (v_131 + v_138);
                continue;
              } else {
                v_126 = v_131;
                break;
              }

              continuing {
                v_127 = v_129;
                v_128 = (v_130 + 1i);
              }
            }
          }
          v_122 = v_126;
          break;
        }
        let v_156 = min(WaterVsUniforms.waveFlags.z, 64i);
        var v_157 : f32;
        var v_158 : f32;
        {
          var v_159 : f32;
          v_159 = 0.0f;
          var v_160 : f32;
          v_160 = 0.0f;
          var v_161 : i32;
          v_161 = 0i;
          loop {
            var v_162 : f32;
            var v_163 : f32;
            let v_164 = v_161;
            let v_165 = v_160;
            let v_166 = v_159;
            if ((v_164 < v_156)) {
              let v_167 = WaterVsLegacyWakes.playerWakeOrigins[v_164];
              let v_168 = WaterVsLegacyWakes.playerWakeParameters[v_164];
              let v_169 = (v_103 - v_167.xy);
              let v_170 = dot(v_169, v_167.zw);
              let v_171 = v_168.x;
              if ((abs(v_170) >= v_171)) {
                v_162 = v_166;
                v_163 = v_165;
                continue;
              }
              let v_172 = (v_168.y - (v_170 * v_168.w));
              var v_173 : bool;
              if (!((v_172 <= 0.40000000596046447754f))) {
                v_173 = (v_172 >= 20.0f);
              } else {
                v_173 = true;
              }
              if (v_173) {
                v_162 = v_166;
                v_163 = v_165;
                continue;
              }
              let v_174 = dot(v_169, vec2<f32>(-(v_167.w), v_167.z));
              let v_175 = ((sqrt(((v_174 * v_174) + 0.25f)) - 0.89999997615814208984f) - (1.60000002384185791016f * v_172));
              if ((abs(v_175) >= 4.5f)) {
                v_162 = v_166;
                v_163 = v_165;
                continue;
              }
              let v_176 = (1.0f - ((v_170 * v_170) / (v_171 * v_171)));
              let v_177 = (1.0f - ((v_175 * v_175) * 0.04938271641731262207f));
              let v_178 = (((v_176 * v_176) * v_176) * ((v_177 * v_177) * v_177));
              let v_179 = clamp((v_172 - 0.40000000596046447754f), 0.0f, 1.0f);
              let v_180 = clamp(((v_172 - 14.0f) * 0.16666667163372039795f), 0.0f, 1.0f);
              v_162 = (v_166 + (v_178 * ((v_168.z * (((v_179 * v_179) * (3.0f - (2.0f * v_179))) * (1.0f - ((v_180 * v_180) * (3.0f - (2.0f * v_180)))))) * sin((1.04719758033752441406f * (v_175 - (1.39999997615814208984f * v_172)))))));
              v_163 = (v_165 + v_178);
              continue;
            } else {
              v_157 = v_165;
              v_158 = v_166;
              break;
            }

            continuing {
              let v_181 = v_163;
              v_159 = v_162;
              v_160 = v_181;
              v_161 = (v_164 + 1i);
            }
          }
        }
        let v_182 = v_158;
        let v_183 = v_157;
        let v_184 = sqrt((1.0f + (v_183 * v_183)));
        v_122 = (vec3<f32>(v_182, 0.0f, 0.0f) / vec3<f32>(v_184, v_184, v_184));
      }
    }
    let v_185 = (v_121 + v_122.x);
    var v_186 : vec4<f32>;
    switch(0u) {
      default: {
        let v_187 = WaterVsUniforms.vesselShape.x;
        var v_188 : bool;
        if (!((v_187 < 0.0f))) {
          v_188 = (WaterVsUniforms.vesselMotion.y <= 0.0f);
        } else {
          v_188 = true;
        }
        if (v_188) {
          v_186 = vec4<f32>();
          break;
        }
        let v_189 = WaterVsUniforms.vesselOrigin;
        let v_190 = (v_103 - v_189.xy);
        let v_191 = vec2<f32>(-(WaterVsUniforms.vesselOrigin.w), WaterVsUniforms.vesselOrigin.z);
        let v_192 = (dot(v_190, v_189.zw) / WaterVsUniforms.vesselMotion.x);
        let v_193 = (v_187 - v_192);
        var v_194 : bool;
        if (!((v_192 <= 0.0f))) {
          v_194 = (v_192 >= WaterVsUniforms.vesselMotion.z);
        } else {
          v_194 = true;
        }
        var v_195 : bool;
        if (!(v_194)) {
          v_195 = (v_193 <= 0.0f);
        } else {
          v_195 = true;
        }
        var v_196 : bool;
        if (!(v_195)) {
          v_196 = (v_193 >= WaterVsUniforms.vesselMotion.w);
        } else {
          v_196 = true;
        }
        if (v_196) {
          v_186 = vec4<f32>();
          break;
        }
        let v_197 = dot(v_190, v_191);
        let v_198 = (sqrt(((v_197 * v_197) + 4.0f)) - (WaterVsUniforms.vesselShape.z * v_193));
        let v_199 = abs(v_198);
        let v_200 = WaterVsUniforms.vesselShape.w;
        if ((v_199 >= v_200)) {
          v_186 = vec4<f32>();
          break;
        }
        let v_201 = (1.0f - ((v_198 * v_198) / (v_200 * v_200)));
        let v_202 = (((cos(((6.28318548202514648438f / WaterVsUniforms.vesselShape.y) * v_198)) * v_201) * v_201) * v_201);
        let v_203 = sin(((3.14159274101257324219f * v_192) / WaterVsUniforms.vesselMotion.z));
        let v_204 = sin(((3.14159274101257324219f * v_193) / WaterVsUniforms.vesselMotion.w));
        v_186 = (vec4<f32>((((v_203 * v_203) * (v_204 * v_204)) * v_202), 0.0f, 0.0f, 0.0f) * WaterVsUniforms.vesselMotion.y);
      }
    }
    let v_205 = (v_185 + v_186.x);
    var v_206 : vec4<f32>;
    switch(0u) {
      default: {
        let v_207 = WaterVsUniforms.stormArea.z;
        var v_208 : bool;
        if (!((v_207 <= 0.0f))) {
          v_208 = (WaterVsUniforms.stormArea.w <= 0.0f);
        } else {
          v_208 = true;
        }
        if (v_208) {
          v_206 = vec4<f32>();
          break;
        }
        let v_209 = (v_103 - WaterVsUniforms.stormArea.xy);
        let v_210 = (dot(v_209, v_209) / (v_207 * v_207));
        if ((v_210 >= 1.0f)) {
          v_206 = vec4<f32>();
          break;
        }
        let v_211 = (1.0f - v_210);
        v_9 = array<vec2<f32>, 4u>(vec2<f32>(-0.27000001072883605957f, -0.31999999284744262695f), vec2<f32>(-0.37999999523162841797f, -0.25999999046325683594f), vec2<f32>(-0.15999999642372131348f, -0.30000001192092895508f), vec2<f32>(-0.46999999880790710449f, -0.18000000715255737305f));
        v_10 = array<f32, 4u>(0.80000001192092895508f, 0.40000000596046447754f, 0.21999999880790710449f, 0.11999999731779098511f);
        v_11 = array<f32, 4u>(0.0f, 1.10000002384185791016f, 2.70000004768371582031f, 4.19999980926513671875f);
        let v_212 = (dot(v_209, vec2<f32>(-0.01300000026822090149f, 0.01700000092387199402f)) - WaterVsUniforms.stormMotion.z);
        var v_213 : vec4<f32>;
        {
          var v_214 : vec4<f32>;
          v_214 = vec4<f32>();
          var v_215 : i32;
          v_215 = 0i;
          loop {
            let v_216 = v_215;
            let v_217 = v_214;
            if ((v_216 < 4i)) {
              continue;
            } else {
              v_213 = v_217;
              break;
            }

            continuing {
              let v_218 = &(v_11[v_216]);
              let v_219 = (v_212 + (*(v_218) * 0.73000001907348632812f));
              let v_220 = (((dot(v_209, v_9[v_216]) + (0.85000002384185791016f * sin(v_219))) + *(v_218)) - WaterVsUniforms.stormPhase[v_216]);
              v_214 = (v_217 + vec4<f32>((((v_211 * v_211) * v_211) * ((WaterVsUniforms.stormArea.w * v_10[v_216]) * (sin(v_220) + (0.11999999731779098511f * sin(((2.0f * v_220) + 0.40000000596046447754f)))))), 0.0f, 0.0f, 0.0f));
              v_215 = (v_216 + 1i);
            }
          }
        }
        v_206 = v_213;
      }
    }
    let v_221 = (v_205 + v_206.x);
    var v_222 : vec4<f32>;
    {
      var v_223 : vec4<f32>;
      v_223 = vec4<f32>();
      var v_224 : i32;
      v_224 = 0i;
      loop {
        var v_225 : vec4<f32>;
        let v_226 = v_224;
        let v_227 = v_223;
        if ((v_226 < 4i)) {
          let v_228 = WaterVsUniforms.radialOrigin[v_226];
          let v_229 = v_228.w;
          if ((v_229 <= 0.0f)) {
            v_225 = v_227;
            continue;
          }
          let v_230 = v_228.z;
          let v_231 = (length((v_103 - v_228.xy)) - v_230);
          if ((abs((v_231 * 0.5f)) >= 1.0f)) {
            v_225 = v_227;
            continue;
          }
          let v_232 = (1.0f - (0.25f * (v_231 * v_231)));
          let v_233 = (1.0f - (v_230 / WaterVsUniforms.radialMotion[v_226].y));
          v_225 = (v_227 + vec4<f32>(((((v_229 * v_233) * v_233) * v_232) * v_232), 0.0f, 0.0f, 0.0f));
          continue;
        } else {
          v_222 = v_227;
          break;
        }

        continuing {
          v_223 = v_225;
          v_224 = (v_226 + 1i);
        }
      }
    }
    let v_234 = (v_221 + v_222.x);
    var v_235 : vec3<f32>;
    if ((v_234 != 0.0f)) {
      var v_236 : vec3<f32>;
      switch(0u) {
        default: {
          let v_237 = WaterVsUniforms.coastRect.z;
          if ((v_237 <= 0.0f)) {
            v_236 = vec3<f32>(1.0f, 0.0f, 0.0f);
            break;
          }
          var v_238 : vec2<f32>;
          if ((v_237 > 0.0f)) {
            let v_239 = clamp(((v_103 - WaterVsUniforms.coastRect.xy) * v_237), vec2<f32>(), vec2<f32>(46.99900054931640625f));
            let v_240 = vec2<u32>(v_239);
            let v_241 = fract(v_239);
            let v_242 = ((v_240.y * 48u) + v_240.x);
            let v_243 = (vec2<f32>(0.0f, f32((((WaterVsUniforms.coastNodes[(v_242 / 8u)][((v_242 / 2u) % 4u)] >> ((16u * (v_242 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
            let v_244 = (v_240 + vec2<u32>(1u, 0u));
            let v_245 = ((v_244.y * 48u) + v_244.x);
            let v_246 = (vec2<f32>(0.0f, f32((((WaterVsUniforms.coastNodes[(v_245 / 8u)][((v_245 / 2u) % 4u)] >> ((16u * (v_245 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
            let v_247 = (v_240 + vec2<u32>(0u, 1u));
            let v_248 = ((v_247.y * 48u) + v_247.x);
            let v_249 = (vec2<f32>(0.0f, f32((((WaterVsUniforms.coastNodes[(v_248 / 8u)][((v_248 / 2u) % 4u)] >> ((16u * (v_248 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
            let v_250 = (v_240 + vec2<u32>(1u));
            let v_251 = ((v_250.y * 48u) + v_250.x);
            let v_252 = (vec2<f32>(0.0f, f32((((WaterVsUniforms.coastNodes[(v_251 / 8u)][((v_251 / 2u) % 4u)] >> ((16u * (v_251 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
            let v_253 = v_241.x;
            let v_254 = vec2<f32>(v_253, v_253);
            let v_255 = v_241.y;
            v_238 = mix(mix(v_243, v_246, v_254), mix(v_249, v_252, v_254), vec2<f32>(v_255, v_255));
          } else {
            v_238 = vec2<f32>(1.0f, 0.0f);
          }
          let v_256 = clamp((4.0f * (1.0f - (v_238.y * 0.20000000298023223877f))), 0.0f, 1.0f);
          v_236 = vec3<f32>(((v_256 * v_256) * (3.0f - (2.0f * v_256))), 0.0f, 0.0f);
        }
      }
      var v_257 : vec3<f32> = v_102;
      v_257.y = (v_102.y + (v_234 * v_236.x));
      v_235 = v_257;
    } else {
      v_235 = v_102;
    }
    let v_258 = v_235;
    var v_259 : vec3<f32>;
    if ((v_13 == 2i)) {
      var v_260 : vec3<f32> = v_258;
      v_260.y = (v_258.y * (1.0f - smoothstep(WaterVsUniforms.wavePatch.z, WaterVsUniforms.wavePatch.w, length((v_258.xz - WaterVsUniforms.wavePatch.xy)))));
      v_259 = v_260;
    } else {
      v_259 = v_258;
    }
    v_16 = v_259;
  } else {
    v_16 = v_5;
  }
  let v_261 = v_16;
  let v_262 = (vec4<f32>(v_261.x, v_261.y, v_261.z, 1.0f) * transpose(WaterVsUniforms.matModel));
  let v_263 = (v_262 * transpose(WaterVsUniforms.viewProjection));
  var v_264 : bool;
  if (v_14) {
    v_264 = (v_13 != 0i);
  } else {
    v_264 = false;
  }
  let v_265 = v_264;
  let v_266 = select(v_8, vec4<f32>(0.17647059261798858643f, 0.30980393290519714355f, 0.40784314274787902832f, 1.0f), vec4<bool>(v_265, v_265, v_265, v_265));
  var v_267 : vec3<f32>;
  if (v_14) {
    v_267 = vec3<f32>(0.0f, 1.0f, 0.0f);
  } else {
    let v_268 = ((vec4<f32>(v_6.x, v_6.y, v_6.z, 0.0f) * transpose(WaterVsUniforms.matNormal))).xyz;
    let v_269 = length(v_268);
    var v_270 : vec3<f32>;
    if ((v_269 > 0.00000099999999747524f)) {
      v_270 = (v_268 / vec3<f32>(v_269, v_269, v_269));
    } else {
      v_270 = vec3<f32>(0.0f, 1.0f, 0.0f);
    }
    v_267 = v_270;
  }
  let v_271 = v_267;
  v = v_263;
  v_1 = v_7;
  v_2 = v_266;
  v_3 = v_262.xyz;
  v_4 = v_271;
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
fn main(@location(0u) v_272 : vec3<f32>, @location(1u) v_273 : vec4<f32>, @location(2u) v_274 : vec2<f32>, @location(3u) v_275 : vec4<f32>) -> tint_symbol_1 {
  main_inner(v_272, v_273, v_274, v_275);
  return tint_symbol_1(v, v_1, v_2, v_3, v_4);
}
