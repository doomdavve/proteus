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
      var v_60 : f32;
      if ((WaterHistoryFsUniforms.waveParameters[0i].z > 0.0f)) {
        let v_61 = WaterHistoryFsUniforms.coastRect.z;
        let v_62 = (v_61 > 0.0f);
        var v_63 : vec2<f32>;
        var v_64 : vec2<f32>;
        var v_65 : vec2<f32>;
        if (v_62) {
          let v_66 = clamp(((v_13 - WaterHistoryFsUniforms.coastRect.xy) * v_61), vec2<f32>(), vec2<f32>(46.99900054931640625f));
          let v_67 = vec2<u32>(v_66);
          let v_68 = fract(v_66);
          let v_69 = ((v_67.y * 48u) + v_67.x);
          let v_70 = (WaterHistoryFsUniforms.coastNodes[(v_69 / 8u)][((v_69 / 2u) % 4u)] >> ((16u * (v_69 % 2u)) & 31u));
          let v_71 = (vec2<f32>(f32((v_70 & 255u)), f32(((v_70 >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
          let v_72 = (v_67 + vec2<u32>(1u, 0u));
          let v_73 = ((v_72.y * 48u) + v_72.x);
          let v_74 = (WaterHistoryFsUniforms.coastNodes[(v_73 / 8u)][((v_73 / 2u) % 4u)] >> ((16u * (v_73 % 2u)) & 31u));
          let v_75 = (vec2<f32>(f32((v_74 & 255u)), f32(((v_74 >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
          let v_76 = (v_67 + vec2<u32>(0u, 1u));
          let v_77 = ((v_76.y * 48u) + v_76.x);
          let v_78 = (WaterHistoryFsUniforms.coastNodes[(v_77 / 8u)][((v_77 / 2u) % 4u)] >> ((16u * (v_77 % 2u)) & 31u));
          let v_79 = (vec2<f32>(f32((v_78 & 255u)), f32(((v_78 >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
          let v_80 = (v_67 + vec2<u32>(1u));
          let v_81 = ((v_80.y * 48u) + v_80.x);
          let v_82 = (WaterHistoryFsUniforms.coastNodes[(v_81 / 8u)][((v_81 / 2u) % 4u)] >> ((16u * (v_81 % 2u)) & 31u));
          let v_83 = (vec2<f32>(f32((v_82 & 255u)), f32(((v_82 >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
          let v_84 = v_68.x;
          let v_85 = vec2<f32>(v_84, v_84);
          let v_86 = v_68.y;
          let v_87 = vec2<f32>(v_86, v_86);
          let v_88 = mix(mix(v_71, v_75, v_85), mix(v_79, v_83, v_85), v_87);
          let v_89 = (mix((v_75 - v_71), (v_83 - v_79), v_87) * v_61);
          v_63 = (mix((v_79 - v_71), (v_83 - v_75), v_85) * v_61);
          v_64 = v_89;
          v_65 = v_88;
        } else {
          v_63 = vec2<f32>();
          v_64 = vec2<f32>();
          v_65 = vec2<f32>(1.0f, 0.0f);
        }
        let v_90 = v_65;
        let v_91 = v_64;
        let v_92 = v_63;
        let v_93 = WaterHistoryFsUniforms.waveParameters[0i];
        let v_94 = normalize(v_93.xy);
        let v_95 = v_90.y;
        let v_96 = (v_13 + (v_94 * v_95));
        var v_97 : vec3<f32>;
        {
          var v_98 : vec3<f32>;
          v_98 = vec3<f32>();
          var v_99 : i32;
          v_99 = 0i;
          loop {
            let v_100 = v_99;
            let v_101 = v_98;
            if ((v_100 < 10i)) {
              continue;
            } else {
              v_97 = v_101;
              break;
            }

            continuing {
              let v_102 = WaterHistoryFsUniforms.waveParameters[v_100];
              let v_103 = v_102.xy;
              let v_104 = (dot(v_103, v_96) - v_102.w);
              let v_105 = sin(v_104);
              let v_106 = v_102.z;
              let v_107 = (length(v_103) * v_106);
              let v_108 = (v_103 * ((v_106 * cos(v_104)) * (1.0f + ((2.0f * v_107) * v_105))));
              v_98 = (v_101 + vec3<f32>((v_106 * (v_105 + (v_107 * ((v_105 * v_105) - 0.5f)))), v_108.x, v_108.y));
              v_99 = (v_100 + 1i);
            }
          }
        }
        let v_109 = v_97;
        let v_110 = vec2<f32>(v_91.y, v_92.y);
        let v_111 = v_109.yz;
        let v_112 = v_90.x;
        let v_113 = vec2<f32>(v_91.x, v_92.x);
        let v_114 = v_109.x;
        let v_115 = (v_114 * v_112);
        var v_116 : vec3<f32> = vec3<f32>(v_109.x, (((((v_111 + (v_110 * dot(v_111, v_94)))).xy * v_112) + (v_113 * v_114))).xy);
        v_116.x = v_115;
        let v_117 = v_116;
        let v_118 = clamp(((v_112 - 0.20000000298023223877f) * 2.08333325386047363281f), 0.0f, 1.0f);
        let v_119 = ((v_118 * v_118) * (3.0f - (2.0f * v_118)));
        var v_120 : bool;
        if ((v_118 > 0.0f)) {
          v_120 = (v_118 < 1.0f);
        } else {
          v_120 = false;
        }
        var v_121 : f32;
        if (v_120) {
          v_121 = (((6.0f * v_118) * (1.0f - v_118)) * 2.08333325386047363281f);
        } else {
          v_121 = 0.0f;
        }
        let v_122 = v_121;
        let v_123 = clamp((v_95 * 0.40000000596046447754f), 0.0f, 1.0f);
        let v_124 = ((v_123 * v_123) * (3.0f - (2.0f * v_123)));
        var v_125 : bool;
        if ((v_123 > 0.0f)) {
          v_125 = (v_123 < 1.0f);
        } else {
          v_125 = false;
        }
        var v_126 : f32;
        if (v_125) {
          v_126 = (((6.0f * v_123) * (1.0f - v_123)) * 0.40000000596046447754f);
        } else {
          v_126 = 0.0f;
        }
        let v_127 = v_126;
        let v_128 = (v_119 * v_124);
        var v_129 : vec3<f32>;
        if ((v_128 > 0.0f)) {
          let v_130 = vec2<f32>((-1.0f * v_93.x), (-1.0f * v_93.y));
          let v_131 = (v_93.z * 0.18000000715255737305f);
          let v_132 = ((dot(v_130, v_96) - v_93.w) + 1.10000002384185791016f);
          let v_133 = (v_131 * sin(v_132));
          let v_134 = (v_130 * (v_131 * cos(v_132)));
          let v_135 = WaterHistoryFsUniforms.waveParameters[3i];
          let v_136 = v_135.x;
          let v_137 = v_135.y;
          let v_138 = vec2<f32>(((-0.92718398571014404297f * v_136) - (0.37460699677467346191f * v_137)), ((0.37460699677467346191f * v_136) + (-0.92718398571014404297f * v_137)));
          let v_139 = (v_135.z * 0.28000000119209289551f);
          let v_140 = ((dot(v_138, v_96) - v_135.w) + 2.5f);
          let v_141 = (v_139 * sin(v_140));
          let v_142 = (v_138 * (v_139 * cos(v_140)));
          let v_143 = WaterHistoryFsUniforms.waveParameters[5i];
          let v_144 = v_143.x;
          let v_145 = v_143.y;
          let v_146 = vec2<f32>(((-0.90630799531936645508f * v_144) - (-0.42261800169944763184f * v_145)), ((-0.42261800169944763184f * v_144) + (-0.90630799531936645508f * v_145)));
          let v_147 = (v_143.z * 0.37999999523162841797f);
          let v_148 = ((dot(v_146, v_96) - v_143.w) + 4.0f);
          let v_149 = (v_147 * sin(v_148));
          let v_150 = (v_146 * (v_147 * cos(v_148)));
          let v_151 = WaterHistoryFsUniforms.waveParameters[7i];
          let v_152 = v_151.x;
          let v_153 = v_151.y;
          let v_154 = vec2<f32>(((-0.97029602527618408203f * v_152) - (0.24192200601100921631f * v_153)), ((0.24192200601100921631f * v_152) + (-0.97029602527618408203f * v_153)));
          let v_155 = (v_151.z * 0.55000001192092895508f);
          let v_156 = ((dot(v_154, v_96) - v_151.w) + 0.69999998807907104492f);
          let v_157 = (v_155 * sin(v_156));
          let v_158 = (v_154 * (v_155 * cos(v_156)));
          let v_159 = (((vec3<f32>(v_133, v_134.x, v_134.y) + vec3<f32>(v_141, v_142.x, v_142.y)) + vec3<f32>(v_149, v_150.x, v_150.y)) + vec3<f32>(v_157, v_158.x, v_158.y));
          let v_160 = v_159.yz;
          let v_161 = (v_160 + (v_110 * dot(v_160, v_94)));
          let v_162 = v_159.x;
          var v_163 : vec3<f32> = v_117;
          v_163.x = (v_115 + (v_128 * v_162));
          let v_164 = v_163;
          v_129 = vec3<f32>(v_164.x, ((v_164.yz + ((v_161.xy * v_128) + (((v_113 * (v_122 * v_124)) + (v_110 * (v_119 * v_127))) * v_162)))).xy);
        } else {
          v_129 = v_117;
        }
        let v_165 = v_129;
        var v_166 : f32;
        var v_167 : vec2<f32>;
        var v_168 : bool;
        switch(0u) {
          default: {
            let v_169 = dot(v_165.yz, v_94);
            let v_170 = vec2<f32>(-(v_94.y), v_94.x);
            let v_171 = vec2<f32>(dot(v_13, v_94), dot(v_13, v_170));
            let v_172 = (v_171 * vec2<f32>(0.69999998807907104492f, 0.37000000476837158203f));
            let v_173 = floor(v_172);
            let v_174 = fract(v_172);
            let v_175 = ((v_174 * v_174) * (vec2<f32>(3.0f) - (v_174 * 2.0f)));
            let v_176 = v_175.x;
            let v_177 = mix(mix(fract((sin(dot(v_173, vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_173 + vec2<f32>(1.0f, 0.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_176), mix(fract((sin(dot((v_173 + vec2<f32>(0.0f, 1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_173 + vec2<f32>(1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_176), v_175.y);
            let v_178 = (v_171 * vec2<f32>(3.09999990463256835938f, 1.79999995231628417969f));
            let v_179 = floor(v_178);
            let v_180 = fract(v_178);
            let v_181 = ((v_180 * v_180) * (vec2<f32>(3.0f) - (v_180 * 2.0f)));
            let v_182 = v_181.x;
            let v_183 = mix(mix(fract((sin(dot(v_179, vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_179 + vec2<f32>(1.0f, 0.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_182), mix(fract((sin(dot((v_179 + vec2<f32>(0.0f, 1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_179 + vec2<f32>(1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_182), v_181.y);
            let v_184 = smoothstep(0.17000000178813934326f, 0.38999998569488525391f, ((0.18000000715255737305f * (v_177 - 0.5f)) - v_169));
            let v_185 = smoothstep(0.30000001192092895508f, 0.77999997138977050781f, ((0.55000001192092895508f * v_177) + (0.44999998807907104492f * v_183)));
            let v_186 = ((smoothstep(0.60000002384185791016f, 1.70000004768371582031f, v_165.x) * v_184) * v_185);
            let v_187 = (v_61 <= 0.0f);
            if (v_187) {
              v_166 = v_186;
              v_167 = v_170;
              v_168 = v_187;
              break;
            }
            var v_188 : vec2<f32>;
            if (v_62) {
              let v_189 = clamp(((v_13 - WaterHistoryFsUniforms.coastRect.xy) * v_61), vec2<f32>(), vec2<f32>(46.99900054931640625f));
              let v_190 = vec2<u32>(v_189);
              let v_191 = fract(v_189);
              let v_192 = ((v_190.y * 48u) + v_190.x);
              let v_193 = (vec2<f32>(0.0f, f32((((WaterHistoryFsUniforms.coastNodes[(v_192 / 8u)][((v_192 / 2u) % 4u)] >> ((16u * (v_192 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
              let v_194 = (v_190 + vec2<u32>(1u, 0u));
              let v_195 = ((v_194.y * 48u) + v_194.x);
              let v_196 = (vec2<f32>(0.0f, f32((((WaterHistoryFsUniforms.coastNodes[(v_195 / 8u)][((v_195 / 2u) % 4u)] >> ((16u * (v_195 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
              let v_197 = (v_190 + vec2<u32>(0u, 1u));
              let v_198 = ((v_197.y * 48u) + v_197.x);
              let v_199 = (vec2<f32>(0.0f, f32((((WaterHistoryFsUniforms.coastNodes[(v_198 / 8u)][((v_198 / 2u) % 4u)] >> ((16u * (v_198 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
              let v_200 = (v_190 + vec2<u32>(1u));
              let v_201 = ((v_200.y * 48u) + v_200.x);
              let v_202 = (vec2<f32>(0.0f, f32((((WaterHistoryFsUniforms.coastNodes[(v_201 / 8u)][((v_201 / 2u) % 4u)] >> ((16u * (v_201 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
              let v_203 = v_191.x;
              let v_204 = vec2<f32>(v_203, v_203);
              let v_205 = v_191.y;
              v_188 = mix(mix(v_193, v_196, v_204), mix(v_199, v_202, v_204), vec2<f32>(v_205, v_205));
            } else {
              v_188 = vec2<f32>(1.0f, 0.0f);
            }
            if ((v_188.y <= 0.25f)) {
              v_166 = v_186;
              v_167 = v_170;
              v_168 = v_187;
              break;
            }
            var v_206 : f32;
            switch(0u) {
              default: {
                if (v_187) {
                  v_206 = 1.0f;
                  break;
                }
                var v_207 : vec2<f32>;
                if (v_62) {
                  let v_208 = clamp(((v_13 - WaterHistoryFsUniforms.coastRect.xy) * v_61), vec2<f32>(), vec2<f32>(46.99900054931640625f));
                  let v_209 = vec2<u32>(v_208);
                  let v_210 = fract(v_208);
                  let v_211 = ((v_209.y * 48u) + v_209.x);
                  let v_212 = (vec2<f32>(f32(((WaterHistoryFsUniforms.coastNodes[(v_211 / 8u)][((v_211 / 2u) % 4u)] >> ((16u * (v_211 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                  let v_213 = (v_209 + vec2<u32>(1u, 0u));
                  let v_214 = ((v_213.y * 48u) + v_213.x);
                  let v_215 = (vec2<f32>(f32(((WaterHistoryFsUniforms.coastNodes[(v_214 / 8u)][((v_214 / 2u) % 4u)] >> ((16u * (v_214 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                  let v_216 = (v_209 + vec2<u32>(0u, 1u));
                  let v_217 = ((v_216.y * 48u) + v_216.x);
                  let v_218 = (vec2<f32>(f32(((WaterHistoryFsUniforms.coastNodes[(v_217 / 8u)][((v_217 / 2u) % 4u)] >> ((16u * (v_217 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                  let v_219 = (v_209 + vec2<u32>(1u));
                  let v_220 = ((v_219.y * 48u) + v_219.x);
                  let v_221 = (vec2<f32>(f32(((WaterHistoryFsUniforms.coastNodes[(v_220 / 8u)][((v_220 / 2u) % 4u)] >> ((16u * (v_220 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                  let v_222 = v_210.x;
                  let v_223 = vec2<f32>(v_222, v_222);
                  let v_224 = v_210.y;
                  v_207 = mix(mix(v_212, v_215, v_223), mix(v_218, v_221, v_223), vec2<f32>(v_224, v_224));
                } else {
                  v_207 = vec2<f32>(1.0f, 0.0f);
                }
                let v_225 = v_207;
                var v_226 : vec2<f32>;
                if (v_62) {
                  let v_227 = clamp((((v_13 - (v_94 * 18.0f)) - WaterHistoryFsUniforms.coastRect.xy) * v_61), vec2<f32>(), vec2<f32>(46.99900054931640625f));
                  let v_228 = vec2<u32>(v_227);
                  let v_229 = fract(v_227);
                  let v_230 = ((v_228.y * 48u) + v_228.x);
                  let v_231 = (vec2<f32>(f32(((WaterHistoryFsUniforms.coastNodes[(v_230 / 8u)][((v_230 / 2u) % 4u)] >> ((16u * (v_230 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                  let v_232 = (v_228 + vec2<u32>(1u, 0u));
                  let v_233 = ((v_232.y * 48u) + v_232.x);
                  let v_234 = (vec2<f32>(f32(((WaterHistoryFsUniforms.coastNodes[(v_233 / 8u)][((v_233 / 2u) % 4u)] >> ((16u * (v_233 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                  let v_235 = (v_228 + vec2<u32>(0u, 1u));
                  let v_236 = ((v_235.y * 48u) + v_235.x);
                  let v_237 = (vec2<f32>(f32(((WaterHistoryFsUniforms.coastNodes[(v_236 / 8u)][((v_236 / 2u) % 4u)] >> ((16u * (v_236 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                  let v_238 = (v_228 + vec2<u32>(1u));
                  let v_239 = ((v_238.y * 48u) + v_238.x);
                  let v_240 = (vec2<f32>(f32(((WaterHistoryFsUniforms.coastNodes[(v_239 / 8u)][((v_239 / 2u) % 4u)] >> ((16u * (v_239 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                  let v_241 = v_229.x;
                  let v_242 = vec2<f32>(v_241, v_241);
                  let v_243 = v_229.y;
                  v_226 = mix(mix(v_231, v_234, v_242), mix(v_237, v_240, v_242), vec2<f32>(v_243, v_243));
                } else {
                  v_226 = vec2<f32>(1.0f, 0.0f);
                }
                let v_244 = v_226;
                var v_245 : vec2<f32>;
                if (v_62) {
                  let v_246 = clamp((((v_13 - (v_94 * 30.0f)) - WaterHistoryFsUniforms.coastRect.xy) * v_61), vec2<f32>(), vec2<f32>(46.99900054931640625f));
                  let v_247 = vec2<u32>(v_246);
                  let v_248 = fract(v_246);
                  let v_249 = ((v_247.y * 48u) + v_247.x);
                  let v_250 = (vec2<f32>(f32(((WaterHistoryFsUniforms.coastNodes[(v_249 / 8u)][((v_249 / 2u) % 4u)] >> ((16u * (v_249 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                  let v_251 = (v_247 + vec2<u32>(1u, 0u));
                  let v_252 = ((v_251.y * 48u) + v_251.x);
                  let v_253 = (vec2<f32>(f32(((WaterHistoryFsUniforms.coastNodes[(v_252 / 8u)][((v_252 / 2u) % 4u)] >> ((16u * (v_252 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                  let v_254 = (v_247 + vec2<u32>(0u, 1u));
                  let v_255 = ((v_254.y * 48u) + v_254.x);
                  let v_256 = (vec2<f32>(f32(((WaterHistoryFsUniforms.coastNodes[(v_255 / 8u)][((v_255 / 2u) % 4u)] >> ((16u * (v_255 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                  let v_257 = (v_247 + vec2<u32>(1u));
                  let v_258 = ((v_257.y * 48u) + v_257.x);
                  let v_259 = (vec2<f32>(f32(((WaterHistoryFsUniforms.coastNodes[(v_258 / 8u)][((v_258 / 2u) % 4u)] >> ((16u * (v_258 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                  let v_260 = v_248.x;
                  let v_261 = vec2<f32>(v_260, v_260);
                  let v_262 = v_248.y;
                  v_245 = mix(mix(v_250, v_253, v_261), mix(v_256, v_259, v_261), vec2<f32>(v_262, v_262));
                } else {
                  v_245 = vec2<f32>(1.0f, 0.0f);
                }
                let v_263 = v_245;
                let v_264 = (smoothstep(0.10000000149011611938f, 0.41999998688697814941f, v_244.x) * smoothstep(0.34999999403953552246f, 0.80000001192092895508f, v_263.x));
                v_206 = max(smoothstep(0.28000000119209289551f, 0.72000002861022949219f, v_225.x), v_264);
              }
            }
            let v_265 = v_206;
            if ((v_265 <= 0.00499999988824129105f)) {
              v_166 = v_186;
              v_167 = v_170;
              v_168 = v_187;
              break;
            }
            var v_266 : vec2<f32>;
            var v_267 : vec2<f32>;
            var v_268 : vec2<f32>;
            if (v_62) {
              let v_269 = clamp(((v_13 - WaterHistoryFsUniforms.coastRect.xy) * v_61), vec2<f32>(), vec2<f32>(46.99900054931640625f));
              let v_270 = vec2<u32>(v_269);
              let v_271 = fract(v_269);
              let v_272 = ((v_270.y * 48u) + v_270.x);
              let v_273 = (vec2<f32>(0.0f, f32((((WaterHistoryFsUniforms.coastNodes[(v_272 / 8u)][((v_272 / 2u) % 4u)] >> ((16u * (v_272 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
              let v_274 = (v_270 + vec2<u32>(1u, 0u));
              let v_275 = ((v_274.y * 48u) + v_274.x);
              let v_276 = (vec2<f32>(0.0f, f32((((WaterHistoryFsUniforms.coastNodes[(v_275 / 8u)][((v_275 / 2u) % 4u)] >> ((16u * (v_275 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
              let v_277 = (v_270 + vec2<u32>(0u, 1u));
              let v_278 = ((v_277.y * 48u) + v_277.x);
              let v_279 = (vec2<f32>(0.0f, f32((((WaterHistoryFsUniforms.coastNodes[(v_278 / 8u)][((v_278 / 2u) % 4u)] >> ((16u * (v_278 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
              let v_280 = (v_270 + vec2<u32>(1u));
              let v_281 = ((v_280.y * 48u) + v_280.x);
              let v_282 = (vec2<f32>(0.0f, f32((((WaterHistoryFsUniforms.coastNodes[(v_281 / 8u)][((v_281 / 2u) % 4u)] >> ((16u * (v_281 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
              let v_283 = v_271.x;
              let v_284 = vec2<f32>(v_283, v_283);
              let v_285 = v_271.y;
              let v_286 = vec2<f32>(v_285, v_285);
              let v_287 = mix(mix(v_273, v_276, v_284), mix(v_279, v_282, v_284), v_286);
              let v_288 = (mix((v_276 - v_273), (v_282 - v_279), v_286) * v_61);
              v_266 = (mix((v_279 - v_273), (v_282 - v_276), v_284) * v_61);
              v_267 = v_288;
              v_268 = v_287;
            } else {
              v_266 = vec2<f32>();
              v_267 = vec2<f32>();
              v_268 = vec2<f32>(1.0f, 0.0f);
            }
            let v_289 = v_268;
            let v_290 = v_267;
            let v_291 = v_266;
            let v_292 = v_289.y;
            var v_293 : vec3<f32>;
            {
              var v_294 : vec3<f32>;
              v_294 = vec3<f32>();
              var v_295 : i32;
              v_295 = 0i;
              loop {
                let v_296 = v_295;
                let v_297 = v_294;
                if ((v_296 < 10i)) {
                  continue;
                } else {
                  v_293 = v_297;
                  break;
                }

                continuing {
                  let v_298 = WaterHistoryFsUniforms.waveParameters[v_296];
                  let v_299 = v_298.xy;
                  let v_300 = (dot(v_299, (v_13 + (v_94 * v_292))) - v_298.w);
                  let v_301 = sin(v_300);
                  let v_302 = v_298.z;
                  let v_303 = (length(v_299) * v_302);
                  let v_304 = (v_299 * ((v_302 * cos(v_300)) * (1.0f + ((2.0f * v_303) * v_301))));
                  v_294 = (v_297 + vec3<f32>((v_302 * (v_301 + (v_303 * ((v_301 * v_301) - 0.5f)))), v_304.x, v_304.y));
                  v_295 = (v_296 + 1i);
                }
              }
            }
            let v_305 = v_293;
            let v_306 = v_305.yz;
            let v_307 = dot(((v_306 + (vec2<f32>(v_290.y, v_291.y) * dot(v_306, v_94)))).xy, v_94);
            let v_308 = (v_171 * vec2<f32>(0.85000002384185791016f, 0.41999998688697814941f));
            let v_309 = floor(v_308);
            let v_310 = fract(v_308);
            let v_311 = ((v_310 * v_310) * (vec2<f32>(3.0f) - (v_310 * 2.0f)));
            let v_312 = v_311.x;
            let v_313 = mix(mix(fract((sin(dot(v_309, vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_309 + vec2<f32>(1.0f, 0.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_312), mix(fract((sin(dot((v_309 + vec2<f32>(0.0f, 1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_309 + vec2<f32>(1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_312), v_311.y);
            let v_314 = (v_171 * vec2<f32>(3.59999990463256835938f, 2.20000004768371582031f));
            let v_315 = floor(v_314);
            let v_316 = fract(v_314);
            let v_317 = ((v_316 * v_316) * (vec2<f32>(3.0f) - (v_316 * 2.0f)));
            let v_318 = v_317.x;
            let v_319 = smoothstep(0.23999999463558197021f, 0.74000000953674316406f, ((0.55000001192092895508f * v_313) + (0.44999998807907104492f * mix(mix(fract((sin(dot(v_315, vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_315 + vec2<f32>(1.0f, 0.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_318), mix(fract((sin(dot((v_315 + vec2<f32>(0.0f, 1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_315 + vec2<f32>(1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_318), v_317.y))));
            let v_320 = (smoothstep(0.34999999403953552246f, 4.19999980926513671875f, v_292) * v_265);
            let v_321 = (v_313 - 0.5f);
            let v_322 = smoothstep(0.09000000357627868652f, 0.30000001192092895508f, ((0.15999999642372131348f * v_321) - v_307));
            let v_323 = v_305.x;
            v_166 = max(v_186, max((((v_320 * v_322) * smoothstep(0.21999999880790710449f, 1.04999995231628417969f, v_323)) * v_319), ((((smoothstep(3.79999995231628417969f, 4.94999980926513671875f, v_292) * v_265) * smoothstep(-0.28000000119209289551f, 0.55000001192092895508f, (v_323 + (0.23999999463558197021f * v_321)))) * v_319) * 0.89999997615814208984f)));
            v_167 = v_170;
            v_168 = v_187;
          }
        }
        let v_324 = v_168;
        let v_325 = v_167;
        let v_326 = max(v_59, v_166);
        var v_327 : f32;
        if (v_62) {
          let v_328 = (v_94 * 2.0f);
          let v_329 = (v_9 + vec2<i32>(round(v_328)));
          var v_330 : bool;
          switch(0u) {
            default: {
              let v_331 = v_329.x;
              var v_332 : bool;
              if ((v_331 >= 0i)) {
                v_332 = (v_329.y < 0i);
              } else {
                v_332 = true;
              }
              var v_333 : bool;
              if (!(v_332)) {
                v_333 = (v_331 >= v_6);
              } else {
                v_333 = true;
              }
              var v_334 : bool;
              if (!(v_333)) {
                v_334 = (v_329.y >= v_7);
              } else {
                v_334 = true;
              }
              if (v_334) {
                v_330 = false;
                break;
              }
              v_330 = (textureSampleLevel(waterMask, waterMaskSmp, ((vec2<f32>(v_329) + vec2<f32>(0.5f)) / v_8), 0.0f).x <= 0.5f);
            }
          }
          var v_335 : bool;
          if (!(v_330)) {
            let v_336 = (v_9 + vec2<i32>(round((v_94 * 4.0f))));
            var v_337 : bool;
            switch(0u) {
              default: {
                let v_338 = v_336.x;
                var v_339 : bool;
                if ((v_338 >= 0i)) {
                  v_339 = (v_336.y < 0i);
                } else {
                  v_339 = true;
                }
                var v_340 : bool;
                if (!(v_339)) {
                  v_340 = (v_338 >= v_6);
                } else {
                  v_340 = true;
                }
                var v_341 : bool;
                if (!(v_340)) {
                  v_341 = (v_336.y >= v_7);
                } else {
                  v_341 = true;
                }
                if (v_341) {
                  v_337 = false;
                  break;
                }
                v_337 = (textureSampleLevel(waterMask, waterMaskSmp, ((vec2<f32>(v_336) + vec2<f32>(0.5f)) / v_8), 0.0f).x <= 0.5f);
              }
            }
            v_335 = v_337;
          } else {
            v_335 = true;
          }
          var v_342 : bool;
          if (!(v_335)) {
            let v_343 = (v_9 + vec2<i32>(round((v_328 + (v_325 * 2.0f)))));
            var v_344 : bool;
            switch(0u) {
              default: {
                let v_345 = v_343.x;
                var v_346 : bool;
                if ((v_345 >= 0i)) {
                  v_346 = (v_343.y < 0i);
                } else {
                  v_346 = true;
                }
                var v_347 : bool;
                if (!(v_346)) {
                  v_347 = (v_345 >= v_6);
                } else {
                  v_347 = true;
                }
                var v_348 : bool;
                if (!(v_347)) {
                  v_348 = (v_343.y >= v_7);
                } else {
                  v_348 = true;
                }
                if (v_348) {
                  v_344 = false;
                  break;
                }
                v_344 = (textureSampleLevel(waterMask, waterMaskSmp, ((vec2<f32>(v_343) + vec2<f32>(0.5f)) / v_8), 0.0f).x <= 0.5f);
              }
            }
            v_342 = v_344;
          } else {
            v_342 = true;
          }
          var v_349 : bool;
          if (!(v_342)) {
            let v_350 = (v_9 + vec2<i32>(round((v_328 - (v_325 * 2.0f)))));
            var v_351 : bool;
            switch(0u) {
              default: {
                let v_352 = v_350.x;
                var v_353 : bool;
                if ((v_352 >= 0i)) {
                  v_353 = (v_350.y < 0i);
                } else {
                  v_353 = true;
                }
                var v_354 : bool;
                if (!(v_353)) {
                  v_354 = (v_352 >= v_6);
                } else {
                  v_354 = true;
                }
                var v_355 : bool;
                if (!(v_354)) {
                  v_355 = (v_350.y >= v_7);
                } else {
                  v_355 = true;
                }
                if (v_355) {
                  v_351 = false;
                  break;
                }
                v_351 = (textureSampleLevel(waterMask, waterMaskSmp, ((vec2<f32>(v_350) + vec2<f32>(0.5f)) / v_8), 0.0f).x <= 0.5f);
              }
            }
            v_349 = v_351;
          } else {
            v_349 = true;
          }
          let v_356 = v_349;
          var v_357 : bool;
          if (!(v_356)) {
            let v_358 = (v_9 + vec2<i32>(round((v_94 * 8.0f))));
            var v_359 : bool;
            switch(0u) {
              default: {
                let v_360 = v_358.x;
                var v_361 : bool;
                if ((v_360 >= 0i)) {
                  v_361 = (v_358.y < 0i);
                } else {
                  v_361 = true;
                }
                var v_362 : bool;
                if (!(v_361)) {
                  v_362 = (v_360 >= v_6);
                } else {
                  v_362 = true;
                }
                var v_363 : bool;
                if (!(v_362)) {
                  v_363 = (v_358.y >= v_7);
                } else {
                  v_363 = true;
                }
                if (v_363) {
                  v_359 = false;
                  break;
                }
                v_359 = (textureSampleLevel(waterMask, waterMaskSmp, ((vec2<f32>(v_358) + vec2<f32>(0.5f)) / v_8), 0.0f).x <= 0.5f);
              }
            }
            v_357 = v_359;
          } else {
            v_357 = true;
          }
          var v_364 : bool;
          if (!(v_357)) {
            let v_365 = (v_9 + vec2<i32>(round((v_94 * 13.0f))));
            var v_366 : bool;
            switch(0u) {
              default: {
                let v_367 = v_365.x;
                var v_368 : bool;
                if ((v_367 >= 0i)) {
                  v_368 = (v_365.y < 0i);
                } else {
                  v_368 = true;
                }
                var v_369 : bool;
                if (!(v_368)) {
                  v_369 = (v_367 >= v_6);
                } else {
                  v_369 = true;
                }
                var v_370 : bool;
                if (!(v_369)) {
                  v_370 = (v_365.y >= v_7);
                } else {
                  v_370 = true;
                }
                if (v_370) {
                  v_366 = false;
                  break;
                }
                v_366 = (textureSampleLevel(waterMask, waterMaskSmp, ((vec2<f32>(v_365) + vec2<f32>(0.5f)) / v_8), 0.0f).x <= 0.5f);
              }
            }
            v_364 = v_366;
          } else {
            v_364 = true;
          }
          let v_371 = v_364;
          let v_372 = (v_9 - vec2<i32>(round((v_94 * 4.0f))));
          var v_373 : bool;
          switch(0u) {
            default: {
              let v_374 = v_372.x;
              var v_375 : bool;
              if ((v_374 >= 0i)) {
                v_375 = (v_372.y < 0i);
              } else {
                v_375 = true;
              }
              var v_376 : bool;
              if (!(v_375)) {
                v_376 = (v_374 >= v_6);
              } else {
                v_376 = true;
              }
              var v_377 : bool;
              if (!(v_376)) {
                v_377 = (v_372.y >= v_7);
              } else {
                v_377 = true;
              }
              if (v_377) {
                v_373 = false;
                break;
              }
              v_373 = (textureSampleLevel(waterMask, waterMaskSmp, ((vec2<f32>(v_372) + vec2<f32>(0.5f)) / v_8), 0.0f).x <= 0.5f);
            }
          }
          var v_378 : bool;
          if (!(v_373)) {
            let v_379 = (v_9 - vec2<i32>(round((v_94 * 10.0f))));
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
            v_378 = !(v_380);
          } else {
            v_378 = false;
          }
          var v_385 : f32;
          if (select(false, v_378, v_371)) {
            var v_386 : f32;
            switch(0u) {
              default: {
                if (v_324) {
                  v_386 = 1.0f;
                  break;
                }
                var v_387 : vec2<f32>;
                if (v_62) {
                  let v_388 = clamp(((v_13 - WaterHistoryFsUniforms.coastRect.xy) * v_61), vec2<f32>(), vec2<f32>(46.99900054931640625f));
                  let v_389 = vec2<u32>(v_388);
                  let v_390 = fract(v_388);
                  let v_391 = ((v_389.y * 48u) + v_389.x);
                  let v_392 = (vec2<f32>(f32(((WaterHistoryFsUniforms.coastNodes[(v_391 / 8u)][((v_391 / 2u) % 4u)] >> ((16u * (v_391 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                  let v_393 = (v_389 + vec2<u32>(1u, 0u));
                  let v_394 = ((v_393.y * 48u) + v_393.x);
                  let v_395 = (vec2<f32>(f32(((WaterHistoryFsUniforms.coastNodes[(v_394 / 8u)][((v_394 / 2u) % 4u)] >> ((16u * (v_394 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                  let v_396 = (v_389 + vec2<u32>(0u, 1u));
                  let v_397 = ((v_396.y * 48u) + v_396.x);
                  let v_398 = (vec2<f32>(f32(((WaterHistoryFsUniforms.coastNodes[(v_397 / 8u)][((v_397 / 2u) % 4u)] >> ((16u * (v_397 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                  let v_399 = (v_389 + vec2<u32>(1u));
                  let v_400 = ((v_399.y * 48u) + v_399.x);
                  let v_401 = (vec2<f32>(f32(((WaterHistoryFsUniforms.coastNodes[(v_400 / 8u)][((v_400 / 2u) % 4u)] >> ((16u * (v_400 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                  let v_402 = v_390.x;
                  let v_403 = vec2<f32>(v_402, v_402);
                  let v_404 = v_390.y;
                  v_387 = mix(mix(v_392, v_395, v_403), mix(v_398, v_401, v_403), vec2<f32>(v_404, v_404));
                } else {
                  v_387 = vec2<f32>(1.0f, 0.0f);
                }
                let v_405 = v_387;
                var v_406 : vec2<f32>;
                if (v_62) {
                  let v_407 = clamp((((v_13 - (v_94 * 18.0f)) - WaterHistoryFsUniforms.coastRect.xy) * v_61), vec2<f32>(), vec2<f32>(46.99900054931640625f));
                  let v_408 = vec2<u32>(v_407);
                  let v_409 = fract(v_407);
                  let v_410 = ((v_408.y * 48u) + v_408.x);
                  let v_411 = (vec2<f32>(f32(((WaterHistoryFsUniforms.coastNodes[(v_410 / 8u)][((v_410 / 2u) % 4u)] >> ((16u * (v_410 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                  let v_412 = (v_408 + vec2<u32>(1u, 0u));
                  let v_413 = ((v_412.y * 48u) + v_412.x);
                  let v_414 = (vec2<f32>(f32(((WaterHistoryFsUniforms.coastNodes[(v_413 / 8u)][((v_413 / 2u) % 4u)] >> ((16u * (v_413 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                  let v_415 = (v_408 + vec2<u32>(0u, 1u));
                  let v_416 = ((v_415.y * 48u) + v_415.x);
                  let v_417 = (vec2<f32>(f32(((WaterHistoryFsUniforms.coastNodes[(v_416 / 8u)][((v_416 / 2u) % 4u)] >> ((16u * (v_416 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                  let v_418 = (v_408 + vec2<u32>(1u));
                  let v_419 = ((v_418.y * 48u) + v_418.x);
                  let v_420 = (vec2<f32>(f32(((WaterHistoryFsUniforms.coastNodes[(v_419 / 8u)][((v_419 / 2u) % 4u)] >> ((16u * (v_419 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                  let v_421 = v_409.x;
                  let v_422 = vec2<f32>(v_421, v_421);
                  let v_423 = v_409.y;
                  v_406 = mix(mix(v_411, v_414, v_422), mix(v_417, v_420, v_422), vec2<f32>(v_423, v_423));
                } else {
                  v_406 = vec2<f32>(1.0f, 0.0f);
                }
                let v_424 = v_406;
                var v_425 : vec2<f32>;
                if (v_62) {
                  let v_426 = clamp((((v_13 - (v_94 * 30.0f)) - WaterHistoryFsUniforms.coastRect.xy) * v_61), vec2<f32>(), vec2<f32>(46.99900054931640625f));
                  let v_427 = vec2<u32>(v_426);
                  let v_428 = fract(v_426);
                  let v_429 = ((v_427.y * 48u) + v_427.x);
                  let v_430 = (vec2<f32>(f32(((WaterHistoryFsUniforms.coastNodes[(v_429 / 8u)][((v_429 / 2u) % 4u)] >> ((16u * (v_429 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                  let v_431 = (v_427 + vec2<u32>(1u, 0u));
                  let v_432 = ((v_431.y * 48u) + v_431.x);
                  let v_433 = (vec2<f32>(f32(((WaterHistoryFsUniforms.coastNodes[(v_432 / 8u)][((v_432 / 2u) % 4u)] >> ((16u * (v_432 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                  let v_434 = (v_427 + vec2<u32>(0u, 1u));
                  let v_435 = ((v_434.y * 48u) + v_434.x);
                  let v_436 = (vec2<f32>(f32(((WaterHistoryFsUniforms.coastNodes[(v_435 / 8u)][((v_435 / 2u) % 4u)] >> ((16u * (v_435 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                  let v_437 = (v_427 + vec2<u32>(1u));
                  let v_438 = ((v_437.y * 48u) + v_437.x);
                  let v_439 = (vec2<f32>(f32(((WaterHistoryFsUniforms.coastNodes[(v_438 / 8u)][((v_438 / 2u) % 4u)] >> ((16u * (v_438 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                  let v_440 = v_428.x;
                  let v_441 = vec2<f32>(v_440, v_440);
                  let v_442 = v_428.y;
                  v_425 = mix(mix(v_430, v_433, v_441), mix(v_436, v_439, v_441), vec2<f32>(v_442, v_442));
                } else {
                  v_425 = vec2<f32>(1.0f, 0.0f);
                }
                let v_443 = v_425;
                let v_444 = (smoothstep(0.10000000149011611938f, 0.41999998688697814941f, v_424.x) * smoothstep(0.34999999403953552246f, 0.80000001192092895508f, v_443.x));
                v_386 = max(smoothstep(0.28000000119209289551f, 0.72000002861022949219f, v_405.x), v_444);
              }
            }
            let v_445 = v_386;
            var v_446 : f32;
            if ((v_445 > 0.00999999977648258209f)) {
              var v_447 : vec2<f32>;
              if (v_62) {
                let v_448 = clamp(((v_13 - WaterHistoryFsUniforms.coastRect.xy) * v_61), vec2<f32>(), vec2<f32>(46.99900054931640625f));
                let v_449 = vec2<u32>(v_448);
                let v_450 = fract(v_448);
                let v_451 = ((v_449.y * 48u) + v_449.x);
                let v_452 = (vec2<f32>(0.0f, f32((((WaterHistoryFsUniforms.coastNodes[(v_451 / 8u)][((v_451 / 2u) % 4u)] >> ((16u * (v_451 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                let v_453 = (v_449 + vec2<u32>(1u, 0u));
                let v_454 = ((v_453.y * 48u) + v_453.x);
                let v_455 = (vec2<f32>(0.0f, f32((((WaterHistoryFsUniforms.coastNodes[(v_454 / 8u)][((v_454 / 2u) % 4u)] >> ((16u * (v_454 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                let v_456 = (v_449 + vec2<u32>(0u, 1u));
                let v_457 = ((v_456.y * 48u) + v_456.x);
                let v_458 = (vec2<f32>(0.0f, f32((((WaterHistoryFsUniforms.coastNodes[(v_457 / 8u)][((v_457 / 2u) % 4u)] >> ((16u * (v_457 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                let v_459 = (v_449 + vec2<u32>(1u));
                let v_460 = ((v_459.y * 48u) + v_459.x);
                let v_461 = (vec2<f32>(0.0f, f32((((WaterHistoryFsUniforms.coastNodes[(v_460 / 8u)][((v_460 / 2u) % 4u)] >> ((16u * (v_460 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                let v_462 = v_450.x;
                let v_463 = vec2<f32>(v_462, v_462);
                let v_464 = v_450.y;
                v_447 = mix(mix(v_452, v_455, v_463), mix(v_458, v_461, v_463), vec2<f32>(v_464, v_464));
              } else {
                v_447 = vec2<f32>(1.0f, 0.0f);
              }
              let v_465 = (v_13 + (v_94 * v_447.y));
              var v_466 : vec3<f32>;
              {
                var v_467 : vec3<f32>;
                v_467 = vec3<f32>();
                var v_468 : i32;
                v_468 = 0i;
                loop {
                  let v_469 = v_468;
                  let v_470 = v_467;
                  if ((v_469 < 10i)) {
                    continue;
                  } else {
                    v_466 = v_470;
                    break;
                  }

                  continuing {
                    let v_471 = WaterHistoryFsUniforms.waveParameters[v_469];
                    let v_472 = v_471.xy;
                    let v_473 = sin((dot(v_472, v_465) - v_471.w));
                    let v_474 = v_471.z;
                    v_467 = (v_470 + vec3<f32>((v_474 * (v_473 + ((length(v_472) * v_474) * ((v_473 * v_473) - 0.5f)))), 0.0f, 0.0f));
                    v_468 = (v_469 + 1i);
                  }
                }
              }
              let v_475 = v_466;
              let v_476 = (v_13 * 0.55000001192092895508f);
              let v_477 = floor(v_476);
              let v_478 = fract(v_476);
              let v_479 = ((v_478 * v_478) * (vec2<f32>(3.0f) - (v_478 * 2.0f)));
              let v_480 = v_479.x;
              let v_481 = (0.60000002384185791016f * mix(mix(fract((sin(dot(v_477, vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_477 + vec2<f32>(1.0f, 0.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_480), mix(fract((sin(dot((v_477 + vec2<f32>(0.0f, 1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_477 + vec2<f32>(1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_480), v_479.y));
              let v_482 = ((v_13 * 1.89999997615814208984f) + vec2<f32>(11.30000019073486328125f));
              let v_483 = floor(v_482);
              let v_484 = fract(v_482);
              let v_485 = ((v_484 * v_484) * (vec2<f32>(3.0f) - (v_484 * 2.0f)));
              let v_486 = v_485.x;
              let v_487 = (v_481 + (0.40000000596046447754f * mix(mix(fract((sin(dot(v_483, vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_483 + vec2<f32>(1.0f, 0.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_486), mix(fract((sin(dot((v_483 + vec2<f32>(0.0f, 1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_483 + vec2<f32>(1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_486), v_485.y)));
              let v_488 = smoothstep(-0.34999999403953552246f, 0.5f, (v_475.x + (0.30000001192092895508f * (v_487 - 0.5f))));
              var v_489 : f32;
              if (v_356) {
                v_489 = (0.30000001192092895508f + (0.69999998807907104492f * v_488));
              } else {
                v_489 = (0.85000002384185791016f * v_488);
              }
              v_446 = max(v_326, ((v_489 * v_445) * smoothstep(0.21999999880790710449f, 0.69999998807907104492f, v_487)));
            } else {
              v_446 = v_326;
            }
            v_385 = v_446;
          } else {
            v_385 = v_326;
          }
          v_327 = v_385;
        } else {
          v_327 = v_326;
        }
        v_60 = v_327;
      } else {
        v_60 = v_59;
      }
      let v_490 = v_60;
      let v_491 = WaterHistoryFsUniforms.stampRect.z;
      var v_492 : f32;
      var v_493 : f32;
      if ((v_491 > 0.0f)) {
        let v_494 = ((v_13 - WaterHistoryFsUniforms.stampRect.xy) * v_491);
        let v_495 = v_494.x;
        let v_496 = WaterHistoryFsUniforms.stampRect.w;
        var v_497 : bool;
        if ((v_495 >= v_496)) {
          v_497 = (v_494.y >= v_496);
        } else {
          v_497 = false;
        }
        var v_498 : bool;
        if (v_497) {
          v_498 = (v_495 <= (1.0f - v_496));
        } else {
          v_498 = false;
        }
        var v_499 : bool;
        if (v_498) {
          v_499 = (v_494.y <= (1.0f - v_496));
        } else {
          v_499 = false;
        }
        var v_500 : f32;
        var v_501 : f32;
        if (v_499) {
          let v_502 = textureSampleLevel(stampField, stampFieldSmp, v_494, 0.0f);
          let v_503 = v_502.x;
          let v_504 = (clamp(v_502.w, 0.0f, 1.0f) * clamp((v_503 * 3.33333325386047363281f), 0.0f, 1.0f));
          let v_505 = max(v_503, 0.0f);
          let v_506 = max(v_490, clamp((v_504 * WaterHistoryFsUniforms.foamCoefficients.y), 0.0f, 1.0f));
          v_500 = v_505;
          v_501 = v_506;
        } else {
          v_500 = 0.0f;
          v_501 = v_490;
        }
        let v_507 = v_501;
        v_492 = v_500;
        v_493 = v_507;
      } else {
        v_492 = 0.0f;
        v_493 = v_490;
      }
      let v_508 = v_493;
      let v_509 = v_492;
      var v_510 : vec4<f32>;
      switch(0u) {
        default: {
          let v_511 = (v_9 + v_35);
          let v_512 = v_511.x;
          var v_513 : bool;
          if ((v_512 >= 0i)) {
            v_513 = (v_511.y < 0i);
          } else {
            v_513 = true;
          }
          var v_514 : bool;
          if (!(v_513)) {
            v_514 = (v_512 >= v_6);
          } else {
            v_514 = true;
          }
          var v_515 : bool;
          if (!(v_514)) {
            v_515 = (v_511.y >= v_7);
          } else {
            v_515 = true;
          }
          if (v_515) {
            v_510 = vec4<f32>();
            break;
          }
          let v_516 = textureSampleLevel(previousState, previousStateSmp, ((vec2<f32>(v_511) + vec2<f32>(0.5f)) / v_8), 0.0f);
          var v_517 : vec4<f32>;
          if ((WaterHistoryFsUniforms.historyCounts.z != 0i)) {
            let v_518 = (2.00787401199340820312f * WaterHistoryFsUniforms.rippleCoefficients.z);
            var v_519 : vec4<f32> = vec4<f32>();
            v_519.y = ((v_516.y - 0.50196081399917602539f) * v_518);
            var v_520 : vec4<f32> = v_519;
            v_520.z = ((v_516.z - 0.50196081399917602539f) * v_518);
            v_517 = v_520;
          } else {
            v_517 = v_516;
          }
          v_510 = v_517;
        }
      }
      let v_521 = v_510;
      var v_522 : vec4<f32>;
      switch(0u) {
        default: {
          let v_523 = ((v_9 + vec2<i32>(1i, 0i)) + v_35);
          let v_524 = v_523.x;
          var v_525 : bool;
          if ((v_524 >= 0i)) {
            v_525 = (v_523.y < 0i);
          } else {
            v_525 = true;
          }
          var v_526 : bool;
          if (!(v_525)) {
            v_526 = (v_524 >= v_6);
          } else {
            v_526 = true;
          }
          var v_527 : bool;
          if (!(v_526)) {
            v_527 = (v_523.y >= v_7);
          } else {
            v_527 = true;
          }
          if (v_527) {
            v_522 = vec4<f32>();
            break;
          }
          let v_528 = textureSampleLevel(previousState, previousStateSmp, ((vec2<f32>(v_523) + vec2<f32>(0.5f)) / v_8), 0.0f);
          var v_529 : vec4<f32>;
          if ((WaterHistoryFsUniforms.historyCounts.z != 0i)) {
            var v_530 : vec4<f32> = vec4<f32>();
            v_530.y = ((v_528.y - 0.50196081399917602539f) * (2.00787401199340820312f * WaterHistoryFsUniforms.rippleCoefficients.z));
            v_529 = v_530;
          } else {
            v_529 = v_528;
          }
          v_522 = v_529;
        }
      }
      let v_531 = v_522.y;
      var v_532 : vec4<f32>;
      switch(0u) {
        default: {
          let v_533 = ((v_9 - vec2<i32>(1i, 0i)) + v_35);
          let v_534 = v_533.x;
          var v_535 : bool;
          if ((v_534 >= 0i)) {
            v_535 = (v_533.y < 0i);
          } else {
            v_535 = true;
          }
          var v_536 : bool;
          if (!(v_535)) {
            v_536 = (v_534 >= v_6);
          } else {
            v_536 = true;
          }
          var v_537 : bool;
          if (!(v_536)) {
            v_537 = (v_533.y >= v_7);
          } else {
            v_537 = true;
          }
          if (v_537) {
            v_532 = vec4<f32>();
            break;
          }
          let v_538 = textureSampleLevel(previousState, previousStateSmp, ((vec2<f32>(v_533) + vec2<f32>(0.5f)) / v_8), 0.0f);
          var v_539 : vec4<f32>;
          if ((WaterHistoryFsUniforms.historyCounts.z != 0i)) {
            var v_540 : vec4<f32> = vec4<f32>();
            v_540.y = ((v_538.y - 0.50196081399917602539f) * (2.00787401199340820312f * WaterHistoryFsUniforms.rippleCoefficients.z));
            v_539 = v_540;
          } else {
            v_539 = v_538;
          }
          v_532 = v_539;
        }
      }
      let v_541 = (v_531 + v_532.y);
      var v_542 : vec4<f32>;
      switch(0u) {
        default: {
          let v_543 = ((v_9 + vec2<i32>(0i, 1i)) + v_35);
          let v_544 = v_543.x;
          var v_545 : bool;
          if ((v_544 >= 0i)) {
            v_545 = (v_543.y < 0i);
          } else {
            v_545 = true;
          }
          var v_546 : bool;
          if (!(v_545)) {
            v_546 = (v_544 >= v_6);
          } else {
            v_546 = true;
          }
          var v_547 : bool;
          if (!(v_546)) {
            v_547 = (v_543.y >= v_7);
          } else {
            v_547 = true;
          }
          if (v_547) {
            v_542 = vec4<f32>();
            break;
          }
          let v_548 = textureSampleLevel(previousState, previousStateSmp, ((vec2<f32>(v_543) + vec2<f32>(0.5f)) / v_8), 0.0f);
          var v_549 : vec4<f32>;
          if ((WaterHistoryFsUniforms.historyCounts.z != 0i)) {
            var v_550 : vec4<f32> = vec4<f32>();
            v_550.y = ((v_548.y - 0.50196081399917602539f) * (2.00787401199340820312f * WaterHistoryFsUniforms.rippleCoefficients.z));
            v_549 = v_550;
          } else {
            v_549 = v_548;
          }
          v_542 = v_549;
        }
      }
      let v_551 = (v_541 + v_542.y);
      var v_552 : vec4<f32>;
      switch(0u) {
        default: {
          let v_553 = ((v_9 - vec2<i32>(0i, 1i)) + v_35);
          let v_554 = v_553.x;
          var v_555 : bool;
          if ((v_554 >= 0i)) {
            v_555 = (v_553.y < 0i);
          } else {
            v_555 = true;
          }
          var v_556 : bool;
          if (!(v_555)) {
            v_556 = (v_554 >= v_6);
          } else {
            v_556 = true;
          }
          var v_557 : bool;
          if (!(v_556)) {
            v_557 = (v_553.y >= v_7);
          } else {
            v_557 = true;
          }
          if (v_557) {
            v_552 = vec4<f32>();
            break;
          }
          let v_558 = textureSampleLevel(previousState, previousStateSmp, ((vec2<f32>(v_553) + vec2<f32>(0.5f)) / v_8), 0.0f);
          var v_559 : vec4<f32>;
          if ((WaterHistoryFsUniforms.historyCounts.z != 0i)) {
            var v_560 : vec4<f32> = vec4<f32>();
            v_560.y = ((v_558.y - 0.50196081399917602539f) * (2.00787401199340820312f * WaterHistoryFsUniforms.rippleCoefficients.z));
            v_559 = v_560;
          } else {
            v_559 = v_558;
          }
          v_552 = v_559;
        }
      }
      let v_561 = v_521.y;
      let v_562 = ((v_551 + v_552.y) - (4.0f * v_561));
      let v_563 = ((((2.0f * v_561) - v_521.z) + (WaterHistoryFsUniforms.rippleCoefficients.x * v_562)) * WaterHistoryFsUniforms.rippleCoefficients.y);
      var v_564 : f32;
      {
        var v_565 : f32;
        v_565 = v_563;
        var v_566 : i32;
        v_566 = 0i;
        loop {
          var v_567 : f32;
          let v_568 = v_566;
          let v_569 = v_565;
          if ((v_568 < 16i)) {
            if ((v_568 >= WaterHistoryFsUniforms.historyCounts.x)) {
              v_564 = v_569;
              break;
            }
            let v_570 = (distance(v_13, WaterHistoryFsUniforms.sources[v_568].xy) / WaterHistoryFsUniforms.sources[v_568].z);
            var v_571 : f32;
            if ((v_570 < 1.0f)) {
              v_571 = (v_569 + (WaterHistoryFsUniforms.sources[v_568].w * (1.0f - (v_570 * v_570))));
            } else {
              v_571 = v_569;
            }
            v_567 = v_571;
            continue;
          } else {
            v_564 = v_569;
            break;
          }

          continuing {
            v_565 = v_567;
            v_566 = (v_568 + 1i);
          }
        }
      }
      let v_572 = v_564;
      let v_573 = WaterHistoryFsUniforms.rain.w;
      var v_574 : bool;
      if ((v_573 > 0.0f)) {
        v_574 = (distance(v_13, WaterHistoryFsUniforms.rain.xy) < WaterHistoryFsUniforms.rain.z);
      } else {
        v_574 = false;
      }
      var v_575 : f32;
      if (v_574) {
        let v_576 = vec2<i32>(floor((v_13 / vec2<f32>(v_12, v_12))));
        let v_577 = WaterHistoryFsUniforms.historyParams.w;
        let v_578 = (((bitcast<u32>(v_576.x) * 1664525u) ^ (bitcast<u32>(v_576.y) * 22695477u)) ^ (bitcast<u32>(v_577) * 2654435761u));
        let v_579 = ((v_578 ^ (v_578 >> 16u)) * 2146121005u);
        let v_580 = ((v_579 ^ (v_579 >> 15u)) * 2221713035u);
        var v_581 : f32;
        if ((f32(((v_580 ^ (v_580 >> 16u)) & 16777215u)) < (v_573 * 16777216.0f))) {
          v_581 = (v_572 + WaterHistoryFsUniforms.rippleCoefficients.w);
        } else {
          v_581 = v_572;
        }
        v_575 = v_581;
      } else {
        v_575 = v_572;
      }
      let v_582 = v_575;
      let v_583 = WaterHistoryFsUniforms.rippleCoefficients.z;
      let v_584 = clamp(v_582, -(v_583), v_583);
      let v_585 = WaterHistoryFsUniforms.historyOrigin.w;
      var v_586 : bool;
      if ((v_585 > 0.0f)) {
        let v_587 = (v_9 + vec2<i32>(2i, 0i));
        var v_588 : bool;
        switch(0u) {
          default: {
            let v_589 = v_587.x;
            var v_590 : bool;
            if ((v_589 >= 0i)) {
              v_590 = (v_587.y < 0i);
            } else {
              v_590 = true;
            }
            var v_591 : bool;
            if (!(v_590)) {
              v_591 = (v_589 >= v_6);
            } else {
              v_591 = true;
            }
            var v_592 : bool;
            if (!(v_591)) {
              v_592 = (v_587.y >= v_7);
            } else {
              v_592 = true;
            }
            if (v_592) {
              v_588 = false;
              break;
            }
            v_588 = (textureSampleLevel(waterMask, waterMaskSmp, ((vec2<f32>(v_587) + vec2<f32>(0.5f)) / v_8), 0.0f).x <= 0.5f);
          }
        }
        var v_593 : bool;
        if (!(v_588)) {
          let v_594 = (v_9 - vec2<i32>(2i, 0i));
          var v_595 : bool;
          switch(0u) {
            default: {
              let v_596 = v_594.x;
              var v_597 : bool;
              if ((v_596 >= 0i)) {
                v_597 = (v_594.y < 0i);
              } else {
                v_597 = true;
              }
              var v_598 : bool;
              if (!(v_597)) {
                v_598 = (v_596 >= v_6);
              } else {
                v_598 = true;
              }
              var v_599 : bool;
              if (!(v_598)) {
                v_599 = (v_594.y >= v_7);
              } else {
                v_599 = true;
              }
              if (v_599) {
                v_595 = false;
                break;
              }
              v_595 = (textureSampleLevel(waterMask, waterMaskSmp, ((vec2<f32>(v_594) + vec2<f32>(0.5f)) / v_8), 0.0f).x <= 0.5f);
            }
          }
          v_593 = v_595;
        } else {
          v_593 = true;
        }
        var v_600 : bool;
        if (!(v_593)) {
          let v_601 = (v_9 + vec2<i32>(0i, 2i));
          var v_602 : bool;
          switch(0u) {
            default: {
              let v_603 = v_601.x;
              var v_604 : bool;
              if ((v_603 >= 0i)) {
                v_604 = (v_601.y < 0i);
              } else {
                v_604 = true;
              }
              var v_605 : bool;
              if (!(v_604)) {
                v_605 = (v_603 >= v_6);
              } else {
                v_605 = true;
              }
              var v_606 : bool;
              if (!(v_605)) {
                v_606 = (v_601.y >= v_7);
              } else {
                v_606 = true;
              }
              if (v_606) {
                v_602 = false;
                break;
              }
              v_602 = (textureSampleLevel(waterMask, waterMaskSmp, ((vec2<f32>(v_601) + vec2<f32>(0.5f)) / v_8), 0.0f).x <= 0.5f);
            }
          }
          v_600 = v_602;
        } else {
          v_600 = true;
        }
        var v_607 : bool;
        if (!(v_600)) {
          let v_608 = (v_9 - vec2<i32>(0i, 2i));
          var v_609 : bool;
          switch(0u) {
            default: {
              let v_610 = v_608.x;
              var v_611 : bool;
              if ((v_610 >= 0i)) {
                v_611 = (v_608.y < 0i);
              } else {
                v_611 = true;
              }
              var v_612 : bool;
              if (!(v_611)) {
                v_612 = (v_610 >= v_6);
              } else {
                v_612 = true;
              }
              var v_613 : bool;
              if (!(v_612)) {
                v_613 = (v_608.y >= v_7);
              } else {
                v_613 = true;
              }
              if (v_613) {
                v_609 = false;
                break;
              }
              v_609 = (textureSampleLevel(waterMask, waterMaskSmp, ((vec2<f32>(v_608) + vec2<f32>(0.5f)) / v_8), 0.0f).x <= 0.5f);
            }
          }
          v_607 = v_609;
        } else {
          v_607 = true;
        }
        v_586 = v_607;
      } else {
        v_586 = false;
      }
      var v_614 : f32;
      if (v_586) {
        v_614 = max(v_508, (smoothstep(0.05000000074505805969f, 0.20000000298023223877f, v_509) * v_585));
      } else {
        v_614 = v_508;
      }
      let v_615 = v_614;
      var v_616 : vec4<f32>;
      switch(0u) {
        default: {
          if ((WaterHistoryFsUniforms.historyCounts.z != 0i)) {
            let v_617 = max(v_583, 0.00000999999974737875f);
            v_616 = vec4<f32>(clamp(v_615, 0.0f, 1.0f), (0.50196081399917602539f + (clamp((v_584 / v_617), -1.0f, 1.0f) * 0.4980392158031463623f)), (0.50196081399917602539f + (clamp((v_561 / v_617), -1.0f, 1.0f) * 0.4980392158031463623f)), 0.0f);
            break;
          }
          v_616 = vec4<f32>(v_615, v_584, v_561, 0.0f);
        }
      }
      v_2 = v_616;
    }
  }
  v = v_2;
}

@fragment
fn main(@builtin(position) v_618 : vec4<f32>) -> @location(0u) vec4<f32> {
  main_inner(v_618);
  return v;
}
