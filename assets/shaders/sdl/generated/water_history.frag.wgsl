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
            let v_215 = v_170.x;
            let v_216 = max(smoothstep(0.0f, 0.15000000596046447754f, (smoothstep(1.45000004768371582031f, 2.25f, v_215) * smoothstep(0.05999999865889549255f, 0.21999999880790710449f, -(v_174)))), ((smoothstep(0.60000002384185791016f, 1.70000004768371582031f, v_215) * v_213) * v_214));
            let v_217 = (v_63 <= 0.0f);
            if (v_217) {
              v_172 = v_216;
              v_173 = v_217;
              break;
            }
            var v_218 : vec2<f32>;
            if (v_64) {
              let v_219 = clamp(((v_13 - WaterHistoryFsUniforms.coastRect.xy) * v_63), vec2<f32>(), vec2<f32>(46.99900054931640625f));
              let v_220 = vec2<u32>(v_219);
              let v_221 = fract(v_219);
              let v_222 = ((v_220.y * 48u) + v_220.x);
              let v_223 = (vec2<f32>(0.0f, f32((((WaterHistoryFsUniforms.coastNodes[(v_222 / 8u)][((v_222 / 2u) % 4u)] >> ((16u * (v_222 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
              let v_224 = (v_220 + vec2<u32>(1u, 0u));
              let v_225 = ((v_224.y * 48u) + v_224.x);
              let v_226 = (vec2<f32>(0.0f, f32((((WaterHistoryFsUniforms.coastNodes[(v_225 / 8u)][((v_225 / 2u) % 4u)] >> ((16u * (v_225 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
              let v_227 = (v_220 + vec2<u32>(0u, 1u));
              let v_228 = ((v_227.y * 48u) + v_227.x);
              let v_229 = (vec2<f32>(0.0f, f32((((WaterHistoryFsUniforms.coastNodes[(v_228 / 8u)][((v_228 / 2u) % 4u)] >> ((16u * (v_228 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
              let v_230 = (v_220 + vec2<u32>(1u));
              let v_231 = ((v_230.y * 48u) + v_230.x);
              let v_232 = (vec2<f32>(0.0f, f32((((WaterHistoryFsUniforms.coastNodes[(v_231 / 8u)][((v_231 / 2u) % 4u)] >> ((16u * (v_231 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
              let v_233 = v_221.x;
              let v_234 = vec2<f32>(v_233, v_233);
              let v_235 = v_221.y;
              v_218 = mix(mix(v_223, v_226, v_234), mix(v_229, v_232, v_234), vec2<f32>(v_235, v_235));
            } else {
              v_218 = vec2<f32>(1.0f, 0.0f);
            }
            if ((v_218.y <= 0.25f)) {
              v_172 = v_216;
              v_173 = v_217;
              break;
            }
            var v_236 : f32;
            switch(0u) {
              default: {
                if (v_217) {
                  v_236 = 1.0f;
                  break;
                }
                var v_237 : vec2<f32>;
                if (v_64) {
                  let v_238 = clamp(((v_13 - WaterHistoryFsUniforms.coastRect.xy) * v_63), vec2<f32>(), vec2<f32>(46.99900054931640625f));
                  let v_239 = vec2<u32>(v_238);
                  let v_240 = fract(v_238);
                  let v_241 = ((v_239.y * 48u) + v_239.x);
                  let v_242 = (vec2<f32>(f32(((WaterHistoryFsUniforms.coastNodes[(v_241 / 8u)][((v_241 / 2u) % 4u)] >> ((16u * (v_241 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                  let v_243 = (v_239 + vec2<u32>(1u, 0u));
                  let v_244 = ((v_243.y * 48u) + v_243.x);
                  let v_245 = (vec2<f32>(f32(((WaterHistoryFsUniforms.coastNodes[(v_244 / 8u)][((v_244 / 2u) % 4u)] >> ((16u * (v_244 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                  let v_246 = (v_239 + vec2<u32>(0u, 1u));
                  let v_247 = ((v_246.y * 48u) + v_246.x);
                  let v_248 = (vec2<f32>(f32(((WaterHistoryFsUniforms.coastNodes[(v_247 / 8u)][((v_247 / 2u) % 4u)] >> ((16u * (v_247 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                  let v_249 = (v_239 + vec2<u32>(1u));
                  let v_250 = ((v_249.y * 48u) + v_249.x);
                  let v_251 = (vec2<f32>(f32(((WaterHistoryFsUniforms.coastNodes[(v_250 / 8u)][((v_250 / 2u) % 4u)] >> ((16u * (v_250 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                  let v_252 = v_240.x;
                  let v_253 = vec2<f32>(v_252, v_252);
                  let v_254 = v_240.y;
                  v_237 = mix(mix(v_242, v_245, v_253), mix(v_248, v_251, v_253), vec2<f32>(v_254, v_254));
                } else {
                  v_237 = vec2<f32>(1.0f, 0.0f);
                }
                let v_255 = v_237;
                var v_256 : vec2<f32>;
                if (v_64) {
                  let v_257 = clamp((((v_13 - (v_98 * 18.0f)) - WaterHistoryFsUniforms.coastRect.xy) * v_63), vec2<f32>(), vec2<f32>(46.99900054931640625f));
                  let v_258 = vec2<u32>(v_257);
                  let v_259 = fract(v_257);
                  let v_260 = ((v_258.y * 48u) + v_258.x);
                  let v_261 = (vec2<f32>(f32(((WaterHistoryFsUniforms.coastNodes[(v_260 / 8u)][((v_260 / 2u) % 4u)] >> ((16u * (v_260 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                  let v_262 = (v_258 + vec2<u32>(1u, 0u));
                  let v_263 = ((v_262.y * 48u) + v_262.x);
                  let v_264 = (vec2<f32>(f32(((WaterHistoryFsUniforms.coastNodes[(v_263 / 8u)][((v_263 / 2u) % 4u)] >> ((16u * (v_263 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                  let v_265 = (v_258 + vec2<u32>(0u, 1u));
                  let v_266 = ((v_265.y * 48u) + v_265.x);
                  let v_267 = (vec2<f32>(f32(((WaterHistoryFsUniforms.coastNodes[(v_266 / 8u)][((v_266 / 2u) % 4u)] >> ((16u * (v_266 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                  let v_268 = (v_258 + vec2<u32>(1u));
                  let v_269 = ((v_268.y * 48u) + v_268.x);
                  let v_270 = (vec2<f32>(f32(((WaterHistoryFsUniforms.coastNodes[(v_269 / 8u)][((v_269 / 2u) % 4u)] >> ((16u * (v_269 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                  let v_271 = v_259.x;
                  let v_272 = vec2<f32>(v_271, v_271);
                  let v_273 = v_259.y;
                  v_256 = mix(mix(v_261, v_264, v_272), mix(v_267, v_270, v_272), vec2<f32>(v_273, v_273));
                } else {
                  v_256 = vec2<f32>(1.0f, 0.0f);
                }
                let v_274 = v_256;
                var v_275 : vec2<f32>;
                if (v_64) {
                  let v_276 = clamp((((v_13 - (v_98 * 30.0f)) - WaterHistoryFsUniforms.coastRect.xy) * v_63), vec2<f32>(), vec2<f32>(46.99900054931640625f));
                  let v_277 = vec2<u32>(v_276);
                  let v_278 = fract(v_276);
                  let v_279 = ((v_277.y * 48u) + v_277.x);
                  let v_280 = (vec2<f32>(f32(((WaterHistoryFsUniforms.coastNodes[(v_279 / 8u)][((v_279 / 2u) % 4u)] >> ((16u * (v_279 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                  let v_281 = (v_277 + vec2<u32>(1u, 0u));
                  let v_282 = ((v_281.y * 48u) + v_281.x);
                  let v_283 = (vec2<f32>(f32(((WaterHistoryFsUniforms.coastNodes[(v_282 / 8u)][((v_282 / 2u) % 4u)] >> ((16u * (v_282 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                  let v_284 = (v_277 + vec2<u32>(0u, 1u));
                  let v_285 = ((v_284.y * 48u) + v_284.x);
                  let v_286 = (vec2<f32>(f32(((WaterHistoryFsUniforms.coastNodes[(v_285 / 8u)][((v_285 / 2u) % 4u)] >> ((16u * (v_285 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                  let v_287 = (v_277 + vec2<u32>(1u));
                  let v_288 = ((v_287.y * 48u) + v_287.x);
                  let v_289 = (vec2<f32>(f32(((WaterHistoryFsUniforms.coastNodes[(v_288 / 8u)][((v_288 / 2u) % 4u)] >> ((16u * (v_288 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                  let v_290 = v_278.x;
                  let v_291 = vec2<f32>(v_290, v_290);
                  let v_292 = v_278.y;
                  v_275 = mix(mix(v_280, v_283, v_291), mix(v_286, v_289, v_291), vec2<f32>(v_292, v_292));
                } else {
                  v_275 = vec2<f32>(1.0f, 0.0f);
                }
                let v_293 = v_275;
                let v_294 = (smoothstep(0.10000000149011611938f, 0.41999998688697814941f, v_274.x) * smoothstep(0.34999999403953552246f, 0.80000001192092895508f, v_293.x));
                v_236 = max(smoothstep(0.28000000119209289551f, 0.72000002861022949219f, v_255.x), v_294);
              }
            }
            let v_295 = v_236;
            if ((v_295 <= 0.00499999988824129105f)) {
              v_172 = v_216;
              v_173 = v_217;
              break;
            }
            var v_296 : vec2<f32>;
            var v_297 : vec2<f32>;
            var v_298 : vec2<f32>;
            if (v_64) {
              let v_299 = clamp(((v_13 - WaterHistoryFsUniforms.coastRect.xy) * v_63), vec2<f32>(), vec2<f32>(46.99900054931640625f));
              let v_300 = vec2<u32>(v_299);
              let v_301 = fract(v_299);
              let v_302 = ((v_300.y * 48u) + v_300.x);
              let v_303 = (vec2<f32>(0.0f, f32((((WaterHistoryFsUniforms.coastNodes[(v_302 / 8u)][((v_302 / 2u) % 4u)] >> ((16u * (v_302 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
              let v_304 = (v_300 + vec2<u32>(1u, 0u));
              let v_305 = ((v_304.y * 48u) + v_304.x);
              let v_306 = (vec2<f32>(0.0f, f32((((WaterHistoryFsUniforms.coastNodes[(v_305 / 8u)][((v_305 / 2u) % 4u)] >> ((16u * (v_305 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
              let v_307 = (v_300 + vec2<u32>(0u, 1u));
              let v_308 = ((v_307.y * 48u) + v_307.x);
              let v_309 = (vec2<f32>(0.0f, f32((((WaterHistoryFsUniforms.coastNodes[(v_308 / 8u)][((v_308 / 2u) % 4u)] >> ((16u * (v_308 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
              let v_310 = (v_300 + vec2<u32>(1u));
              let v_311 = ((v_310.y * 48u) + v_310.x);
              let v_312 = (vec2<f32>(0.0f, f32((((WaterHistoryFsUniforms.coastNodes[(v_311 / 8u)][((v_311 / 2u) % 4u)] >> ((16u * (v_311 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
              let v_313 = v_301.x;
              let v_314 = vec2<f32>(v_313, v_313);
              let v_315 = v_301.y;
              let v_316 = vec2<f32>(v_315, v_315);
              let v_317 = mix(mix(v_303, v_306, v_314), mix(v_309, v_312, v_314), v_316);
              let v_318 = (mix((v_306 - v_303), (v_312 - v_309), v_316) * v_63);
              v_296 = (mix((v_309 - v_303), (v_312 - v_306), v_314) * v_63);
              v_297 = v_318;
              v_298 = v_317;
            } else {
              v_296 = vec2<f32>();
              v_297 = vec2<f32>();
              v_298 = vec2<f32>(1.0f, 0.0f);
            }
            let v_319 = v_298;
            let v_320 = v_297;
            let v_321 = v_296;
            let v_322 = v_319.y;
            var v_323 : vec3<f32>;
            {
              var v_324 : vec3<f32>;
              v_324 = vec3<f32>();
              var v_325 : i32;
              v_325 = 0i;
              loop {
                var v_326 : vec3<f32>;
                let v_327 = v_325;
                let v_328 = v_324;
                if ((v_327 < 10i)) {
                  let v_329 = WaterHistoryFsUniforms.waveParameters[v_327];
                  let v_330 = v_329.z;
                  if ((v_330 == 0.0f)) {
                    v_326 = v_328;
                    continue;
                  }
                  let v_331 = v_329.xy;
                  let v_332 = (dot(v_331, (v_13 + (v_98 * v_322))) - v_329.w);
                  let v_333 = sin(v_332);
                  let v_334 = (length(v_331) * v_330);
                  let v_335 = (v_331 * ((v_330 * cos(v_332)) * (1.0f + ((2.0f * v_334) * v_333))));
                  v_326 = (v_328 + vec3<f32>((v_330 * (v_333 + (v_334 * ((v_333 * v_333) - 0.5f)))), v_335.x, v_335.y));
                  continue;
                } else {
                  v_323 = v_328;
                  break;
                }

                continuing {
                  v_324 = v_326;
                  v_325 = (v_327 + 1i);
                }
              }
            }
            let v_336 = v_323;
            let v_337 = v_336.yz;
            let v_338 = dot(((v_337 + (vec2<f32>(v_320.y, v_321.y) * dot(v_337, v_98)))).xy, v_98);
            let v_339 = (v_179 * vec2<f32>(0.85000002384185791016f, 0.41999998688697814941f));
            let v_340 = floor(v_339);
            let v_341 = fract(v_339);
            let v_342 = ((v_341 * v_341) * (vec2<f32>(3.0f) - (v_341 * 2.0f)));
            let v_343 = v_342.x;
            let v_344 = mix(mix(fract((sin(dot(v_340, vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_340 + vec2<f32>(1.0f, 0.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_343), mix(fract((sin(dot((v_340 + vec2<f32>(0.0f, 1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_340 + vec2<f32>(1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_343), v_342.y);
            let v_345 = (v_179 * vec2<f32>(3.59999990463256835938f, 2.20000004768371582031f));
            let v_346 = floor(v_345);
            let v_347 = fract(v_345);
            let v_348 = ((v_347 * v_347) * (vec2<f32>(3.0f) - (v_347 * 2.0f)));
            let v_349 = v_348.x;
            let v_350 = mix(mix(fract((sin(dot(v_346, vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_346 + vec2<f32>(1.0f, 0.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_349), mix(fract((sin(dot((v_346 + vec2<f32>(0.0f, 1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_346 + vec2<f32>(1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_349), v_348.y);
            var v_351 : f32;
            var v_352 : f32;
            if (v_193) {
              let v_353 = clamp(((v_95 - v_175) / v_192), 0.0f, 1.0f);
              let v_354 = cos(v_176);
              let v_355 = sin(v_176);
              let v_356 = vec2<f32>(dot(v_13, vec2<f32>(v_354, v_355)), dot(v_13, vec2<f32>(-(v_355), v_354)));
              let v_357 = (v_356 * vec2<f32>(0.85000002384185791016f, 0.41999998688697814941f));
              let v_358 = floor(v_357);
              let v_359 = fract(v_357);
              let v_360 = ((v_359 * v_359) * (vec2<f32>(3.0f) - (v_359 * 2.0f)));
              let v_361 = v_360.x;
              let v_362 = mix(v_344, mix(mix(fract((sin(dot(v_358, vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_358 + vec2<f32>(1.0f, 0.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_361), mix(fract((sin(dot((v_358 + vec2<f32>(0.0f, 1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_358 + vec2<f32>(1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_361), v_360.y), v_353);
              let v_363 = (v_356 * vec2<f32>(3.59999990463256835938f, 2.20000004768371582031f));
              let v_364 = floor(v_363);
              let v_365 = fract(v_363);
              let v_366 = ((v_365 * v_365) * (vec2<f32>(3.0f) - (v_365 * 2.0f)));
              let v_367 = v_366.x;
              v_351 = mix(v_350, mix(mix(fract((sin(dot(v_364, vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_364 + vec2<f32>(1.0f, 0.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_367), mix(fract((sin(dot((v_364 + vec2<f32>(0.0f, 1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_364 + vec2<f32>(1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_367), v_366.y), v_353);
              v_352 = v_362;
            } else {
              v_351 = v_350;
              v_352 = v_344;
            }
            let v_368 = v_352;
            let v_369 = smoothstep(0.23999999463558197021f, 0.74000000953674316406f, ((0.55000001192092895508f * v_368) + (0.44999998807907104492f * v_351)));
            let v_370 = (smoothstep(0.34999999403953552246f, 4.19999980926513671875f, v_322) * v_295);
            let v_371 = (v_368 - 0.5f);
            let v_372 = smoothstep(0.09000000357627868652f, 0.30000001192092895508f, ((0.15999999642372131348f * v_371) - v_338));
            let v_373 = v_336.x;
            v_172 = max(v_216, max((((v_370 * v_372) * smoothstep(0.21999999880790710449f, 1.04999995231628417969f, v_373)) * v_369), ((((smoothstep(3.79999995231628417969f, 4.94999980926513671875f, v_322) * v_295) * smoothstep(-0.28000000119209289551f, 0.55000001192092895508f, (v_373 + (0.23999999463558197021f * v_371)))) * v_369) * 0.89999997615814208984f)));
            v_173 = v_217;
          }
        }
        let v_374 = v_173;
        let v_375 = max(v_59, v_172);
        var v_376 : f32;
        if (v_64) {
          let v_377 = vec2<f32>(-(v_97), v_96);
          let v_378 = (v_98 * 2.0f);
          let v_379 = (v_9 + vec2<i32>(round(v_378)));
          var v_380 : bool;
          switch(0u) {
            default: {
              let v_381 = v_379.x;
              var v_382 : bool;
              if ((v_381 >= 0i)) {
                v_382 = (v_379.y < 0i);
              } else {
                v_382 = true;
              }
              var v_383 : bool;
              if (!(v_382)) {
                v_383 = (v_381 >= v_6);
              } else {
                v_383 = true;
              }
              var v_384 : bool;
              if (!(v_383)) {
                v_384 = (v_379.y >= v_7);
              } else {
                v_384 = true;
              }
              if (v_384) {
                v_380 = false;
                break;
              }
              v_380 = (textureSampleLevel(waterMask, waterMaskSmp, ((vec2<f32>(v_379) + vec2<f32>(0.5f)) / v_8), 0.0f).x <= 0.5f);
            }
          }
          var v_385 : bool;
          if (!(v_380)) {
            let v_386 = (v_9 + vec2<i32>(round((v_98 * 4.0f))));
            var v_387 : bool;
            switch(0u) {
              default: {
                let v_388 = v_386.x;
                var v_389 : bool;
                if ((v_388 >= 0i)) {
                  v_389 = (v_386.y < 0i);
                } else {
                  v_389 = true;
                }
                var v_390 : bool;
                if (!(v_389)) {
                  v_390 = (v_388 >= v_6);
                } else {
                  v_390 = true;
                }
                var v_391 : bool;
                if (!(v_390)) {
                  v_391 = (v_386.y >= v_7);
                } else {
                  v_391 = true;
                }
                if (v_391) {
                  v_387 = false;
                  break;
                }
                v_387 = (textureSampleLevel(waterMask, waterMaskSmp, ((vec2<f32>(v_386) + vec2<f32>(0.5f)) / v_8), 0.0f).x <= 0.5f);
              }
            }
            v_385 = v_387;
          } else {
            v_385 = true;
          }
          var v_392 : bool;
          if (!(v_385)) {
            let v_393 = (v_9 + vec2<i32>(round((v_378 + (v_377 * 2.0f)))));
            var v_394 : bool;
            switch(0u) {
              default: {
                let v_395 = v_393.x;
                var v_396 : bool;
                if ((v_395 >= 0i)) {
                  v_396 = (v_393.y < 0i);
                } else {
                  v_396 = true;
                }
                var v_397 : bool;
                if (!(v_396)) {
                  v_397 = (v_395 >= v_6);
                } else {
                  v_397 = true;
                }
                var v_398 : bool;
                if (!(v_397)) {
                  v_398 = (v_393.y >= v_7);
                } else {
                  v_398 = true;
                }
                if (v_398) {
                  v_394 = false;
                  break;
                }
                v_394 = (textureSampleLevel(waterMask, waterMaskSmp, ((vec2<f32>(v_393) + vec2<f32>(0.5f)) / v_8), 0.0f).x <= 0.5f);
              }
            }
            v_392 = v_394;
          } else {
            v_392 = true;
          }
          var v_399 : bool;
          if (!(v_392)) {
            let v_400 = (v_9 + vec2<i32>(round((v_378 - (v_377 * 2.0f)))));
            var v_401 : bool;
            switch(0u) {
              default: {
                let v_402 = v_400.x;
                var v_403 : bool;
                if ((v_402 >= 0i)) {
                  v_403 = (v_400.y < 0i);
                } else {
                  v_403 = true;
                }
                var v_404 : bool;
                if (!(v_403)) {
                  v_404 = (v_402 >= v_6);
                } else {
                  v_404 = true;
                }
                var v_405 : bool;
                if (!(v_404)) {
                  v_405 = (v_400.y >= v_7);
                } else {
                  v_405 = true;
                }
                if (v_405) {
                  v_401 = false;
                  break;
                }
                v_401 = (textureSampleLevel(waterMask, waterMaskSmp, ((vec2<f32>(v_400) + vec2<f32>(0.5f)) / v_8), 0.0f).x <= 0.5f);
              }
            }
            v_399 = v_401;
          } else {
            v_399 = true;
          }
          let v_406 = v_399;
          var v_407 : bool;
          if (!(v_406)) {
            let v_408 = (v_9 + vec2<i32>(round((v_98 * 8.0f))));
            var v_409 : bool;
            switch(0u) {
              default: {
                let v_410 = v_408.x;
                var v_411 : bool;
                if ((v_410 >= 0i)) {
                  v_411 = (v_408.y < 0i);
                } else {
                  v_411 = true;
                }
                var v_412 : bool;
                if (!(v_411)) {
                  v_412 = (v_410 >= v_6);
                } else {
                  v_412 = true;
                }
                var v_413 : bool;
                if (!(v_412)) {
                  v_413 = (v_408.y >= v_7);
                } else {
                  v_413 = true;
                }
                if (v_413) {
                  v_409 = false;
                  break;
                }
                v_409 = (textureSampleLevel(waterMask, waterMaskSmp, ((vec2<f32>(v_408) + vec2<f32>(0.5f)) / v_8), 0.0f).x <= 0.5f);
              }
            }
            v_407 = v_409;
          } else {
            v_407 = true;
          }
          var v_414 : bool;
          if (!(v_407)) {
            let v_415 = (v_9 + vec2<i32>(round((v_98 * 13.0f))));
            var v_416 : bool;
            switch(0u) {
              default: {
                let v_417 = v_415.x;
                var v_418 : bool;
                if ((v_417 >= 0i)) {
                  v_418 = (v_415.y < 0i);
                } else {
                  v_418 = true;
                }
                var v_419 : bool;
                if (!(v_418)) {
                  v_419 = (v_417 >= v_6);
                } else {
                  v_419 = true;
                }
                var v_420 : bool;
                if (!(v_419)) {
                  v_420 = (v_415.y >= v_7);
                } else {
                  v_420 = true;
                }
                if (v_420) {
                  v_416 = false;
                  break;
                }
                v_416 = (textureSampleLevel(waterMask, waterMaskSmp, ((vec2<f32>(v_415) + vec2<f32>(0.5f)) / v_8), 0.0f).x <= 0.5f);
              }
            }
            v_414 = v_416;
          } else {
            v_414 = true;
          }
          let v_421 = v_414;
          let v_422 = (v_9 - vec2<i32>(round((v_98 * 4.0f))));
          var v_423 : bool;
          switch(0u) {
            default: {
              let v_424 = v_422.x;
              var v_425 : bool;
              if ((v_424 >= 0i)) {
                v_425 = (v_422.y < 0i);
              } else {
                v_425 = true;
              }
              var v_426 : bool;
              if (!(v_425)) {
                v_426 = (v_424 >= v_6);
              } else {
                v_426 = true;
              }
              var v_427 : bool;
              if (!(v_426)) {
                v_427 = (v_422.y >= v_7);
              } else {
                v_427 = true;
              }
              if (v_427) {
                v_423 = false;
                break;
              }
              v_423 = (textureSampleLevel(waterMask, waterMaskSmp, ((vec2<f32>(v_422) + vec2<f32>(0.5f)) / v_8), 0.0f).x <= 0.5f);
            }
          }
          var v_428 : bool;
          if (!(v_423)) {
            let v_429 = (v_9 - vec2<i32>(round((v_98 * 10.0f))));
            var v_430 : bool;
            switch(0u) {
              default: {
                let v_431 = v_429.x;
                var v_432 : bool;
                if ((v_431 >= 0i)) {
                  v_432 = (v_429.y < 0i);
                } else {
                  v_432 = true;
                }
                var v_433 : bool;
                if (!(v_432)) {
                  v_433 = (v_431 >= v_6);
                } else {
                  v_433 = true;
                }
                var v_434 : bool;
                if (!(v_433)) {
                  v_434 = (v_429.y >= v_7);
                } else {
                  v_434 = true;
                }
                if (v_434) {
                  v_430 = false;
                  break;
                }
                v_430 = (textureSampleLevel(waterMask, waterMaskSmp, ((vec2<f32>(v_429) + vec2<f32>(0.5f)) / v_8), 0.0f).x <= 0.5f);
              }
            }
            v_428 = !(v_430);
          } else {
            v_428 = false;
          }
          var v_435 : f32;
          if (select(false, v_428, v_421)) {
            var v_436 : f32;
            switch(0u) {
              default: {
                if (v_374) {
                  v_436 = 1.0f;
                  break;
                }
                var v_437 : vec2<f32>;
                if (v_64) {
                  let v_438 = clamp(((v_13 - WaterHistoryFsUniforms.coastRect.xy) * v_63), vec2<f32>(), vec2<f32>(46.99900054931640625f));
                  let v_439 = vec2<u32>(v_438);
                  let v_440 = fract(v_438);
                  let v_441 = ((v_439.y * 48u) + v_439.x);
                  let v_442 = (vec2<f32>(f32(((WaterHistoryFsUniforms.coastNodes[(v_441 / 8u)][((v_441 / 2u) % 4u)] >> ((16u * (v_441 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                  let v_443 = (v_439 + vec2<u32>(1u, 0u));
                  let v_444 = ((v_443.y * 48u) + v_443.x);
                  let v_445 = (vec2<f32>(f32(((WaterHistoryFsUniforms.coastNodes[(v_444 / 8u)][((v_444 / 2u) % 4u)] >> ((16u * (v_444 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                  let v_446 = (v_439 + vec2<u32>(0u, 1u));
                  let v_447 = ((v_446.y * 48u) + v_446.x);
                  let v_448 = (vec2<f32>(f32(((WaterHistoryFsUniforms.coastNodes[(v_447 / 8u)][((v_447 / 2u) % 4u)] >> ((16u * (v_447 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                  let v_449 = (v_439 + vec2<u32>(1u));
                  let v_450 = ((v_449.y * 48u) + v_449.x);
                  let v_451 = (vec2<f32>(f32(((WaterHistoryFsUniforms.coastNodes[(v_450 / 8u)][((v_450 / 2u) % 4u)] >> ((16u * (v_450 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                  let v_452 = v_440.x;
                  let v_453 = vec2<f32>(v_452, v_452);
                  let v_454 = v_440.y;
                  v_437 = mix(mix(v_442, v_445, v_453), mix(v_448, v_451, v_453), vec2<f32>(v_454, v_454));
                } else {
                  v_437 = vec2<f32>(1.0f, 0.0f);
                }
                let v_455 = v_437;
                var v_456 : vec2<f32>;
                if (v_64) {
                  let v_457 = clamp((((v_13 - (v_98 * 18.0f)) - WaterHistoryFsUniforms.coastRect.xy) * v_63), vec2<f32>(), vec2<f32>(46.99900054931640625f));
                  let v_458 = vec2<u32>(v_457);
                  let v_459 = fract(v_457);
                  let v_460 = ((v_458.y * 48u) + v_458.x);
                  let v_461 = (vec2<f32>(f32(((WaterHistoryFsUniforms.coastNodes[(v_460 / 8u)][((v_460 / 2u) % 4u)] >> ((16u * (v_460 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                  let v_462 = (v_458 + vec2<u32>(1u, 0u));
                  let v_463 = ((v_462.y * 48u) + v_462.x);
                  let v_464 = (vec2<f32>(f32(((WaterHistoryFsUniforms.coastNodes[(v_463 / 8u)][((v_463 / 2u) % 4u)] >> ((16u * (v_463 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                  let v_465 = (v_458 + vec2<u32>(0u, 1u));
                  let v_466 = ((v_465.y * 48u) + v_465.x);
                  let v_467 = (vec2<f32>(f32(((WaterHistoryFsUniforms.coastNodes[(v_466 / 8u)][((v_466 / 2u) % 4u)] >> ((16u * (v_466 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                  let v_468 = (v_458 + vec2<u32>(1u));
                  let v_469 = ((v_468.y * 48u) + v_468.x);
                  let v_470 = (vec2<f32>(f32(((WaterHistoryFsUniforms.coastNodes[(v_469 / 8u)][((v_469 / 2u) % 4u)] >> ((16u * (v_469 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                  let v_471 = v_459.x;
                  let v_472 = vec2<f32>(v_471, v_471);
                  let v_473 = v_459.y;
                  v_456 = mix(mix(v_461, v_464, v_472), mix(v_467, v_470, v_472), vec2<f32>(v_473, v_473));
                } else {
                  v_456 = vec2<f32>(1.0f, 0.0f);
                }
                let v_474 = v_456;
                var v_475 : vec2<f32>;
                if (v_64) {
                  let v_476 = clamp((((v_13 - (v_98 * 30.0f)) - WaterHistoryFsUniforms.coastRect.xy) * v_63), vec2<f32>(), vec2<f32>(46.99900054931640625f));
                  let v_477 = vec2<u32>(v_476);
                  let v_478 = fract(v_476);
                  let v_479 = ((v_477.y * 48u) + v_477.x);
                  let v_480 = (vec2<f32>(f32(((WaterHistoryFsUniforms.coastNodes[(v_479 / 8u)][((v_479 / 2u) % 4u)] >> ((16u * (v_479 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                  let v_481 = (v_477 + vec2<u32>(1u, 0u));
                  let v_482 = ((v_481.y * 48u) + v_481.x);
                  let v_483 = (vec2<f32>(f32(((WaterHistoryFsUniforms.coastNodes[(v_482 / 8u)][((v_482 / 2u) % 4u)] >> ((16u * (v_482 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                  let v_484 = (v_477 + vec2<u32>(0u, 1u));
                  let v_485 = ((v_484.y * 48u) + v_484.x);
                  let v_486 = (vec2<f32>(f32(((WaterHistoryFsUniforms.coastNodes[(v_485 / 8u)][((v_485 / 2u) % 4u)] >> ((16u * (v_485 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                  let v_487 = (v_477 + vec2<u32>(1u));
                  let v_488 = ((v_487.y * 48u) + v_487.x);
                  let v_489 = (vec2<f32>(f32(((WaterHistoryFsUniforms.coastNodes[(v_488 / 8u)][((v_488 / 2u) % 4u)] >> ((16u * (v_488 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                  let v_490 = v_478.x;
                  let v_491 = vec2<f32>(v_490, v_490);
                  let v_492 = v_478.y;
                  v_475 = mix(mix(v_480, v_483, v_491), mix(v_486, v_489, v_491), vec2<f32>(v_492, v_492));
                } else {
                  v_475 = vec2<f32>(1.0f, 0.0f);
                }
                let v_493 = v_475;
                let v_494 = (smoothstep(0.10000000149011611938f, 0.41999998688697814941f, v_474.x) * smoothstep(0.34999999403953552246f, 0.80000001192092895508f, v_493.x));
                v_436 = max(smoothstep(0.28000000119209289551f, 0.72000002861022949219f, v_455.x), v_494);
              }
            }
            let v_495 = v_436;
            var v_496 : f32;
            if ((v_495 > 0.00999999977648258209f)) {
              var v_497 : vec2<f32>;
              if (v_64) {
                let v_498 = clamp(((v_13 - WaterHistoryFsUniforms.coastRect.xy) * v_63), vec2<f32>(), vec2<f32>(46.99900054931640625f));
                let v_499 = vec2<u32>(v_498);
                let v_500 = fract(v_498);
                let v_501 = ((v_499.y * 48u) + v_499.x);
                let v_502 = (vec2<f32>(0.0f, f32((((WaterHistoryFsUniforms.coastNodes[(v_501 / 8u)][((v_501 / 2u) % 4u)] >> ((16u * (v_501 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                let v_503 = (v_499 + vec2<u32>(1u, 0u));
                let v_504 = ((v_503.y * 48u) + v_503.x);
                let v_505 = (vec2<f32>(0.0f, f32((((WaterHistoryFsUniforms.coastNodes[(v_504 / 8u)][((v_504 / 2u) % 4u)] >> ((16u * (v_504 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                let v_506 = (v_499 + vec2<u32>(0u, 1u));
                let v_507 = ((v_506.y * 48u) + v_506.x);
                let v_508 = (vec2<f32>(0.0f, f32((((WaterHistoryFsUniforms.coastNodes[(v_507 / 8u)][((v_507 / 2u) % 4u)] >> ((16u * (v_507 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                let v_509 = (v_499 + vec2<u32>(1u));
                let v_510 = ((v_509.y * 48u) + v_509.x);
                let v_511 = (vec2<f32>(0.0f, f32((((WaterHistoryFsUniforms.coastNodes[(v_510 / 8u)][((v_510 / 2u) % 4u)] >> ((16u * (v_510 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                let v_512 = v_500.x;
                let v_513 = vec2<f32>(v_512, v_512);
                let v_514 = v_500.y;
                v_497 = mix(mix(v_502, v_505, v_513), mix(v_508, v_511, v_513), vec2<f32>(v_514, v_514));
              } else {
                v_497 = vec2<f32>(1.0f, 0.0f);
              }
              let v_515 = (v_13 + (v_98 * v_497.y));
              var v_516 : vec3<f32>;
              {
                var v_517 : vec3<f32>;
                v_517 = vec3<f32>();
                var v_518 : i32;
                v_518 = 0i;
                loop {
                  var v_519 : vec3<f32>;
                  let v_520 = v_518;
                  let v_521 = v_517;
                  if ((v_520 < 10i)) {
                    let v_522 = WaterHistoryFsUniforms.waveParameters[v_520];
                    let v_523 = v_522.z;
                    if ((v_523 == 0.0f)) {
                      v_519 = v_521;
                      continue;
                    }
                    let v_524 = v_522.xy;
                    let v_525 = sin((dot(v_524, v_515) - v_522.w));
                    v_519 = (v_521 + vec3<f32>((v_523 * (v_525 + ((length(v_524) * v_523) * ((v_525 * v_525) - 0.5f)))), 0.0f, 0.0f));
                    continue;
                  } else {
                    v_516 = v_521;
                    break;
                  }

                  continuing {
                    v_517 = v_519;
                    v_518 = (v_520 + 1i);
                  }
                }
              }
              let v_526 = v_516;
              let v_527 = (v_13 * 0.55000001192092895508f);
              let v_528 = floor(v_527);
              let v_529 = fract(v_527);
              let v_530 = ((v_529 * v_529) * (vec2<f32>(3.0f) - (v_529 * 2.0f)));
              let v_531 = v_530.x;
              let v_532 = (0.60000002384185791016f * mix(mix(fract((sin(dot(v_528, vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_528 + vec2<f32>(1.0f, 0.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_531), mix(fract((sin(dot((v_528 + vec2<f32>(0.0f, 1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_528 + vec2<f32>(1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_531), v_530.y));
              let v_533 = ((v_13 * 1.89999997615814208984f) + vec2<f32>(11.30000019073486328125f));
              let v_534 = floor(v_533);
              let v_535 = fract(v_533);
              let v_536 = ((v_535 * v_535) * (vec2<f32>(3.0f) - (v_535 * 2.0f)));
              let v_537 = v_536.x;
              let v_538 = (v_532 + (0.40000000596046447754f * mix(mix(fract((sin(dot(v_534, vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_534 + vec2<f32>(1.0f, 0.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_537), mix(fract((sin(dot((v_534 + vec2<f32>(0.0f, 1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_534 + vec2<f32>(1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_537), v_536.y)));
              let v_539 = smoothstep(-0.34999999403953552246f, 0.5f, (v_526.x + (0.30000001192092895508f * (v_538 - 0.5f))));
              var v_540 : f32;
              if (v_406) {
                v_540 = (0.30000001192092895508f + (0.69999998807907104492f * v_539));
              } else {
                v_540 = (0.85000002384185791016f * v_539);
              }
              v_496 = max(v_375, ((v_540 * v_495) * smoothstep(0.21999999880790710449f, 0.69999998807907104492f, v_538)));
            } else {
              v_496 = v_375;
            }
            v_435 = v_496;
          } else {
            v_435 = v_375;
          }
          v_376 = v_435;
        } else {
          v_376 = v_375;
        }
        v_62 = v_376;
      } else {
        v_62 = v_59;
      }
      let v_541 = v_62;
      let v_542 = WaterHistoryFsUniforms.stampRect.z;
      var v_543 : f32;
      var v_544 : f32;
      if ((v_542 > 0.0f)) {
        let v_545 = ((v_13 - WaterHistoryFsUniforms.stampRect.xy) * v_542);
        let v_546 = v_545.x;
        let v_547 = WaterHistoryFsUniforms.stampRect.w;
        var v_548 : bool;
        if ((v_546 >= v_547)) {
          v_548 = (v_545.y >= v_547);
        } else {
          v_548 = false;
        }
        var v_549 : bool;
        if (v_548) {
          v_549 = (v_546 <= (1.0f - v_547));
        } else {
          v_549 = false;
        }
        var v_550 : bool;
        if (v_549) {
          v_550 = (v_545.y <= (1.0f - v_547));
        } else {
          v_550 = false;
        }
        var v_551 : f32;
        var v_552 : f32;
        if (v_550) {
          let v_553 = textureSampleLevel(stampField, stampFieldSmp, v_545, 0.0f);
          let v_554 = v_553.x;
          let v_555 = (clamp(v_553.w, 0.0f, 1.0f) * clamp((v_554 * 3.33333325386047363281f), 0.0f, 1.0f));
          let v_556 = max(v_554, 0.0f);
          let v_557 = max(v_541, clamp((v_555 * WaterHistoryFsUniforms.foamCoefficients.y), 0.0f, 1.0f));
          v_551 = v_556;
          v_552 = v_557;
        } else {
          v_551 = 0.0f;
          v_552 = v_541;
        }
        let v_558 = v_552;
        v_543 = v_551;
        v_544 = v_558;
      } else {
        v_543 = 0.0f;
        v_544 = v_541;
      }
      let v_559 = v_544;
      let v_560 = v_543;
      var v_561 : vec4<f32>;
      switch(0u) {
        default: {
          let v_562 = (v_9 + v_35);
          let v_563 = v_562.x;
          var v_564 : bool;
          if ((v_563 >= 0i)) {
            v_564 = (v_562.y < 0i);
          } else {
            v_564 = true;
          }
          var v_565 : bool;
          if (!(v_564)) {
            v_565 = (v_563 >= v_6);
          } else {
            v_565 = true;
          }
          var v_566 : bool;
          if (!(v_565)) {
            v_566 = (v_562.y >= v_7);
          } else {
            v_566 = true;
          }
          if (v_566) {
            v_561 = vec4<f32>();
            break;
          }
          let v_567 = textureSampleLevel(previousState, previousStateSmp, ((vec2<f32>(v_562) + vec2<f32>(0.5f)) / v_8), 0.0f);
          var v_568 : vec4<f32>;
          if ((WaterHistoryFsUniforms.historyCounts.z != 0i)) {
            let v_569 = (2.00787401199340820312f * WaterHistoryFsUniforms.rippleCoefficients.z);
            var v_570 : vec4<f32> = vec4<f32>();
            v_570.y = ((v_567.y - 0.50196081399917602539f) * v_569);
            var v_571 : vec4<f32> = v_570;
            v_571.z = ((v_567.z - 0.50196081399917602539f) * v_569);
            v_568 = v_571;
          } else {
            v_568 = v_567;
          }
          v_561 = v_568;
        }
      }
      let v_572 = v_561;
      var v_573 : vec4<f32>;
      switch(0u) {
        default: {
          let v_574 = ((v_9 + vec2<i32>(1i, 0i)) + v_35);
          let v_575 = v_574.x;
          var v_576 : bool;
          if ((v_575 >= 0i)) {
            v_576 = (v_574.y < 0i);
          } else {
            v_576 = true;
          }
          var v_577 : bool;
          if (!(v_576)) {
            v_577 = (v_575 >= v_6);
          } else {
            v_577 = true;
          }
          var v_578 : bool;
          if (!(v_577)) {
            v_578 = (v_574.y >= v_7);
          } else {
            v_578 = true;
          }
          if (v_578) {
            v_573 = vec4<f32>();
            break;
          }
          let v_579 = textureSampleLevel(previousState, previousStateSmp, ((vec2<f32>(v_574) + vec2<f32>(0.5f)) / v_8), 0.0f);
          var v_580 : vec4<f32>;
          if ((WaterHistoryFsUniforms.historyCounts.z != 0i)) {
            var v_581 : vec4<f32> = vec4<f32>();
            v_581.y = ((v_579.y - 0.50196081399917602539f) * (2.00787401199340820312f * WaterHistoryFsUniforms.rippleCoefficients.z));
            v_580 = v_581;
          } else {
            v_580 = v_579;
          }
          v_573 = v_580;
        }
      }
      let v_582 = v_573.y;
      var v_583 : vec4<f32>;
      switch(0u) {
        default: {
          let v_584 = ((v_9 - vec2<i32>(1i, 0i)) + v_35);
          let v_585 = v_584.x;
          var v_586 : bool;
          if ((v_585 >= 0i)) {
            v_586 = (v_584.y < 0i);
          } else {
            v_586 = true;
          }
          var v_587 : bool;
          if (!(v_586)) {
            v_587 = (v_585 >= v_6);
          } else {
            v_587 = true;
          }
          var v_588 : bool;
          if (!(v_587)) {
            v_588 = (v_584.y >= v_7);
          } else {
            v_588 = true;
          }
          if (v_588) {
            v_583 = vec4<f32>();
            break;
          }
          let v_589 = textureSampleLevel(previousState, previousStateSmp, ((vec2<f32>(v_584) + vec2<f32>(0.5f)) / v_8), 0.0f);
          var v_590 : vec4<f32>;
          if ((WaterHistoryFsUniforms.historyCounts.z != 0i)) {
            var v_591 : vec4<f32> = vec4<f32>();
            v_591.y = ((v_589.y - 0.50196081399917602539f) * (2.00787401199340820312f * WaterHistoryFsUniforms.rippleCoefficients.z));
            v_590 = v_591;
          } else {
            v_590 = v_589;
          }
          v_583 = v_590;
        }
      }
      let v_592 = (v_582 + v_583.y);
      var v_593 : vec4<f32>;
      switch(0u) {
        default: {
          let v_594 = ((v_9 + vec2<i32>(0i, 1i)) + v_35);
          let v_595 = v_594.x;
          var v_596 : bool;
          if ((v_595 >= 0i)) {
            v_596 = (v_594.y < 0i);
          } else {
            v_596 = true;
          }
          var v_597 : bool;
          if (!(v_596)) {
            v_597 = (v_595 >= v_6);
          } else {
            v_597 = true;
          }
          var v_598 : bool;
          if (!(v_597)) {
            v_598 = (v_594.y >= v_7);
          } else {
            v_598 = true;
          }
          if (v_598) {
            v_593 = vec4<f32>();
            break;
          }
          let v_599 = textureSampleLevel(previousState, previousStateSmp, ((vec2<f32>(v_594) + vec2<f32>(0.5f)) / v_8), 0.0f);
          var v_600 : vec4<f32>;
          if ((WaterHistoryFsUniforms.historyCounts.z != 0i)) {
            var v_601 : vec4<f32> = vec4<f32>();
            v_601.y = ((v_599.y - 0.50196081399917602539f) * (2.00787401199340820312f * WaterHistoryFsUniforms.rippleCoefficients.z));
            v_600 = v_601;
          } else {
            v_600 = v_599;
          }
          v_593 = v_600;
        }
      }
      let v_602 = (v_592 + v_593.y);
      var v_603 : vec4<f32>;
      switch(0u) {
        default: {
          let v_604 = ((v_9 - vec2<i32>(0i, 1i)) + v_35);
          let v_605 = v_604.x;
          var v_606 : bool;
          if ((v_605 >= 0i)) {
            v_606 = (v_604.y < 0i);
          } else {
            v_606 = true;
          }
          var v_607 : bool;
          if (!(v_606)) {
            v_607 = (v_605 >= v_6);
          } else {
            v_607 = true;
          }
          var v_608 : bool;
          if (!(v_607)) {
            v_608 = (v_604.y >= v_7);
          } else {
            v_608 = true;
          }
          if (v_608) {
            v_603 = vec4<f32>();
            break;
          }
          let v_609 = textureSampleLevel(previousState, previousStateSmp, ((vec2<f32>(v_604) + vec2<f32>(0.5f)) / v_8), 0.0f);
          var v_610 : vec4<f32>;
          if ((WaterHistoryFsUniforms.historyCounts.z != 0i)) {
            var v_611 : vec4<f32> = vec4<f32>();
            v_611.y = ((v_609.y - 0.50196081399917602539f) * (2.00787401199340820312f * WaterHistoryFsUniforms.rippleCoefficients.z));
            v_610 = v_611;
          } else {
            v_610 = v_609;
          }
          v_603 = v_610;
        }
      }
      let v_612 = v_572.y;
      let v_613 = ((v_602 + v_603.y) - (4.0f * v_612));
      let v_614 = ((((2.0f * v_612) - v_572.z) + (WaterHistoryFsUniforms.rippleCoefficients.x * v_613)) * WaterHistoryFsUniforms.rippleCoefficients.y);
      var v_615 : f32;
      {
        var v_616 : f32;
        v_616 = v_614;
        var v_617 : i32;
        v_617 = 0i;
        loop {
          var v_618 : f32;
          let v_619 = v_617;
          let v_620 = v_616;
          if ((v_619 < 16i)) {
            if ((v_619 >= WaterHistoryFsUniforms.historyCounts.x)) {
              v_615 = v_620;
              break;
            }
            let v_621 = (distance(v_13, WaterHistoryFsUniforms.sources[v_619].xy) / WaterHistoryFsUniforms.sources[v_619].z);
            var v_622 : f32;
            if ((v_621 < 1.0f)) {
              v_622 = (v_620 + (WaterHistoryFsUniforms.sources[v_619].w * (1.0f - (v_621 * v_621))));
            } else {
              v_622 = v_620;
            }
            v_618 = v_622;
            continue;
          } else {
            v_615 = v_620;
            break;
          }

          continuing {
            v_616 = v_618;
            v_617 = (v_619 + 1i);
          }
        }
      }
      let v_623 = v_615;
      let v_624 = WaterHistoryFsUniforms.rain.w;
      var v_625 : bool;
      if ((v_624 > 0.0f)) {
        v_625 = (distance(v_13, WaterHistoryFsUniforms.rain.xy) < WaterHistoryFsUniforms.rain.z);
      } else {
        v_625 = false;
      }
      var v_626 : f32;
      if (v_625) {
        let v_627 = vec2<i32>(floor((v_13 / vec2<f32>(v_12, v_12))));
        let v_628 = WaterHistoryFsUniforms.historyParams.w;
        let v_629 = (((bitcast<u32>(v_627.x) * 1664525u) ^ (bitcast<u32>(v_627.y) * 22695477u)) ^ (bitcast<u32>(v_628) * 2654435761u));
        let v_630 = ((v_629 ^ (v_629 >> 16u)) * 2146121005u);
        let v_631 = ((v_630 ^ (v_630 >> 15u)) * 2221713035u);
        var v_632 : f32;
        if ((f32(((v_631 ^ (v_631 >> 16u)) & 16777215u)) < (v_624 * 16777216.0f))) {
          v_632 = (v_623 + WaterHistoryFsUniforms.rippleCoefficients.w);
        } else {
          v_632 = v_623;
        }
        v_626 = v_632;
      } else {
        v_626 = v_623;
      }
      let v_633 = v_626;
      let v_634 = WaterHistoryFsUniforms.rippleCoefficients.z;
      let v_635 = clamp(v_633, -(v_634), v_634);
      let v_636 = WaterHistoryFsUniforms.historyOrigin.w;
      var v_637 : bool;
      if ((v_636 > 0.0f)) {
        let v_638 = (v_9 + vec2<i32>(2i, 0i));
        var v_639 : bool;
        switch(0u) {
          default: {
            let v_640 = v_638.x;
            var v_641 : bool;
            if ((v_640 >= 0i)) {
              v_641 = (v_638.y < 0i);
            } else {
              v_641 = true;
            }
            var v_642 : bool;
            if (!(v_641)) {
              v_642 = (v_640 >= v_6);
            } else {
              v_642 = true;
            }
            var v_643 : bool;
            if (!(v_642)) {
              v_643 = (v_638.y >= v_7);
            } else {
              v_643 = true;
            }
            if (v_643) {
              v_639 = false;
              break;
            }
            v_639 = (textureSampleLevel(waterMask, waterMaskSmp, ((vec2<f32>(v_638) + vec2<f32>(0.5f)) / v_8), 0.0f).x <= 0.5f);
          }
        }
        var v_644 : bool;
        if (!(v_639)) {
          let v_645 = (v_9 - vec2<i32>(2i, 0i));
          var v_646 : bool;
          switch(0u) {
            default: {
              let v_647 = v_645.x;
              var v_648 : bool;
              if ((v_647 >= 0i)) {
                v_648 = (v_645.y < 0i);
              } else {
                v_648 = true;
              }
              var v_649 : bool;
              if (!(v_648)) {
                v_649 = (v_647 >= v_6);
              } else {
                v_649 = true;
              }
              var v_650 : bool;
              if (!(v_649)) {
                v_650 = (v_645.y >= v_7);
              } else {
                v_650 = true;
              }
              if (v_650) {
                v_646 = false;
                break;
              }
              v_646 = (textureSampleLevel(waterMask, waterMaskSmp, ((vec2<f32>(v_645) + vec2<f32>(0.5f)) / v_8), 0.0f).x <= 0.5f);
            }
          }
          v_644 = v_646;
        } else {
          v_644 = true;
        }
        var v_651 : bool;
        if (!(v_644)) {
          let v_652 = (v_9 + vec2<i32>(0i, 2i));
          var v_653 : bool;
          switch(0u) {
            default: {
              let v_654 = v_652.x;
              var v_655 : bool;
              if ((v_654 >= 0i)) {
                v_655 = (v_652.y < 0i);
              } else {
                v_655 = true;
              }
              var v_656 : bool;
              if (!(v_655)) {
                v_656 = (v_654 >= v_6);
              } else {
                v_656 = true;
              }
              var v_657 : bool;
              if (!(v_656)) {
                v_657 = (v_652.y >= v_7);
              } else {
                v_657 = true;
              }
              if (v_657) {
                v_653 = false;
                break;
              }
              v_653 = (textureSampleLevel(waterMask, waterMaskSmp, ((vec2<f32>(v_652) + vec2<f32>(0.5f)) / v_8), 0.0f).x <= 0.5f);
            }
          }
          v_651 = v_653;
        } else {
          v_651 = true;
        }
        var v_658 : bool;
        if (!(v_651)) {
          let v_659 = (v_9 - vec2<i32>(0i, 2i));
          var v_660 : bool;
          switch(0u) {
            default: {
              let v_661 = v_659.x;
              var v_662 : bool;
              if ((v_661 >= 0i)) {
                v_662 = (v_659.y < 0i);
              } else {
                v_662 = true;
              }
              var v_663 : bool;
              if (!(v_662)) {
                v_663 = (v_661 >= v_6);
              } else {
                v_663 = true;
              }
              var v_664 : bool;
              if (!(v_663)) {
                v_664 = (v_659.y >= v_7);
              } else {
                v_664 = true;
              }
              if (v_664) {
                v_660 = false;
                break;
              }
              v_660 = (textureSampleLevel(waterMask, waterMaskSmp, ((vec2<f32>(v_659) + vec2<f32>(0.5f)) / v_8), 0.0f).x <= 0.5f);
            }
          }
          v_658 = v_660;
        } else {
          v_658 = true;
        }
        v_637 = v_658;
      } else {
        v_637 = false;
      }
      var v_665 : f32;
      if (v_637) {
        v_665 = max(v_559, (smoothstep(0.05000000074505805969f, 0.20000000298023223877f, v_560) * v_636));
      } else {
        v_665 = v_559;
      }
      let v_666 = v_665;
      var v_667 : vec4<f32>;
      switch(0u) {
        default: {
          if ((WaterHistoryFsUniforms.historyCounts.z != 0i)) {
            let v_668 = max(v_634, 0.00000999999974737875f);
            v_667 = vec4<f32>(clamp(v_666, 0.0f, 1.0f), (0.50196081399917602539f + (clamp((v_635 / v_668), -1.0f, 1.0f) * 0.4980392158031463623f)), (0.50196081399917602539f + (clamp((v_612 / v_668), -1.0f, 1.0f) * 0.4980392158031463623f)), 0.0f);
            break;
          }
          v_667 = vec4<f32>(v_666, v_635, v_612, 0.0f);
        }
      }
      v_2 = v_667;
    }
  }
  v = v_2;
}

@fragment
fn main(@builtin(position) v_669 : vec4<f32>) -> @location(0u) vec4<f32> {
  main_inner(v_669);
  return v;
}
