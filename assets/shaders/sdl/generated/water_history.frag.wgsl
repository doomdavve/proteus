diagnostic(off, derivative_uniformity);

@group(2u) @binding(0u) var previousState : texture_2d<f32>;

@group(2u) @binding(1u) var previousStateSmp : sampler;

@group(2u) @binding(2u) var waterMask : texture_2d<f32>;

@group(2u) @binding(3u) var waterMaskSmp : sampler;

@group(2u) @binding(4u) var stampField : texture_2d<f32>;

@group(2u) @binding(5u) var stampFieldSmp : sampler;

struct S {
  fillValue : vec4<f32>,
  stampRect : vec4<f32>,
  historyOrigin : vec4<f32>,
  historyParams : vec4<i32>,
  historyCounts : vec4<i32>,
  foamCoefficients : vec4<f32>,
  rippleCoefficients : vec4<f32>,
  rain : vec4<f32>,
  sources : array<vec4<f32>, 16u>,
  hulls : array<vec4<f32>, 8u>,
  waveParameters : array<vec4<f32>, 10u>,
  coastRect : vec4<f32>,
  coastNodes : array<vec4<u32>, 288u>,
}

@group(3u) @binding(0u) var<uniform> WaterHistoryFsUniforms : S;

var<private> v : vec4<f32>;

fn main_inner(v_1 : vec4<f32>) {
  var v_2 : vec4<f32>;
  switch(0u) {
    default: {
      if ((WaterHistoryFsUniforms.historyParams.x == 1i)) {
        v_2 = WaterHistoryFsUniforms.fillValue;
        break;
      }
      let v_3 = textureDimensions(previousState, 0i);
      let v_4 = v_3.x;
      let v_5 = v_3.y;
      let v_6 = bitcast<i32>(v_4);
      let v_7 = bitcast<i32>(v_5);
      let v_8 = vec2<f32>(f32(v_4), f32(v_5));
      let v_9 = vec2<i32>(v_1.xy);
      let v_10 = WaterHistoryFsUniforms.historyOrigin.xy;
      let v_11 = (vec2<f32>(v_9) + vec2<f32>(0.5f));
      let v_12 = WaterHistoryFsUniforms.historyOrigin.z;
      let v_13 = (v_10 + (v_11 * v_12));
      let v_14 = (textureSampleLevel(waterMask, waterMaskSmp, (v_11 / v_8), 0.0f).x > 0.5f);
      var v_15 : bool;
      {
        var v_16 : bool;
        v_16 = v_14;
        var v_17 : i32;
        v_17 = 0i;
        loop {
          var v_18 : bool;
          let v_19 = v_17;
          let v_20 = v_16;
          if ((v_19 < 8i)) {
            if ((v_19 >= WaterHistoryFsUniforms.historyCounts.y)) {
              v_15 = v_20;
              break;
            }
            var v_21 : bool;
            if (v_20) {
              v_21 = (distance(v_13, WaterHistoryFsUniforms.hulls[v_19].xy) >= WaterHistoryFsUniforms.hulls[v_19].z);
            } else {
              v_21 = false;
            }
            v_18 = v_21;
            continue;
          } else {
            v_15 = v_20;
            break;
          }

          continuing {
            v_16 = v_18;
            v_17 = (v_19 + 1i);
          }
        }
      }
      if (!(v_15)) {
        var v_22 : vec4<f32>;
        switch(0u) {
          default: {
            if ((WaterHistoryFsUniforms.historyCounts.z != 0i)) {
              v_22 = vec4<f32>(0.0f, 0.50196081399917602539f, 0.50196081399917602539f, 0.0f);
              break;
            }
            v_22 = vec4<f32>();
          }
        }
        v_2 = v_22;
        break;
      }
      let v_23 = ((v_11 - WaterHistoryFsUniforms.foamCoefficients.zw) - vec2<f32>(0.5f));
      let v_24 = floor(v_23);
      let v_25 = (v_23 - v_24);
      let v_26 = vec2<i32>(v_24);
      var v_27 : vec4<f32>;
      var v_28 : vec2<i32>;
      switch(0u) {
        default: {
          let v_29 = WaterHistoryFsUniforms.historyParams.yz;
          let v_30 = (v_26 + v_29);
          let v_31 = v_30.x;
          var v_32 : bool;
          if ((v_31 >= 0i)) {
            v_32 = (v_30.y < 0i);
          } else {
            v_32 = true;
          }
          var v_33 : bool;
          if (!(v_32)) {
            v_33 = (v_31 >= v_6);
          } else {
            v_33 = true;
          }
          var v_34 : bool;
          if (!(v_33)) {
            v_34 = (v_30.y >= v_7);
          } else {
            v_34 = true;
          }
          if (v_34) {
            v_27 = vec4<f32>();
            v_28 = v_29;
            break;
          }
          v_27 = textureSampleLevel(previousState, previousStateSmp, ((vec2<f32>(v_30) + vec2<f32>(0.5f)) / v_8), 0.0f);
          v_28 = v_29;
        }
      }
      let v_35 = v_28;
      let v_36 = v_27.x;
      var v_37 : vec4<f32>;
      switch(0u) {
        default: {
          let v_38 = ((v_26 + vec2<i32>(1i, 0i)) + v_35);
          let v_39 = v_38.x;
          var v_40 : bool;
          if ((v_39 >= 0i)) {
            v_40 = (v_38.y < 0i);
          } else {
            v_40 = true;
          }
          var v_41 : bool;
          if (!(v_40)) {
            v_41 = (v_39 >= v_6);
          } else {
            v_41 = true;
          }
          var v_42 : bool;
          if (!(v_41)) {
            v_42 = (v_38.y >= v_7);
          } else {
            v_42 = true;
          }
          if (v_42) {
            v_37 = vec4<f32>();
            break;
          }
          v_37 = textureSampleLevel(previousState, previousStateSmp, ((vec2<f32>(v_38) + vec2<f32>(0.5f)) / v_8), 0.0f);
        }
      }
      let v_43 = v_37.x;
      var v_44 : vec4<f32>;
      switch(0u) {
        default: {
          let v_45 = ((v_26 + vec2<i32>(0i, 1i)) + v_35);
          let v_46 = v_45.x;
          var v_47 : bool;
          if ((v_46 >= 0i)) {
            v_47 = (v_45.y < 0i);
          } else {
            v_47 = true;
          }
          var v_48 : bool;
          if (!(v_47)) {
            v_48 = (v_46 >= v_6);
          } else {
            v_48 = true;
          }
          var v_49 : bool;
          if (!(v_48)) {
            v_49 = (v_45.y >= v_7);
          } else {
            v_49 = true;
          }
          if (v_49) {
            v_44 = vec4<f32>();
            break;
          }
          v_44 = textureSampleLevel(previousState, previousStateSmp, ((vec2<f32>(v_45) + vec2<f32>(0.5f)) / v_8), 0.0f);
        }
      }
      let v_50 = v_44.x;
      var v_51 : vec4<f32>;
      switch(0u) {
        default: {
          let v_52 = ((v_26 + vec2<i32>(1i)) + v_35);
          let v_53 = v_52.x;
          var v_54 : bool;
          if ((v_53 >= 0i)) {
            v_54 = (v_52.y < 0i);
          } else {
            v_54 = true;
          }
          var v_55 : bool;
          if (!(v_54)) {
            v_55 = (v_53 >= v_6);
          } else {
            v_55 = true;
          }
          var v_56 : bool;
          if (!(v_55)) {
            v_56 = (v_52.y >= v_7);
          } else {
            v_56 = true;
          }
          if (v_56) {
            v_51 = vec4<f32>();
            break;
          }
          v_51 = textureSampleLevel(previousState, previousStateSmp, ((vec2<f32>(v_52) + vec2<f32>(0.5f)) / v_8), 0.0f);
        }
      }
      let v_57 = v_51.x;
      let v_58 = v_25.x;
      let v_59 = (mix(mix(v_36, v_43, v_58), mix(v_50, v_57, v_58), v_25.y) * WaterHistoryFsUniforms.foamCoefficients.x);
      let v_60 = WaterHistoryFsUniforms.waveParameters[0i];
      let v_61 = v_60.xy;
      var v_62 : f32;
      if ((dot(v_61, v_61) > 0.0f)) {
        let v_63 = WaterHistoryFsUniforms.coastRect.z;
        let v_64 = (v_63 > 0.0f);
        var v_65 : vec2<f32>;
        var v_66 : vec2<f32>;
        var v_67 : vec2<f32>;
        if (v_64) {
          let v_68 = clamp(((v_13 - WaterHistoryFsUniforms.coastRect.xy) * v_63), vec2<f32>(), vec2<f32>(46.99900054931640625f));
          let v_69 = vec2<u32>(v_68);
          let v_70 = fract(v_68);
          let v_71 = ((v_69.y * 48u) + v_69.x);
          let v_72 = (WaterHistoryFsUniforms.coastNodes[(v_71 / 8u)][((v_71 / 2u) % 4u)] >> ((16u * (v_71 % 2u)) & 31u));
          let v_73 = (vec2<f32>(f32((v_72 & 255u)), f32(((v_72 >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
          let v_74 = (v_69 + vec2<u32>(1u, 0u));
          let v_75 = ((v_74.y * 48u) + v_74.x);
          let v_76 = (WaterHistoryFsUniforms.coastNodes[(v_75 / 8u)][((v_75 / 2u) % 4u)] >> ((16u * (v_75 % 2u)) & 31u));
          let v_77 = (vec2<f32>(f32((v_76 & 255u)), f32(((v_76 >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
          let v_78 = (v_69 + vec2<u32>(0u, 1u));
          let v_79 = ((v_78.y * 48u) + v_78.x);
          let v_80 = (WaterHistoryFsUniforms.coastNodes[(v_79 / 8u)][((v_79 / 2u) % 4u)] >> ((16u * (v_79 % 2u)) & 31u));
          let v_81 = (vec2<f32>(f32((v_80 & 255u)), f32(((v_80 >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
          let v_82 = (v_69 + vec2<u32>(1u));
          let v_83 = ((v_82.y * 48u) + v_82.x);
          let v_84 = (WaterHistoryFsUniforms.coastNodes[(v_83 / 8u)][((v_83 / 2u) % 4u)] >> ((16u * (v_83 % 2u)) & 31u));
          let v_85 = (vec2<f32>(f32((v_84 & 255u)), f32(((v_84 >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
          let v_86 = v_70.x;
          let v_87 = vec2<f32>(v_86, v_86);
          let v_88 = v_70.y;
          let v_89 = vec2<f32>(v_88, v_88);
          let v_90 = mix(mix(v_73, v_77, v_87), mix(v_81, v_85, v_87), v_89);
          let v_91 = (mix((v_77 - v_73), (v_85 - v_81), v_89) * v_63);
          v_65 = (mix((v_81 - v_73), (v_85 - v_77), v_87) * v_63);
          v_66 = v_91;
          v_67 = v_90;
        } else {
          v_65 = vec2<f32>();
          v_66 = vec2<f32>();
          v_67 = vec2<f32>(1.0f, 0.0f);
        }
        let v_92 = v_67;
        let v_93 = v_66;
        let v_94 = v_65;
        let v_95 = WaterHistoryFsUniforms.coastRect.w;
        let v_96 = cos(v_95);
        let v_97 = sin(v_95);
        let v_98 = vec2<f32>(v_96, v_97);
        let v_99 = v_92.y;
        let v_100 = (v_13 + (v_98 * v_99));
        var v_101 : vec3<f32>;
        {
          var v_102 : vec3<f32>;
          v_102 = vec3<f32>();
          var v_103 : i32;
          v_103 = 0i;
          loop {
            var v_104 : vec3<f32>;
            let v_105 = v_103;
            let v_106 = v_102;
            if ((v_105 < 10i)) {
              let v_107 = WaterHistoryFsUniforms.waveParameters[v_105];
              let v_108 = v_107.z;
              if ((v_108 == 0.0f)) {
                v_104 = v_106;
                continue;
              }
              let v_109 = v_107.xy;
              let v_110 = (dot(v_109, v_100) - v_107.w);
              let v_111 = sin(v_110);
              let v_112 = (length(v_109) * v_108);
              let v_113 = (v_109 * ((v_108 * cos(v_110)) * (1.0f + ((2.0f * v_112) * v_111))));
              v_104 = (v_106 + vec3<f32>((v_108 * (v_111 + (v_112 * ((v_111 * v_111) - 0.5f)))), v_113.x, v_113.y));
              continue;
            } else {
              v_101 = v_106;
              break;
            }

            continuing {
              v_102 = v_104;
              v_103 = (v_105 + 1i);
            }
          }
        }
        let v_114 = v_101;
        let v_115 = vec2<f32>(v_93.y, v_94.y);
        let v_116 = v_114.yz;
        let v_117 = v_92.x;
        let v_118 = vec2<f32>(v_93.x, v_94.x);
        let v_119 = v_114.x;
        let v_120 = (v_119 * v_117);
        var v_121 : vec3<f32> = vec3<f32>(v_114.x, (((((v_116 + (v_115 * dot(v_116, v_98)))).xy * v_117) + (v_118 * v_119))).xy);
        v_121.x = v_120;
        let v_122 = v_121;
        let v_123 = clamp(((v_117 - 0.20000000298023223877f) * 2.08333325386047363281f), 0.0f, 1.0f);
        let v_124 = ((v_123 * v_123) * (3.0f - (2.0f * v_123)));
        var v_125 : bool;
        if ((v_123 > 0.0f)) {
          v_125 = (v_123 < 1.0f);
        } else {
          v_125 = false;
        }
        var v_126 : f32;
        if (v_125) {
          v_126 = (((6.0f * v_123) * (1.0f - v_123)) * 2.08333325386047363281f);
        } else {
          v_126 = 0.0f;
        }
        let v_127 = v_126;
        let v_128 = clamp((v_99 * 0.40000000596046447754f), 0.0f, 1.0f);
        let v_129 = ((v_128 * v_128) * (3.0f - (2.0f * v_128)));
        var v_130 : bool;
        if ((v_128 > 0.0f)) {
          v_130 = (v_128 < 1.0f);
        } else {
          v_130 = false;
        }
        var v_131 : f32;
        if (v_130) {
          v_131 = (((6.0f * v_128) * (1.0f - v_128)) * 0.40000000596046447754f);
        } else {
          v_131 = 0.0f;
        }
        let v_132 = v_131;
        let v_133 = (v_124 * v_129);
        var v_134 : vec3<f32>;
        if ((v_133 > 0.0f)) {
          let v_135 = vec2<f32>((-1.0f * v_60.x), (-1.0f * v_60.y));
          let v_136 = (v_60.z * 0.18000000715255737305f);
          let v_137 = ((dot(v_135, v_100) - v_60.w) + 1.10000002384185791016f);
          let v_138 = (v_136 * sin(v_137));
          let v_139 = (v_135 * (v_136 * cos(v_137)));
          let v_140 = WaterHistoryFsUniforms.waveParameters[3i];
          let v_141 = v_140.x;
          let v_142 = v_140.y;
          let v_143 = vec2<f32>(((-0.92718398571014404297f * v_141) - (0.37460699677467346191f * v_142)), ((0.37460699677467346191f * v_141) + (-0.92718398571014404297f * v_142)));
          let v_144 = (v_140.z * 0.28000000119209289551f);
          let v_145 = ((dot(v_143, v_100) - v_140.w) + 2.5f);
          let v_146 = (v_144 * sin(v_145));
          let v_147 = (v_143 * (v_144 * cos(v_145)));
          let v_148 = WaterHistoryFsUniforms.waveParameters[5i];
          let v_149 = v_148.x;
          let v_150 = v_148.y;
          let v_151 = vec2<f32>(((-0.90630799531936645508f * v_149) - (-0.42261800169944763184f * v_150)), ((-0.42261800169944763184f * v_149) + (-0.90630799531936645508f * v_150)));
          let v_152 = (v_148.z * 0.37999999523162841797f);
          let v_153 = ((dot(v_151, v_100) - v_148.w) + 4.0f);
          let v_154 = (v_152 * sin(v_153));
          let v_155 = (v_151 * (v_152 * cos(v_153)));
          let v_156 = WaterHistoryFsUniforms.waveParameters[7i];
          let v_157 = v_156.x;
          let v_158 = v_156.y;
          let v_159 = vec2<f32>(((-0.97029602527618408203f * v_157) - (0.24192200601100921631f * v_158)), ((0.24192200601100921631f * v_157) + (-0.97029602527618408203f * v_158)));
          let v_160 = (v_156.z * 0.55000001192092895508f);
          let v_161 = ((dot(v_159, v_100) - v_156.w) + 0.69999998807907104492f);
          let v_162 = (v_160 * sin(v_161));
          let v_163 = (v_159 * (v_160 * cos(v_161)));
          let v_164 = (((vec3<f32>(v_138, v_139.x, v_139.y) + vec3<f32>(v_146, v_147.x, v_147.y)) + vec3<f32>(v_154, v_155.x, v_155.y)) + vec3<f32>(v_162, v_163.x, v_163.y));
          let v_165 = v_164.yz;
          let v_166 = (v_165 + (v_115 * dot(v_165, v_98)));
          let v_167 = v_164.x;
          var v_168 : vec3<f32> = v_122;
          v_168.x = (v_120 + (v_133 * v_167));
          let v_169 = v_168;
          v_134 = vec3<f32>(v_169.x, ((v_169.yz + ((v_166.xy * v_133) + (((v_118 * (v_127 * v_129)) + (v_115 * (v_124 * v_132))) * v_167)))).xy);
        } else {
          v_134 = v_122;
        }
        let v_170 = v_134;
        let v_171 = WaterHistoryFsUniforms.fillValue;
        var v_172 : f32;
        var v_173 : bool;
        switch(0u) {
          default: {
            let v_174 = dot(v_170.yz, v_98);
            let v_175 = v_171.x;
            let v_176 = v_171.y;
            let v_177 = cos(v_175);
            let v_178 = sin(v_175);
            let v_179 = vec2<f32>(dot(v_13, vec2<f32>(v_177, v_178)), dot(v_13, vec2<f32>(-(v_178), v_177)));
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
            let v_192 = (v_176 - v_175);
            let v_193 = (abs(v_192) > 0.00009999999747378752f);
            var v_194 : f32;
            var v_195 : f32;
            if (v_193) {
              let v_196 = clamp(((v_95 - v_175) / v_192), 0.0f, 1.0f);
              let v_197 = cos(v_176);
              let v_198 = sin(v_176);
              let v_199 = vec2<f32>(dot(v_13, vec2<f32>(v_197, v_198)), dot(v_13, vec2<f32>(-(v_198), v_197)));
              let v_200 = (v_199 * vec2<f32>(0.69999998807907104492f, 0.37000000476837158203f));
              let v_201 = floor(v_200);
              let v_202 = fract(v_200);
              let v_203 = ((v_202 * v_202) * (vec2<f32>(3.0f) - (v_202 * 2.0f)));
              let v_204 = v_203.x;
              let v_205 = mix(v_185, mix(mix(fract((sin(dot(v_201, vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_201 + vec2<f32>(1.0f, 0.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_204), mix(fract((sin(dot((v_201 + vec2<f32>(0.0f, 1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_201 + vec2<f32>(1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_204), v_203.y), v_196);
              let v_206 = (v_199 * vec2<f32>(3.09999990463256835938f, 1.79999995231628417969f));
              let v_207 = floor(v_206);
              let v_208 = fract(v_206);
              let v_209 = ((v_208 * v_208) * (vec2<f32>(3.0f) - (v_208 * 2.0f)));
              let v_210 = v_209.x;
              v_194 = mix(v_191, mix(mix(fract((sin(dot(v_207, vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_207 + vec2<f32>(1.0f, 0.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_210), mix(fract((sin(dot((v_207 + vec2<f32>(0.0f, 1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_207 + vec2<f32>(1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_210), v_209.y), v_196);
              v_195 = v_205;
            } else {
              v_194 = v_191;
              v_195 = v_185;
            }
            let v_211 = v_195;
            let v_212 = v_194;
            let v_213 = smoothstep(0.17000000178813934326f, 0.38999998569488525391f, ((0.18000000715255737305f * (v_211 - 0.5f)) - v_174));
            let v_214 = smoothstep(0.30000001192092895508f, 0.77999997138977050781f, ((0.55000001192092895508f * v_211) + (0.44999998807907104492f * v_212)));
            let v_215 = ((smoothstep(0.60000002384185791016f, 1.70000004768371582031f, v_170.x) * v_213) * v_214);
            let v_216 = (v_63 <= 0.0f);
            if (v_216) {
              v_172 = v_215;
              v_173 = v_216;
              break;
            }
            var v_217 : vec2<f32>;
            if (v_64) {
              let v_218 = clamp(((v_13 - WaterHistoryFsUniforms.coastRect.xy) * v_63), vec2<f32>(), vec2<f32>(46.99900054931640625f));
              let v_219 = vec2<u32>(v_218);
              let v_220 = fract(v_218);
              let v_221 = ((v_219.y * 48u) + v_219.x);
              let v_222 = (vec2<f32>(0.0f, f32((((WaterHistoryFsUniforms.coastNodes[(v_221 / 8u)][((v_221 / 2u) % 4u)] >> ((16u * (v_221 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
              let v_223 = (v_219 + vec2<u32>(1u, 0u));
              let v_224 = ((v_223.y * 48u) + v_223.x);
              let v_225 = (vec2<f32>(0.0f, f32((((WaterHistoryFsUniforms.coastNodes[(v_224 / 8u)][((v_224 / 2u) % 4u)] >> ((16u * (v_224 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
              let v_226 = (v_219 + vec2<u32>(0u, 1u));
              let v_227 = ((v_226.y * 48u) + v_226.x);
              let v_228 = (vec2<f32>(0.0f, f32((((WaterHistoryFsUniforms.coastNodes[(v_227 / 8u)][((v_227 / 2u) % 4u)] >> ((16u * (v_227 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
              let v_229 = (v_219 + vec2<u32>(1u));
              let v_230 = ((v_229.y * 48u) + v_229.x);
              let v_231 = (vec2<f32>(0.0f, f32((((WaterHistoryFsUniforms.coastNodes[(v_230 / 8u)][((v_230 / 2u) % 4u)] >> ((16u * (v_230 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
              let v_232 = v_220.x;
              let v_233 = vec2<f32>(v_232, v_232);
              let v_234 = v_220.y;
              v_217 = mix(mix(v_222, v_225, v_233), mix(v_228, v_231, v_233), vec2<f32>(v_234, v_234));
            } else {
              v_217 = vec2<f32>(1.0f, 0.0f);
            }
            if ((v_217.y <= 0.25f)) {
              v_172 = v_215;
              v_173 = v_216;
              break;
            }
            var v_235 : f32;
            switch(0u) {
              default: {
                if (v_216) {
                  v_235 = 1.0f;
                  break;
                }
                var v_236 : vec2<f32>;
                if (v_64) {
                  let v_237 = clamp(((v_13 - WaterHistoryFsUniforms.coastRect.xy) * v_63), vec2<f32>(), vec2<f32>(46.99900054931640625f));
                  let v_238 = vec2<u32>(v_237);
                  let v_239 = fract(v_237);
                  let v_240 = ((v_238.y * 48u) + v_238.x);
                  let v_241 = (vec2<f32>(f32(((WaterHistoryFsUniforms.coastNodes[(v_240 / 8u)][((v_240 / 2u) % 4u)] >> ((16u * (v_240 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                  let v_242 = (v_238 + vec2<u32>(1u, 0u));
                  let v_243 = ((v_242.y * 48u) + v_242.x);
                  let v_244 = (vec2<f32>(f32(((WaterHistoryFsUniforms.coastNodes[(v_243 / 8u)][((v_243 / 2u) % 4u)] >> ((16u * (v_243 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                  let v_245 = (v_238 + vec2<u32>(0u, 1u));
                  let v_246 = ((v_245.y * 48u) + v_245.x);
                  let v_247 = (vec2<f32>(f32(((WaterHistoryFsUniforms.coastNodes[(v_246 / 8u)][((v_246 / 2u) % 4u)] >> ((16u * (v_246 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                  let v_248 = (v_238 + vec2<u32>(1u));
                  let v_249 = ((v_248.y * 48u) + v_248.x);
                  let v_250 = (vec2<f32>(f32(((WaterHistoryFsUniforms.coastNodes[(v_249 / 8u)][((v_249 / 2u) % 4u)] >> ((16u * (v_249 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                  let v_251 = v_239.x;
                  let v_252 = vec2<f32>(v_251, v_251);
                  let v_253 = v_239.y;
                  v_236 = mix(mix(v_241, v_244, v_252), mix(v_247, v_250, v_252), vec2<f32>(v_253, v_253));
                } else {
                  v_236 = vec2<f32>(1.0f, 0.0f);
                }
                let v_254 = v_236;
                var v_255 : vec2<f32>;
                if (v_64) {
                  let v_256 = clamp((((v_13 - (v_98 * 18.0f)) - WaterHistoryFsUniforms.coastRect.xy) * v_63), vec2<f32>(), vec2<f32>(46.99900054931640625f));
                  let v_257 = vec2<u32>(v_256);
                  let v_258 = fract(v_256);
                  let v_259 = ((v_257.y * 48u) + v_257.x);
                  let v_260 = (vec2<f32>(f32(((WaterHistoryFsUniforms.coastNodes[(v_259 / 8u)][((v_259 / 2u) % 4u)] >> ((16u * (v_259 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                  let v_261 = (v_257 + vec2<u32>(1u, 0u));
                  let v_262 = ((v_261.y * 48u) + v_261.x);
                  let v_263 = (vec2<f32>(f32(((WaterHistoryFsUniforms.coastNodes[(v_262 / 8u)][((v_262 / 2u) % 4u)] >> ((16u * (v_262 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                  let v_264 = (v_257 + vec2<u32>(0u, 1u));
                  let v_265 = ((v_264.y * 48u) + v_264.x);
                  let v_266 = (vec2<f32>(f32(((WaterHistoryFsUniforms.coastNodes[(v_265 / 8u)][((v_265 / 2u) % 4u)] >> ((16u * (v_265 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                  let v_267 = (v_257 + vec2<u32>(1u));
                  let v_268 = ((v_267.y * 48u) + v_267.x);
                  let v_269 = (vec2<f32>(f32(((WaterHistoryFsUniforms.coastNodes[(v_268 / 8u)][((v_268 / 2u) % 4u)] >> ((16u * (v_268 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                  let v_270 = v_258.x;
                  let v_271 = vec2<f32>(v_270, v_270);
                  let v_272 = v_258.y;
                  v_255 = mix(mix(v_260, v_263, v_271), mix(v_266, v_269, v_271), vec2<f32>(v_272, v_272));
                } else {
                  v_255 = vec2<f32>(1.0f, 0.0f);
                }
                let v_273 = v_255;
                var v_274 : vec2<f32>;
                if (v_64) {
                  let v_275 = clamp((((v_13 - (v_98 * 30.0f)) - WaterHistoryFsUniforms.coastRect.xy) * v_63), vec2<f32>(), vec2<f32>(46.99900054931640625f));
                  let v_276 = vec2<u32>(v_275);
                  let v_277 = fract(v_275);
                  let v_278 = ((v_276.y * 48u) + v_276.x);
                  let v_279 = (vec2<f32>(f32(((WaterHistoryFsUniforms.coastNodes[(v_278 / 8u)][((v_278 / 2u) % 4u)] >> ((16u * (v_278 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                  let v_280 = (v_276 + vec2<u32>(1u, 0u));
                  let v_281 = ((v_280.y * 48u) + v_280.x);
                  let v_282 = (vec2<f32>(f32(((WaterHistoryFsUniforms.coastNodes[(v_281 / 8u)][((v_281 / 2u) % 4u)] >> ((16u * (v_281 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                  let v_283 = (v_276 + vec2<u32>(0u, 1u));
                  let v_284 = ((v_283.y * 48u) + v_283.x);
                  let v_285 = (vec2<f32>(f32(((WaterHistoryFsUniforms.coastNodes[(v_284 / 8u)][((v_284 / 2u) % 4u)] >> ((16u * (v_284 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                  let v_286 = (v_276 + vec2<u32>(1u));
                  let v_287 = ((v_286.y * 48u) + v_286.x);
                  let v_288 = (vec2<f32>(f32(((WaterHistoryFsUniforms.coastNodes[(v_287 / 8u)][((v_287 / 2u) % 4u)] >> ((16u * (v_287 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                  let v_289 = v_277.x;
                  let v_290 = vec2<f32>(v_289, v_289);
                  let v_291 = v_277.y;
                  v_274 = mix(mix(v_279, v_282, v_290), mix(v_285, v_288, v_290), vec2<f32>(v_291, v_291));
                } else {
                  v_274 = vec2<f32>(1.0f, 0.0f);
                }
                let v_292 = v_274;
                let v_293 = (smoothstep(0.10000000149011611938f, 0.41999998688697814941f, v_273.x) * smoothstep(0.34999999403953552246f, 0.80000001192092895508f, v_292.x));
                v_235 = max(smoothstep(0.28000000119209289551f, 0.72000002861022949219f, v_254.x), v_293);
              }
            }
            let v_294 = v_235;
            if ((v_294 <= 0.00499999988824129105f)) {
              v_172 = v_215;
              v_173 = v_216;
              break;
            }
            var v_295 : vec2<f32>;
            var v_296 : vec2<f32>;
            var v_297 : vec2<f32>;
            if (v_64) {
              let v_298 = clamp(((v_13 - WaterHistoryFsUniforms.coastRect.xy) * v_63), vec2<f32>(), vec2<f32>(46.99900054931640625f));
              let v_299 = vec2<u32>(v_298);
              let v_300 = fract(v_298);
              let v_301 = ((v_299.y * 48u) + v_299.x);
              let v_302 = (vec2<f32>(0.0f, f32((((WaterHistoryFsUniforms.coastNodes[(v_301 / 8u)][((v_301 / 2u) % 4u)] >> ((16u * (v_301 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
              let v_303 = (v_299 + vec2<u32>(1u, 0u));
              let v_304 = ((v_303.y * 48u) + v_303.x);
              let v_305 = (vec2<f32>(0.0f, f32((((WaterHistoryFsUniforms.coastNodes[(v_304 / 8u)][((v_304 / 2u) % 4u)] >> ((16u * (v_304 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
              let v_306 = (v_299 + vec2<u32>(0u, 1u));
              let v_307 = ((v_306.y * 48u) + v_306.x);
              let v_308 = (vec2<f32>(0.0f, f32((((WaterHistoryFsUniforms.coastNodes[(v_307 / 8u)][((v_307 / 2u) % 4u)] >> ((16u * (v_307 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
              let v_309 = (v_299 + vec2<u32>(1u));
              let v_310 = ((v_309.y * 48u) + v_309.x);
              let v_311 = (vec2<f32>(0.0f, f32((((WaterHistoryFsUniforms.coastNodes[(v_310 / 8u)][((v_310 / 2u) % 4u)] >> ((16u * (v_310 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
              let v_312 = v_300.x;
              let v_313 = vec2<f32>(v_312, v_312);
              let v_314 = v_300.y;
              let v_315 = vec2<f32>(v_314, v_314);
              let v_316 = mix(mix(v_302, v_305, v_313), mix(v_308, v_311, v_313), v_315);
              let v_317 = (mix((v_305 - v_302), (v_311 - v_308), v_315) * v_63);
              v_295 = (mix((v_308 - v_302), (v_311 - v_305), v_313) * v_63);
              v_296 = v_317;
              v_297 = v_316;
            } else {
              v_295 = vec2<f32>();
              v_296 = vec2<f32>();
              v_297 = vec2<f32>(1.0f, 0.0f);
            }
            let v_318 = v_297;
            let v_319 = v_296;
            let v_320 = v_295;
            let v_321 = v_318.y;
            var v_322 : vec3<f32>;
            {
              var v_323 : vec3<f32>;
              v_323 = vec3<f32>();
              var v_324 : i32;
              v_324 = 0i;
              loop {
                var v_325 : vec3<f32>;
                let v_326 = v_324;
                let v_327 = v_323;
                if ((v_326 < 10i)) {
                  let v_328 = WaterHistoryFsUniforms.waveParameters[v_326];
                  let v_329 = v_328.z;
                  if ((v_329 == 0.0f)) {
                    v_325 = v_327;
                    continue;
                  }
                  let v_330 = v_328.xy;
                  let v_331 = (dot(v_330, (v_13 + (v_98 * v_321))) - v_328.w);
                  let v_332 = sin(v_331);
                  let v_333 = (length(v_330) * v_329);
                  let v_334 = (v_330 * ((v_329 * cos(v_331)) * (1.0f + ((2.0f * v_333) * v_332))));
                  v_325 = (v_327 + vec3<f32>((v_329 * (v_332 + (v_333 * ((v_332 * v_332) - 0.5f)))), v_334.x, v_334.y));
                  continue;
                } else {
                  v_322 = v_327;
                  break;
                }

                continuing {
                  v_323 = v_325;
                  v_324 = (v_326 + 1i);
                }
              }
            }
            let v_335 = v_322;
            let v_336 = v_335.yz;
            let v_337 = dot(((v_336 + (vec2<f32>(v_319.y, v_320.y) * dot(v_336, v_98)))).xy, v_98);
            let v_338 = (v_179 * vec2<f32>(0.85000002384185791016f, 0.41999998688697814941f));
            let v_339 = floor(v_338);
            let v_340 = fract(v_338);
            let v_341 = ((v_340 * v_340) * (vec2<f32>(3.0f) - (v_340 * 2.0f)));
            let v_342 = v_341.x;
            let v_343 = mix(mix(fract((sin(dot(v_339, vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_339 + vec2<f32>(1.0f, 0.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_342), mix(fract((sin(dot((v_339 + vec2<f32>(0.0f, 1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_339 + vec2<f32>(1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_342), v_341.y);
            let v_344 = (v_179 * vec2<f32>(3.59999990463256835938f, 2.20000004768371582031f));
            let v_345 = floor(v_344);
            let v_346 = fract(v_344);
            let v_347 = ((v_346 * v_346) * (vec2<f32>(3.0f) - (v_346 * 2.0f)));
            let v_348 = v_347.x;
            let v_349 = mix(mix(fract((sin(dot(v_345, vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_345 + vec2<f32>(1.0f, 0.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_348), mix(fract((sin(dot((v_345 + vec2<f32>(0.0f, 1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_345 + vec2<f32>(1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_348), v_347.y);
            var v_350 : f32;
            var v_351 : f32;
            if (v_193) {
              let v_352 = clamp(((v_95 - v_175) / v_192), 0.0f, 1.0f);
              let v_353 = cos(v_176);
              let v_354 = sin(v_176);
              let v_355 = vec2<f32>(dot(v_13, vec2<f32>(v_353, v_354)), dot(v_13, vec2<f32>(-(v_354), v_353)));
              let v_356 = (v_355 * vec2<f32>(0.85000002384185791016f, 0.41999998688697814941f));
              let v_357 = floor(v_356);
              let v_358 = fract(v_356);
              let v_359 = ((v_358 * v_358) * (vec2<f32>(3.0f) - (v_358 * 2.0f)));
              let v_360 = v_359.x;
              let v_361 = mix(v_343, mix(mix(fract((sin(dot(v_357, vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_357 + vec2<f32>(1.0f, 0.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_360), mix(fract((sin(dot((v_357 + vec2<f32>(0.0f, 1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_357 + vec2<f32>(1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_360), v_359.y), v_352);
              let v_362 = (v_355 * vec2<f32>(3.59999990463256835938f, 2.20000004768371582031f));
              let v_363 = floor(v_362);
              let v_364 = fract(v_362);
              let v_365 = ((v_364 * v_364) * (vec2<f32>(3.0f) - (v_364 * 2.0f)));
              let v_366 = v_365.x;
              v_350 = mix(v_349, mix(mix(fract((sin(dot(v_363, vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_363 + vec2<f32>(1.0f, 0.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_366), mix(fract((sin(dot((v_363 + vec2<f32>(0.0f, 1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_363 + vec2<f32>(1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_366), v_365.y), v_352);
              v_351 = v_361;
            } else {
              v_350 = v_349;
              v_351 = v_343;
            }
            let v_367 = v_351;
            let v_368 = smoothstep(0.23999999463558197021f, 0.74000000953674316406f, ((0.55000001192092895508f * v_367) + (0.44999998807907104492f * v_350)));
            let v_369 = (smoothstep(0.34999999403953552246f, 4.19999980926513671875f, v_321) * v_294);
            let v_370 = (v_367 - 0.5f);
            let v_371 = smoothstep(0.09000000357627868652f, 0.30000001192092895508f, ((0.15999999642372131348f * v_370) - v_337));
            let v_372 = v_335.x;
            v_172 = max(v_215, max((((v_369 * v_371) * smoothstep(0.21999999880790710449f, 1.04999995231628417969f, v_372)) * v_368), ((((smoothstep(3.79999995231628417969f, 4.94999980926513671875f, v_321) * v_294) * smoothstep(-0.28000000119209289551f, 0.55000001192092895508f, (v_372 + (0.23999999463558197021f * v_370)))) * v_368) * 0.89999997615814208984f)));
            v_173 = v_216;
          }
        }
        let v_373 = v_173;
        let v_374 = max(v_59, v_172);
        var v_375 : f32;
        if (v_64) {
          let v_376 = vec2<f32>(-(v_97), v_96);
          let v_377 = (v_98 * 2.0f);
          let v_378 = (v_9 + vec2<i32>(round(v_377)));
          var v_379 : bool;
          switch(0u) {
            default: {
              let v_380 = v_378.x;
              var v_381 : bool;
              if ((v_380 >= 0i)) {
                v_381 = (v_378.y < 0i);
              } else {
                v_381 = true;
              }
              var v_382 : bool;
              if (!(v_381)) {
                v_382 = (v_380 >= v_6);
              } else {
                v_382 = true;
              }
              var v_383 : bool;
              if (!(v_382)) {
                v_383 = (v_378.y >= v_7);
              } else {
                v_383 = true;
              }
              if (v_383) {
                v_379 = false;
                break;
              }
              v_379 = (textureSampleLevel(waterMask, waterMaskSmp, ((vec2<f32>(v_378) + vec2<f32>(0.5f)) / v_8), 0.0f).x <= 0.5f);
            }
          }
          var v_384 : bool;
          if (!(v_379)) {
            let v_385 = (v_9 + vec2<i32>(round((v_98 * 4.0f))));
            var v_386 : bool;
            switch(0u) {
              default: {
                let v_387 = v_385.x;
                var v_388 : bool;
                if ((v_387 >= 0i)) {
                  v_388 = (v_385.y < 0i);
                } else {
                  v_388 = true;
                }
                var v_389 : bool;
                if (!(v_388)) {
                  v_389 = (v_387 >= v_6);
                } else {
                  v_389 = true;
                }
                var v_390 : bool;
                if (!(v_389)) {
                  v_390 = (v_385.y >= v_7);
                } else {
                  v_390 = true;
                }
                if (v_390) {
                  v_386 = false;
                  break;
                }
                v_386 = (textureSampleLevel(waterMask, waterMaskSmp, ((vec2<f32>(v_385) + vec2<f32>(0.5f)) / v_8), 0.0f).x <= 0.5f);
              }
            }
            v_384 = v_386;
          } else {
            v_384 = true;
          }
          var v_391 : bool;
          if (!(v_384)) {
            let v_392 = (v_9 + vec2<i32>(round((v_377 + (v_376 * 2.0f)))));
            var v_393 : bool;
            switch(0u) {
              default: {
                let v_394 = v_392.x;
                var v_395 : bool;
                if ((v_394 >= 0i)) {
                  v_395 = (v_392.y < 0i);
                } else {
                  v_395 = true;
                }
                var v_396 : bool;
                if (!(v_395)) {
                  v_396 = (v_394 >= v_6);
                } else {
                  v_396 = true;
                }
                var v_397 : bool;
                if (!(v_396)) {
                  v_397 = (v_392.y >= v_7);
                } else {
                  v_397 = true;
                }
                if (v_397) {
                  v_393 = false;
                  break;
                }
                v_393 = (textureSampleLevel(waterMask, waterMaskSmp, ((vec2<f32>(v_392) + vec2<f32>(0.5f)) / v_8), 0.0f).x <= 0.5f);
              }
            }
            v_391 = v_393;
          } else {
            v_391 = true;
          }
          var v_398 : bool;
          if (!(v_391)) {
            let v_399 = (v_9 + vec2<i32>(round((v_377 - (v_376 * 2.0f)))));
            var v_400 : bool;
            switch(0u) {
              default: {
                let v_401 = v_399.x;
                var v_402 : bool;
                if ((v_401 >= 0i)) {
                  v_402 = (v_399.y < 0i);
                } else {
                  v_402 = true;
                }
                var v_403 : bool;
                if (!(v_402)) {
                  v_403 = (v_401 >= v_6);
                } else {
                  v_403 = true;
                }
                var v_404 : bool;
                if (!(v_403)) {
                  v_404 = (v_399.y >= v_7);
                } else {
                  v_404 = true;
                }
                if (v_404) {
                  v_400 = false;
                  break;
                }
                v_400 = (textureSampleLevel(waterMask, waterMaskSmp, ((vec2<f32>(v_399) + vec2<f32>(0.5f)) / v_8), 0.0f).x <= 0.5f);
              }
            }
            v_398 = v_400;
          } else {
            v_398 = true;
          }
          let v_405 = v_398;
          var v_406 : bool;
          if (!(v_405)) {
            let v_407 = (v_9 + vec2<i32>(round((v_98 * 8.0f))));
            var v_408 : bool;
            switch(0u) {
              default: {
                let v_409 = v_407.x;
                var v_410 : bool;
                if ((v_409 >= 0i)) {
                  v_410 = (v_407.y < 0i);
                } else {
                  v_410 = true;
                }
                var v_411 : bool;
                if (!(v_410)) {
                  v_411 = (v_409 >= v_6);
                } else {
                  v_411 = true;
                }
                var v_412 : bool;
                if (!(v_411)) {
                  v_412 = (v_407.y >= v_7);
                } else {
                  v_412 = true;
                }
                if (v_412) {
                  v_408 = false;
                  break;
                }
                v_408 = (textureSampleLevel(waterMask, waterMaskSmp, ((vec2<f32>(v_407) + vec2<f32>(0.5f)) / v_8), 0.0f).x <= 0.5f);
              }
            }
            v_406 = v_408;
          } else {
            v_406 = true;
          }
          var v_413 : bool;
          if (!(v_406)) {
            let v_414 = (v_9 + vec2<i32>(round((v_98 * 13.0f))));
            var v_415 : bool;
            switch(0u) {
              default: {
                let v_416 = v_414.x;
                var v_417 : bool;
                if ((v_416 >= 0i)) {
                  v_417 = (v_414.y < 0i);
                } else {
                  v_417 = true;
                }
                var v_418 : bool;
                if (!(v_417)) {
                  v_418 = (v_416 >= v_6);
                } else {
                  v_418 = true;
                }
                var v_419 : bool;
                if (!(v_418)) {
                  v_419 = (v_414.y >= v_7);
                } else {
                  v_419 = true;
                }
                if (v_419) {
                  v_415 = false;
                  break;
                }
                v_415 = (textureSampleLevel(waterMask, waterMaskSmp, ((vec2<f32>(v_414) + vec2<f32>(0.5f)) / v_8), 0.0f).x <= 0.5f);
              }
            }
            v_413 = v_415;
          } else {
            v_413 = true;
          }
          let v_420 = v_413;
          let v_421 = (v_9 - vec2<i32>(round((v_98 * 4.0f))));
          var v_422 : bool;
          switch(0u) {
            default: {
              let v_423 = v_421.x;
              var v_424 : bool;
              if ((v_423 >= 0i)) {
                v_424 = (v_421.y < 0i);
              } else {
                v_424 = true;
              }
              var v_425 : bool;
              if (!(v_424)) {
                v_425 = (v_423 >= v_6);
              } else {
                v_425 = true;
              }
              var v_426 : bool;
              if (!(v_425)) {
                v_426 = (v_421.y >= v_7);
              } else {
                v_426 = true;
              }
              if (v_426) {
                v_422 = false;
                break;
              }
              v_422 = (textureSampleLevel(waterMask, waterMaskSmp, ((vec2<f32>(v_421) + vec2<f32>(0.5f)) / v_8), 0.0f).x <= 0.5f);
            }
          }
          var v_427 : bool;
          if (!(v_422)) {
            let v_428 = (v_9 - vec2<i32>(round((v_98 * 10.0f))));
            var v_429 : bool;
            switch(0u) {
              default: {
                let v_430 = v_428.x;
                var v_431 : bool;
                if ((v_430 >= 0i)) {
                  v_431 = (v_428.y < 0i);
                } else {
                  v_431 = true;
                }
                var v_432 : bool;
                if (!(v_431)) {
                  v_432 = (v_430 >= v_6);
                } else {
                  v_432 = true;
                }
                var v_433 : bool;
                if (!(v_432)) {
                  v_433 = (v_428.y >= v_7);
                } else {
                  v_433 = true;
                }
                if (v_433) {
                  v_429 = false;
                  break;
                }
                v_429 = (textureSampleLevel(waterMask, waterMaskSmp, ((vec2<f32>(v_428) + vec2<f32>(0.5f)) / v_8), 0.0f).x <= 0.5f);
              }
            }
            v_427 = !(v_429);
          } else {
            v_427 = false;
          }
          var v_434 : f32;
          if (select(false, v_427, v_420)) {
            var v_435 : f32;
            switch(0u) {
              default: {
                if (v_373) {
                  v_435 = 1.0f;
                  break;
                }
                var v_436 : vec2<f32>;
                if (v_64) {
                  let v_437 = clamp(((v_13 - WaterHistoryFsUniforms.coastRect.xy) * v_63), vec2<f32>(), vec2<f32>(46.99900054931640625f));
                  let v_438 = vec2<u32>(v_437);
                  let v_439 = fract(v_437);
                  let v_440 = ((v_438.y * 48u) + v_438.x);
                  let v_441 = (vec2<f32>(f32(((WaterHistoryFsUniforms.coastNodes[(v_440 / 8u)][((v_440 / 2u) % 4u)] >> ((16u * (v_440 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                  let v_442 = (v_438 + vec2<u32>(1u, 0u));
                  let v_443 = ((v_442.y * 48u) + v_442.x);
                  let v_444 = (vec2<f32>(f32(((WaterHistoryFsUniforms.coastNodes[(v_443 / 8u)][((v_443 / 2u) % 4u)] >> ((16u * (v_443 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                  let v_445 = (v_438 + vec2<u32>(0u, 1u));
                  let v_446 = ((v_445.y * 48u) + v_445.x);
                  let v_447 = (vec2<f32>(f32(((WaterHistoryFsUniforms.coastNodes[(v_446 / 8u)][((v_446 / 2u) % 4u)] >> ((16u * (v_446 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                  let v_448 = (v_438 + vec2<u32>(1u));
                  let v_449 = ((v_448.y * 48u) + v_448.x);
                  let v_450 = (vec2<f32>(f32(((WaterHistoryFsUniforms.coastNodes[(v_449 / 8u)][((v_449 / 2u) % 4u)] >> ((16u * (v_449 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                  let v_451 = v_439.x;
                  let v_452 = vec2<f32>(v_451, v_451);
                  let v_453 = v_439.y;
                  v_436 = mix(mix(v_441, v_444, v_452), mix(v_447, v_450, v_452), vec2<f32>(v_453, v_453));
                } else {
                  v_436 = vec2<f32>(1.0f, 0.0f);
                }
                let v_454 = v_436;
                var v_455 : vec2<f32>;
                if (v_64) {
                  let v_456 = clamp((((v_13 - (v_98 * 18.0f)) - WaterHistoryFsUniforms.coastRect.xy) * v_63), vec2<f32>(), vec2<f32>(46.99900054931640625f));
                  let v_457 = vec2<u32>(v_456);
                  let v_458 = fract(v_456);
                  let v_459 = ((v_457.y * 48u) + v_457.x);
                  let v_460 = (vec2<f32>(f32(((WaterHistoryFsUniforms.coastNodes[(v_459 / 8u)][((v_459 / 2u) % 4u)] >> ((16u * (v_459 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                  let v_461 = (v_457 + vec2<u32>(1u, 0u));
                  let v_462 = ((v_461.y * 48u) + v_461.x);
                  let v_463 = (vec2<f32>(f32(((WaterHistoryFsUniforms.coastNodes[(v_462 / 8u)][((v_462 / 2u) % 4u)] >> ((16u * (v_462 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                  let v_464 = (v_457 + vec2<u32>(0u, 1u));
                  let v_465 = ((v_464.y * 48u) + v_464.x);
                  let v_466 = (vec2<f32>(f32(((WaterHistoryFsUniforms.coastNodes[(v_465 / 8u)][((v_465 / 2u) % 4u)] >> ((16u * (v_465 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                  let v_467 = (v_457 + vec2<u32>(1u));
                  let v_468 = ((v_467.y * 48u) + v_467.x);
                  let v_469 = (vec2<f32>(f32(((WaterHistoryFsUniforms.coastNodes[(v_468 / 8u)][((v_468 / 2u) % 4u)] >> ((16u * (v_468 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                  let v_470 = v_458.x;
                  let v_471 = vec2<f32>(v_470, v_470);
                  let v_472 = v_458.y;
                  v_455 = mix(mix(v_460, v_463, v_471), mix(v_466, v_469, v_471), vec2<f32>(v_472, v_472));
                } else {
                  v_455 = vec2<f32>(1.0f, 0.0f);
                }
                let v_473 = v_455;
                var v_474 : vec2<f32>;
                if (v_64) {
                  let v_475 = clamp((((v_13 - (v_98 * 30.0f)) - WaterHistoryFsUniforms.coastRect.xy) * v_63), vec2<f32>(), vec2<f32>(46.99900054931640625f));
                  let v_476 = vec2<u32>(v_475);
                  let v_477 = fract(v_475);
                  let v_478 = ((v_476.y * 48u) + v_476.x);
                  let v_479 = (vec2<f32>(f32(((WaterHistoryFsUniforms.coastNodes[(v_478 / 8u)][((v_478 / 2u) % 4u)] >> ((16u * (v_478 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                  let v_480 = (v_476 + vec2<u32>(1u, 0u));
                  let v_481 = ((v_480.y * 48u) + v_480.x);
                  let v_482 = (vec2<f32>(f32(((WaterHistoryFsUniforms.coastNodes[(v_481 / 8u)][((v_481 / 2u) % 4u)] >> ((16u * (v_481 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                  let v_483 = (v_476 + vec2<u32>(0u, 1u));
                  let v_484 = ((v_483.y * 48u) + v_483.x);
                  let v_485 = (vec2<f32>(f32(((WaterHistoryFsUniforms.coastNodes[(v_484 / 8u)][((v_484 / 2u) % 4u)] >> ((16u * (v_484 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                  let v_486 = (v_476 + vec2<u32>(1u));
                  let v_487 = ((v_486.y * 48u) + v_486.x);
                  let v_488 = (vec2<f32>(f32(((WaterHistoryFsUniforms.coastNodes[(v_487 / 8u)][((v_487 / 2u) % 4u)] >> ((16u * (v_487 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                  let v_489 = v_477.x;
                  let v_490 = vec2<f32>(v_489, v_489);
                  let v_491 = v_477.y;
                  v_474 = mix(mix(v_479, v_482, v_490), mix(v_485, v_488, v_490), vec2<f32>(v_491, v_491));
                } else {
                  v_474 = vec2<f32>(1.0f, 0.0f);
                }
                let v_492 = v_474;
                let v_493 = (smoothstep(0.10000000149011611938f, 0.41999998688697814941f, v_473.x) * smoothstep(0.34999999403953552246f, 0.80000001192092895508f, v_492.x));
                v_435 = max(smoothstep(0.28000000119209289551f, 0.72000002861022949219f, v_454.x), v_493);
              }
            }
            let v_494 = v_435;
            var v_495 : f32;
            if ((v_494 > 0.00999999977648258209f)) {
              var v_496 : vec2<f32>;
              if (v_64) {
                let v_497 = clamp(((v_13 - WaterHistoryFsUniforms.coastRect.xy) * v_63), vec2<f32>(), vec2<f32>(46.99900054931640625f));
                let v_498 = vec2<u32>(v_497);
                let v_499 = fract(v_497);
                let v_500 = ((v_498.y * 48u) + v_498.x);
                let v_501 = (vec2<f32>(0.0f, f32((((WaterHistoryFsUniforms.coastNodes[(v_500 / 8u)][((v_500 / 2u) % 4u)] >> ((16u * (v_500 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                let v_502 = (v_498 + vec2<u32>(1u, 0u));
                let v_503 = ((v_502.y * 48u) + v_502.x);
                let v_504 = (vec2<f32>(0.0f, f32((((WaterHistoryFsUniforms.coastNodes[(v_503 / 8u)][((v_503 / 2u) % 4u)] >> ((16u * (v_503 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                let v_505 = (v_498 + vec2<u32>(0u, 1u));
                let v_506 = ((v_505.y * 48u) + v_505.x);
                let v_507 = (vec2<f32>(0.0f, f32((((WaterHistoryFsUniforms.coastNodes[(v_506 / 8u)][((v_506 / 2u) % 4u)] >> ((16u * (v_506 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                let v_508 = (v_498 + vec2<u32>(1u));
                let v_509 = ((v_508.y * 48u) + v_508.x);
                let v_510 = (vec2<f32>(0.0f, f32((((WaterHistoryFsUniforms.coastNodes[(v_509 / 8u)][((v_509 / 2u) % 4u)] >> ((16u * (v_509 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                let v_511 = v_499.x;
                let v_512 = vec2<f32>(v_511, v_511);
                let v_513 = v_499.y;
                v_496 = mix(mix(v_501, v_504, v_512), mix(v_507, v_510, v_512), vec2<f32>(v_513, v_513));
              } else {
                v_496 = vec2<f32>(1.0f, 0.0f);
              }
              let v_514 = (v_13 + (v_98 * v_496.y));
              var v_515 : vec3<f32>;
              {
                var v_516 : vec3<f32>;
                v_516 = vec3<f32>();
                var v_517 : i32;
                v_517 = 0i;
                loop {
                  var v_518 : vec3<f32>;
                  let v_519 = v_517;
                  let v_520 = v_516;
                  if ((v_519 < 10i)) {
                    let v_521 = WaterHistoryFsUniforms.waveParameters[v_519];
                    let v_522 = v_521.z;
                    if ((v_522 == 0.0f)) {
                      v_518 = v_520;
                      continue;
                    }
                    let v_523 = v_521.xy;
                    let v_524 = sin((dot(v_523, v_514) - v_521.w));
                    v_518 = (v_520 + vec3<f32>((v_522 * (v_524 + ((length(v_523) * v_522) * ((v_524 * v_524) - 0.5f)))), 0.0f, 0.0f));
                    continue;
                  } else {
                    v_515 = v_520;
                    break;
                  }

                  continuing {
                    v_516 = v_518;
                    v_517 = (v_519 + 1i);
                  }
                }
              }
              let v_525 = v_515;
              let v_526 = (v_13 * 0.55000001192092895508f);
              let v_527 = floor(v_526);
              let v_528 = fract(v_526);
              let v_529 = ((v_528 * v_528) * (vec2<f32>(3.0f) - (v_528 * 2.0f)));
              let v_530 = v_529.x;
              let v_531 = (0.60000002384185791016f * mix(mix(fract((sin(dot(v_527, vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_527 + vec2<f32>(1.0f, 0.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_530), mix(fract((sin(dot((v_527 + vec2<f32>(0.0f, 1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_527 + vec2<f32>(1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_530), v_529.y));
              let v_532 = ((v_13 * 1.89999997615814208984f) + vec2<f32>(11.30000019073486328125f));
              let v_533 = floor(v_532);
              let v_534 = fract(v_532);
              let v_535 = ((v_534 * v_534) * (vec2<f32>(3.0f) - (v_534 * 2.0f)));
              let v_536 = v_535.x;
              let v_537 = (v_531 + (0.40000000596046447754f * mix(mix(fract((sin(dot(v_533, vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_533 + vec2<f32>(1.0f, 0.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_536), mix(fract((sin(dot((v_533 + vec2<f32>(0.0f, 1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_533 + vec2<f32>(1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_536), v_535.y)));
              let v_538 = smoothstep(-0.34999999403953552246f, 0.5f, (v_525.x + (0.30000001192092895508f * (v_537 - 0.5f))));
              var v_539 : f32;
              if (v_405) {
                v_539 = (0.30000001192092895508f + (0.69999998807907104492f * v_538));
              } else {
                v_539 = (0.85000002384185791016f * v_538);
              }
              v_495 = max(v_374, ((v_539 * v_494) * smoothstep(0.21999999880790710449f, 0.69999998807907104492f, v_537)));
            } else {
              v_495 = v_374;
            }
            v_434 = v_495;
          } else {
            v_434 = v_374;
          }
          v_375 = v_434;
        } else {
          v_375 = v_374;
        }
        v_62 = v_375;
      } else {
        v_62 = v_59;
      }
      let v_540 = v_62;
      let v_541 = WaterHistoryFsUniforms.stampRect.z;
      var v_542 : f32;
      var v_543 : f32;
      if ((v_541 > 0.0f)) {
        let v_544 = ((v_13 - WaterHistoryFsUniforms.stampRect.xy) * v_541);
        let v_545 = v_544.x;
        let v_546 = WaterHistoryFsUniforms.stampRect.w;
        var v_547 : bool;
        if ((v_545 >= v_546)) {
          v_547 = (v_544.y >= v_546);
        } else {
          v_547 = false;
        }
        var v_548 : bool;
        if (v_547) {
          v_548 = (v_545 <= (1.0f - v_546));
        } else {
          v_548 = false;
        }
        var v_549 : bool;
        if (v_548) {
          v_549 = (v_544.y <= (1.0f - v_546));
        } else {
          v_549 = false;
        }
        var v_550 : f32;
        var v_551 : f32;
        if (v_549) {
          let v_552 = textureSampleLevel(stampField, stampFieldSmp, v_544, 0.0f);
          let v_553 = v_552.x;
          let v_554 = (clamp(v_552.w, 0.0f, 1.0f) * clamp((v_553 * 3.33333325386047363281f), 0.0f, 1.0f));
          let v_555 = max(v_553, 0.0f);
          let v_556 = max(v_540, clamp((v_554 * WaterHistoryFsUniforms.foamCoefficients.y), 0.0f, 1.0f));
          v_550 = v_555;
          v_551 = v_556;
        } else {
          v_550 = 0.0f;
          v_551 = v_540;
        }
        let v_557 = v_551;
        v_542 = v_550;
        v_543 = v_557;
      } else {
        v_542 = 0.0f;
        v_543 = v_540;
      }
      let v_558 = v_543;
      let v_559 = v_542;
      var v_560 : vec4<f32>;
      switch(0u) {
        default: {
          let v_561 = (v_9 + v_35);
          let v_562 = v_561.x;
          var v_563 : bool;
          if ((v_562 >= 0i)) {
            v_563 = (v_561.y < 0i);
          } else {
            v_563 = true;
          }
          var v_564 : bool;
          if (!(v_563)) {
            v_564 = (v_562 >= v_6);
          } else {
            v_564 = true;
          }
          var v_565 : bool;
          if (!(v_564)) {
            v_565 = (v_561.y >= v_7);
          } else {
            v_565 = true;
          }
          if (v_565) {
            v_560 = vec4<f32>();
            break;
          }
          let v_566 = textureSampleLevel(previousState, previousStateSmp, ((vec2<f32>(v_561) + vec2<f32>(0.5f)) / v_8), 0.0f);
          var v_567 : vec4<f32>;
          if ((WaterHistoryFsUniforms.historyCounts.z != 0i)) {
            let v_568 = (2.00787401199340820312f * WaterHistoryFsUniforms.rippleCoefficients.z);
            var v_569 : vec4<f32> = vec4<f32>();
            v_569.y = ((v_566.y - 0.50196081399917602539f) * v_568);
            var v_570 : vec4<f32> = v_569;
            v_570.z = ((v_566.z - 0.50196081399917602539f) * v_568);
            v_567 = v_570;
          } else {
            v_567 = v_566;
          }
          v_560 = v_567;
        }
      }
      let v_571 = v_560;
      var v_572 : vec4<f32>;
      switch(0u) {
        default: {
          let v_573 = ((v_9 + vec2<i32>(1i, 0i)) + v_35);
          let v_574 = v_573.x;
          var v_575 : bool;
          if ((v_574 >= 0i)) {
            v_575 = (v_573.y < 0i);
          } else {
            v_575 = true;
          }
          var v_576 : bool;
          if (!(v_575)) {
            v_576 = (v_574 >= v_6);
          } else {
            v_576 = true;
          }
          var v_577 : bool;
          if (!(v_576)) {
            v_577 = (v_573.y >= v_7);
          } else {
            v_577 = true;
          }
          if (v_577) {
            v_572 = vec4<f32>();
            break;
          }
          let v_578 = textureSampleLevel(previousState, previousStateSmp, ((vec2<f32>(v_573) + vec2<f32>(0.5f)) / v_8), 0.0f);
          var v_579 : vec4<f32>;
          if ((WaterHistoryFsUniforms.historyCounts.z != 0i)) {
            var v_580 : vec4<f32> = vec4<f32>();
            v_580.y = ((v_578.y - 0.50196081399917602539f) * (2.00787401199340820312f * WaterHistoryFsUniforms.rippleCoefficients.z));
            v_579 = v_580;
          } else {
            v_579 = v_578;
          }
          v_572 = v_579;
        }
      }
      let v_581 = v_572.y;
      var v_582 : vec4<f32>;
      switch(0u) {
        default: {
          let v_583 = ((v_9 - vec2<i32>(1i, 0i)) + v_35);
          let v_584 = v_583.x;
          var v_585 : bool;
          if ((v_584 >= 0i)) {
            v_585 = (v_583.y < 0i);
          } else {
            v_585 = true;
          }
          var v_586 : bool;
          if (!(v_585)) {
            v_586 = (v_584 >= v_6);
          } else {
            v_586 = true;
          }
          var v_587 : bool;
          if (!(v_586)) {
            v_587 = (v_583.y >= v_7);
          } else {
            v_587 = true;
          }
          if (v_587) {
            v_582 = vec4<f32>();
            break;
          }
          let v_588 = textureSampleLevel(previousState, previousStateSmp, ((vec2<f32>(v_583) + vec2<f32>(0.5f)) / v_8), 0.0f);
          var v_589 : vec4<f32>;
          if ((WaterHistoryFsUniforms.historyCounts.z != 0i)) {
            var v_590 : vec4<f32> = vec4<f32>();
            v_590.y = ((v_588.y - 0.50196081399917602539f) * (2.00787401199340820312f * WaterHistoryFsUniforms.rippleCoefficients.z));
            v_589 = v_590;
          } else {
            v_589 = v_588;
          }
          v_582 = v_589;
        }
      }
      let v_591 = (v_581 + v_582.y);
      var v_592 : vec4<f32>;
      switch(0u) {
        default: {
          let v_593 = ((v_9 + vec2<i32>(0i, 1i)) + v_35);
          let v_594 = v_593.x;
          var v_595 : bool;
          if ((v_594 >= 0i)) {
            v_595 = (v_593.y < 0i);
          } else {
            v_595 = true;
          }
          var v_596 : bool;
          if (!(v_595)) {
            v_596 = (v_594 >= v_6);
          } else {
            v_596 = true;
          }
          var v_597 : bool;
          if (!(v_596)) {
            v_597 = (v_593.y >= v_7);
          } else {
            v_597 = true;
          }
          if (v_597) {
            v_592 = vec4<f32>();
            break;
          }
          let v_598 = textureSampleLevel(previousState, previousStateSmp, ((vec2<f32>(v_593) + vec2<f32>(0.5f)) / v_8), 0.0f);
          var v_599 : vec4<f32>;
          if ((WaterHistoryFsUniforms.historyCounts.z != 0i)) {
            var v_600 : vec4<f32> = vec4<f32>();
            v_600.y = ((v_598.y - 0.50196081399917602539f) * (2.00787401199340820312f * WaterHistoryFsUniforms.rippleCoefficients.z));
            v_599 = v_600;
          } else {
            v_599 = v_598;
          }
          v_592 = v_599;
        }
      }
      let v_601 = (v_591 + v_592.y);
      var v_602 : vec4<f32>;
      switch(0u) {
        default: {
          let v_603 = ((v_9 - vec2<i32>(0i, 1i)) + v_35);
          let v_604 = v_603.x;
          var v_605 : bool;
          if ((v_604 >= 0i)) {
            v_605 = (v_603.y < 0i);
          } else {
            v_605 = true;
          }
          var v_606 : bool;
          if (!(v_605)) {
            v_606 = (v_604 >= v_6);
          } else {
            v_606 = true;
          }
          var v_607 : bool;
          if (!(v_606)) {
            v_607 = (v_603.y >= v_7);
          } else {
            v_607 = true;
          }
          if (v_607) {
            v_602 = vec4<f32>();
            break;
          }
          let v_608 = textureSampleLevel(previousState, previousStateSmp, ((vec2<f32>(v_603) + vec2<f32>(0.5f)) / v_8), 0.0f);
          var v_609 : vec4<f32>;
          if ((WaterHistoryFsUniforms.historyCounts.z != 0i)) {
            var v_610 : vec4<f32> = vec4<f32>();
            v_610.y = ((v_608.y - 0.50196081399917602539f) * (2.00787401199340820312f * WaterHistoryFsUniforms.rippleCoefficients.z));
            v_609 = v_610;
          } else {
            v_609 = v_608;
          }
          v_602 = v_609;
        }
      }
      let v_611 = v_571.y;
      let v_612 = ((v_601 + v_602.y) - (4.0f * v_611));
      let v_613 = ((((2.0f * v_611) - v_571.z) + (WaterHistoryFsUniforms.rippleCoefficients.x * v_612)) * WaterHistoryFsUniforms.rippleCoefficients.y);
      var v_614 : f32;
      {
        var v_615 : f32;
        v_615 = v_613;
        var v_616 : i32;
        v_616 = 0i;
        loop {
          var v_617 : f32;
          let v_618 = v_616;
          let v_619 = v_615;
          if ((v_618 < 16i)) {
            if ((v_618 >= WaterHistoryFsUniforms.historyCounts.x)) {
              v_614 = v_619;
              break;
            }
            let v_620 = (distance(v_13, WaterHistoryFsUniforms.sources[v_618].xy) / WaterHistoryFsUniforms.sources[v_618].z);
            var v_621 : f32;
            if ((v_620 < 1.0f)) {
              v_621 = (v_619 + (WaterHistoryFsUniforms.sources[v_618].w * (1.0f - (v_620 * v_620))));
            } else {
              v_621 = v_619;
            }
            v_617 = v_621;
            continue;
          } else {
            v_614 = v_619;
            break;
          }

          continuing {
            v_615 = v_617;
            v_616 = (v_618 + 1i);
          }
        }
      }
      let v_622 = v_614;
      let v_623 = WaterHistoryFsUniforms.rain.w;
      var v_624 : bool;
      if ((v_623 > 0.0f)) {
        v_624 = (distance(v_13, WaterHistoryFsUniforms.rain.xy) < WaterHistoryFsUniforms.rain.z);
      } else {
        v_624 = false;
      }
      var v_625 : f32;
      if (v_624) {
        let v_626 = vec2<i32>(floor((v_13 / vec2<f32>(v_12, v_12))));
        let v_627 = WaterHistoryFsUniforms.historyParams.w;
        let v_628 = (((bitcast<u32>(v_626.x) * 1664525u) ^ (bitcast<u32>(v_626.y) * 22695477u)) ^ (bitcast<u32>(v_627) * 2654435761u));
        let v_629 = ((v_628 ^ (v_628 >> 16u)) * 2146121005u);
        let v_630 = ((v_629 ^ (v_629 >> 15u)) * 2221713035u);
        var v_631 : f32;
        if ((f32(((v_630 ^ (v_630 >> 16u)) & 16777215u)) < (v_623 * 16777216.0f))) {
          v_631 = (v_622 + WaterHistoryFsUniforms.rippleCoefficients.w);
        } else {
          v_631 = v_622;
        }
        v_625 = v_631;
      } else {
        v_625 = v_622;
      }
      let v_632 = v_625;
      let v_633 = WaterHistoryFsUniforms.rippleCoefficients.z;
      let v_634 = clamp(v_632, -(v_633), v_633);
      let v_635 = WaterHistoryFsUniforms.historyOrigin.w;
      var v_636 : bool;
      if ((v_635 > 0.0f)) {
        let v_637 = (v_9 + vec2<i32>(2i, 0i));
        var v_638 : bool;
        switch(0u) {
          default: {
            let v_639 = v_637.x;
            var v_640 : bool;
            if ((v_639 >= 0i)) {
              v_640 = (v_637.y < 0i);
            } else {
              v_640 = true;
            }
            var v_641 : bool;
            if (!(v_640)) {
              v_641 = (v_639 >= v_6);
            } else {
              v_641 = true;
            }
            var v_642 : bool;
            if (!(v_641)) {
              v_642 = (v_637.y >= v_7);
            } else {
              v_642 = true;
            }
            if (v_642) {
              v_638 = false;
              break;
            }
            v_638 = (textureSampleLevel(waterMask, waterMaskSmp, ((vec2<f32>(v_637) + vec2<f32>(0.5f)) / v_8), 0.0f).x <= 0.5f);
          }
        }
        var v_643 : bool;
        if (!(v_638)) {
          let v_644 = (v_9 - vec2<i32>(2i, 0i));
          var v_645 : bool;
          switch(0u) {
            default: {
              let v_646 = v_644.x;
              var v_647 : bool;
              if ((v_646 >= 0i)) {
                v_647 = (v_644.y < 0i);
              } else {
                v_647 = true;
              }
              var v_648 : bool;
              if (!(v_647)) {
                v_648 = (v_646 >= v_6);
              } else {
                v_648 = true;
              }
              var v_649 : bool;
              if (!(v_648)) {
                v_649 = (v_644.y >= v_7);
              } else {
                v_649 = true;
              }
              if (v_649) {
                v_645 = false;
                break;
              }
              v_645 = (textureSampleLevel(waterMask, waterMaskSmp, ((vec2<f32>(v_644) + vec2<f32>(0.5f)) / v_8), 0.0f).x <= 0.5f);
            }
          }
          v_643 = v_645;
        } else {
          v_643 = true;
        }
        var v_650 : bool;
        if (!(v_643)) {
          let v_651 = (v_9 + vec2<i32>(0i, 2i));
          var v_652 : bool;
          switch(0u) {
            default: {
              let v_653 = v_651.x;
              var v_654 : bool;
              if ((v_653 >= 0i)) {
                v_654 = (v_651.y < 0i);
              } else {
                v_654 = true;
              }
              var v_655 : bool;
              if (!(v_654)) {
                v_655 = (v_653 >= v_6);
              } else {
                v_655 = true;
              }
              var v_656 : bool;
              if (!(v_655)) {
                v_656 = (v_651.y >= v_7);
              } else {
                v_656 = true;
              }
              if (v_656) {
                v_652 = false;
                break;
              }
              v_652 = (textureSampleLevel(waterMask, waterMaskSmp, ((vec2<f32>(v_651) + vec2<f32>(0.5f)) / v_8), 0.0f).x <= 0.5f);
            }
          }
          v_650 = v_652;
        } else {
          v_650 = true;
        }
        var v_657 : bool;
        if (!(v_650)) {
          let v_658 = (v_9 - vec2<i32>(0i, 2i));
          var v_659 : bool;
          switch(0u) {
            default: {
              let v_660 = v_658.x;
              var v_661 : bool;
              if ((v_660 >= 0i)) {
                v_661 = (v_658.y < 0i);
              } else {
                v_661 = true;
              }
              var v_662 : bool;
              if (!(v_661)) {
                v_662 = (v_660 >= v_6);
              } else {
                v_662 = true;
              }
              var v_663 : bool;
              if (!(v_662)) {
                v_663 = (v_658.y >= v_7);
              } else {
                v_663 = true;
              }
              if (v_663) {
                v_659 = false;
                break;
              }
              v_659 = (textureSampleLevel(waterMask, waterMaskSmp, ((vec2<f32>(v_658) + vec2<f32>(0.5f)) / v_8), 0.0f).x <= 0.5f);
            }
          }
          v_657 = v_659;
        } else {
          v_657 = true;
        }
        v_636 = v_657;
      } else {
        v_636 = false;
      }
      var v_664 : f32;
      if (v_636) {
        v_664 = max(v_558, (smoothstep(0.05000000074505805969f, 0.20000000298023223877f, v_559) * v_635));
      } else {
        v_664 = v_558;
      }
      let v_665 = v_664;
      var v_666 : vec4<f32>;
      switch(0u) {
        default: {
          if ((WaterHistoryFsUniforms.historyCounts.z != 0i)) {
            let v_667 = max(v_633, 0.00000999999974737875f);
            v_666 = vec4<f32>(clamp(v_665, 0.0f, 1.0f), (0.50196081399917602539f + (clamp((v_634 / v_667), -1.0f, 1.0f) * 0.4980392158031463623f)), (0.50196081399917602539f + (clamp((v_611 / v_667), -1.0f, 1.0f) * 0.4980392158031463623f)), 0.0f);
            break;
          }
          v_666 = vec4<f32>(v_665, v_634, v_611, 0.0f);
        }
      }
      v_2 = v_666;
    }
  }
  v = v_2;
}

@fragment
fn main(@builtin(position) v_668 : vec4<f32>) -> @location(0u) vec4<f32> {
  main_inner(v_668);
  return v;
}
