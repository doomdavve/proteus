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
        var v_62 : vec2<f32>;
        var v_63 : vec2<f32>;
        var v_64 : vec2<f32>;
        if ((v_61 > 0.0f)) {
          let v_65 = clamp(((v_13 - WaterHistoryFsUniforms.coastRect.xy) * v_61), vec2<f32>(), vec2<f32>(46.99900054931640625f));
          let v_66 = vec2<u32>(v_65);
          let v_67 = fract(v_65);
          let v_68 = ((v_66.y * 48u) + v_66.x);
          let v_69 = (WaterHistoryFsUniforms.coastNodes[(v_68 / 8u)][((v_68 / 2u) % 4u)] >> ((16u * (v_68 % 2u)) & 31u));
          let v_70 = (vec2<f32>(f32((v_69 & 255u)), f32(((v_69 >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
          let v_71 = (v_66 + vec2<u32>(1u, 0u));
          let v_72 = ((v_71.y * 48u) + v_71.x);
          let v_73 = (WaterHistoryFsUniforms.coastNodes[(v_72 / 8u)][((v_72 / 2u) % 4u)] >> ((16u * (v_72 % 2u)) & 31u));
          let v_74 = (vec2<f32>(f32((v_73 & 255u)), f32(((v_73 >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
          let v_75 = (v_66 + vec2<u32>(0u, 1u));
          let v_76 = ((v_75.y * 48u) + v_75.x);
          let v_77 = (WaterHistoryFsUniforms.coastNodes[(v_76 / 8u)][((v_76 / 2u) % 4u)] >> ((16u * (v_76 % 2u)) & 31u));
          let v_78 = (vec2<f32>(f32((v_77 & 255u)), f32(((v_77 >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
          let v_79 = (v_66 + vec2<u32>(1u));
          let v_80 = ((v_79.y * 48u) + v_79.x);
          let v_81 = (WaterHistoryFsUniforms.coastNodes[(v_80 / 8u)][((v_80 / 2u) % 4u)] >> ((16u * (v_80 % 2u)) & 31u));
          let v_82 = (vec2<f32>(f32((v_81 & 255u)), f32(((v_81 >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
          let v_83 = v_67.x;
          let v_84 = vec2<f32>(v_83, v_83);
          let v_85 = v_67.y;
          let v_86 = vec2<f32>(v_85, v_85);
          let v_87 = mix(mix(v_70, v_74, v_84), mix(v_78, v_82, v_84), v_86);
          let v_88 = (mix((v_74 - v_70), (v_82 - v_78), v_86) * v_61);
          v_62 = (mix((v_78 - v_70), (v_82 - v_74), v_84) * v_61);
          v_63 = v_88;
          v_64 = v_87;
        } else {
          v_62 = vec2<f32>();
          v_63 = vec2<f32>();
          v_64 = vec2<f32>(1.0f, 0.0f);
        }
        let v_89 = v_64;
        let v_90 = v_63;
        let v_91 = v_62;
        let v_92 = normalize(WaterHistoryFsUniforms.waveParameters[0i].xy);
        var v_93 : vec3<f32>;
        {
          var v_94 : vec3<f32>;
          v_94 = vec3<f32>();
          var v_95 : i32;
          v_95 = 0i;
          loop {
            let v_96 = v_95;
            let v_97 = v_94;
            if ((v_96 < 10i)) {
              continue;
            } else {
              v_93 = v_97;
              break;
            }

            continuing {
              let v_98 = WaterHistoryFsUniforms.waveParameters[v_96];
              let v_99 = v_98.xy;
              let v_100 = (dot(v_99, (v_13 + (v_92 * v_89.y))) - v_98.w);
              let v_101 = sin(v_100);
              let v_102 = v_98.z;
              let v_103 = (length(v_99) * v_102);
              let v_104 = (v_99 * ((v_102 * cos(v_100)) * (1.0f + ((2.0f * v_103) * v_101))));
              v_94 = (v_97 + vec3<f32>((v_102 * (v_101 + (v_103 * ((v_101 * v_101) - 0.5f)))), v_104.x, v_104.y));
              v_95 = (v_96 + 1i);
            }
          }
        }
        let v_105 = v_93;
        let v_106 = v_105.yz;
        let v_107 = v_89.x;
        let v_108 = v_105.x;
        let v_109 = dot((((((v_106 + (vec2<f32>(v_90.y, v_91.y) * dot(v_106, v_92)))).xy * v_107) + (vec2<f32>(v_90.x, v_91.x) * v_108))).xy, v_92);
        let v_110 = vec2<f32>(dot(v_13, v_92), dot(v_13, vec2<f32>(-(v_92.y), v_92.x)));
        let v_111 = (v_110 * vec2<f32>(0.69999998807907104492f, 0.37000000476837158203f));
        let v_112 = floor(v_111);
        let v_113 = fract(v_111);
        let v_114 = ((v_113 * v_113) * (vec2<f32>(3.0f) - (v_113 * 2.0f)));
        let v_115 = v_114.x;
        let v_116 = mix(mix(fract((sin(dot(v_112, vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_112 + vec2<f32>(1.0f, 0.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_115), mix(fract((sin(dot((v_112 + vec2<f32>(0.0f, 1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_112 + vec2<f32>(1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_115), v_114.y);
        let v_117 = (v_110 * vec2<f32>(3.09999990463256835938f, 1.79999995231628417969f));
        let v_118 = floor(v_117);
        let v_119 = fract(v_117);
        let v_120 = ((v_119 * v_119) * (vec2<f32>(3.0f) - (v_119 * 2.0f)));
        let v_121 = v_120.x;
        let v_122 = mix(mix(fract((sin(dot(v_118, vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_118 + vec2<f32>(1.0f, 0.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_121), mix(fract((sin(dot((v_118 + vec2<f32>(0.0f, 1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_118 + vec2<f32>(1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_121), v_120.y);
        let v_123 = smoothstep(0.17000000178813934326f, 0.38999998569488525391f, ((0.18000000715255737305f * (v_116 - 0.5f)) - v_109));
        let v_124 = smoothstep(0.30000001192092895508f, 0.77999997138977050781f, ((0.55000001192092895508f * v_116) + (0.44999998807907104492f * v_122)));
        v_60 = max(v_59, ((smoothstep(0.60000002384185791016f, 1.70000004768371582031f, (v_108 * v_107)) * v_123) * v_124));
      } else {
        v_60 = v_59;
      }
      let v_125 = v_60;
      let v_126 = WaterHistoryFsUniforms.stampRect.z;
      var v_127 : f32;
      var v_128 : f32;
      if ((v_126 > 0.0f)) {
        let v_129 = ((v_13 - WaterHistoryFsUniforms.stampRect.xy) * v_126);
        let v_130 = v_129.x;
        let v_131 = WaterHistoryFsUniforms.stampRect.w;
        var v_132 : bool;
        if ((v_130 >= v_131)) {
          v_132 = (v_129.y >= v_131);
        } else {
          v_132 = false;
        }
        var v_133 : bool;
        if (v_132) {
          v_133 = (v_130 <= (1.0f - v_131));
        } else {
          v_133 = false;
        }
        var v_134 : bool;
        if (v_133) {
          v_134 = (v_129.y <= (1.0f - v_131));
        } else {
          v_134 = false;
        }
        var v_135 : f32;
        var v_136 : f32;
        if (v_134) {
          let v_137 = textureSampleLevel(stampField, stampFieldSmp, v_129, 0.0f);
          let v_138 = v_137.x;
          let v_139 = (clamp(v_137.w, 0.0f, 1.0f) * clamp((v_138 * 3.33333325386047363281f), 0.0f, 1.0f));
          let v_140 = max(v_138, 0.0f);
          let v_141 = max(v_125, clamp((v_139 * WaterHistoryFsUniforms.foamCoefficients.y), 0.0f, 1.0f));
          v_135 = v_140;
          v_136 = v_141;
        } else {
          v_135 = 0.0f;
          v_136 = v_125;
        }
        let v_142 = v_136;
        v_127 = v_135;
        v_128 = v_142;
      } else {
        v_127 = 0.0f;
        v_128 = v_125;
      }
      let v_143 = v_128;
      let v_144 = v_127;
      var v_145 : vec4<f32>;
      switch(0u) {
        default: {
          let v_146 = (v_9 + v_35);
          let v_147 = v_146.x;
          var v_148 : bool;
          if ((v_147 >= 0i)) {
            v_148 = (v_146.y < 0i);
          } else {
            v_148 = true;
          }
          var v_149 : bool;
          if (!(v_148)) {
            v_149 = (v_147 >= v_6);
          } else {
            v_149 = true;
          }
          var v_150 : bool;
          if (!(v_149)) {
            v_150 = (v_146.y >= v_7);
          } else {
            v_150 = true;
          }
          if (v_150) {
            v_145 = vec4<f32>();
            break;
          }
          let v_151 = textureSampleLevel(previousState, previousStateSmp, ((vec2<f32>(v_146) + vec2<f32>(0.5f)) / v_8), 0.0f);
          var v_152 : vec4<f32>;
          if ((WaterHistoryFsUniforms.historyCounts.z != 0i)) {
            let v_153 = (2.00787401199340820312f * WaterHistoryFsUniforms.rippleCoefficients.z);
            var v_154 : vec4<f32> = vec4<f32>();
            v_154.y = ((v_151.y - 0.50196081399917602539f) * v_153);
            var v_155 : vec4<f32> = v_154;
            v_155.z = ((v_151.z - 0.50196081399917602539f) * v_153);
            v_152 = v_155;
          } else {
            v_152 = v_151;
          }
          v_145 = v_152;
        }
      }
      let v_156 = v_145;
      var v_157 : vec4<f32>;
      switch(0u) {
        default: {
          let v_158 = ((v_9 + vec2<i32>(1i, 0i)) + v_35);
          let v_159 = v_158.x;
          var v_160 : bool;
          if ((v_159 >= 0i)) {
            v_160 = (v_158.y < 0i);
          } else {
            v_160 = true;
          }
          var v_161 : bool;
          if (!(v_160)) {
            v_161 = (v_159 >= v_6);
          } else {
            v_161 = true;
          }
          var v_162 : bool;
          if (!(v_161)) {
            v_162 = (v_158.y >= v_7);
          } else {
            v_162 = true;
          }
          if (v_162) {
            v_157 = vec4<f32>();
            break;
          }
          let v_163 = textureSampleLevel(previousState, previousStateSmp, ((vec2<f32>(v_158) + vec2<f32>(0.5f)) / v_8), 0.0f);
          var v_164 : vec4<f32>;
          if ((WaterHistoryFsUniforms.historyCounts.z != 0i)) {
            var v_165 : vec4<f32> = vec4<f32>();
            v_165.y = ((v_163.y - 0.50196081399917602539f) * (2.00787401199340820312f * WaterHistoryFsUniforms.rippleCoefficients.z));
            v_164 = v_165;
          } else {
            v_164 = v_163;
          }
          v_157 = v_164;
        }
      }
      let v_166 = v_157.y;
      var v_167 : vec4<f32>;
      switch(0u) {
        default: {
          let v_168 = ((v_9 - vec2<i32>(1i, 0i)) + v_35);
          let v_169 = v_168.x;
          var v_170 : bool;
          if ((v_169 >= 0i)) {
            v_170 = (v_168.y < 0i);
          } else {
            v_170 = true;
          }
          var v_171 : bool;
          if (!(v_170)) {
            v_171 = (v_169 >= v_6);
          } else {
            v_171 = true;
          }
          var v_172 : bool;
          if (!(v_171)) {
            v_172 = (v_168.y >= v_7);
          } else {
            v_172 = true;
          }
          if (v_172) {
            v_167 = vec4<f32>();
            break;
          }
          let v_173 = textureSampleLevel(previousState, previousStateSmp, ((vec2<f32>(v_168) + vec2<f32>(0.5f)) / v_8), 0.0f);
          var v_174 : vec4<f32>;
          if ((WaterHistoryFsUniforms.historyCounts.z != 0i)) {
            var v_175 : vec4<f32> = vec4<f32>();
            v_175.y = ((v_173.y - 0.50196081399917602539f) * (2.00787401199340820312f * WaterHistoryFsUniforms.rippleCoefficients.z));
            v_174 = v_175;
          } else {
            v_174 = v_173;
          }
          v_167 = v_174;
        }
      }
      let v_176 = (v_166 + v_167.y);
      var v_177 : vec4<f32>;
      switch(0u) {
        default: {
          let v_178 = ((v_9 + vec2<i32>(0i, 1i)) + v_35);
          let v_179 = v_178.x;
          var v_180 : bool;
          if ((v_179 >= 0i)) {
            v_180 = (v_178.y < 0i);
          } else {
            v_180 = true;
          }
          var v_181 : bool;
          if (!(v_180)) {
            v_181 = (v_179 >= v_6);
          } else {
            v_181 = true;
          }
          var v_182 : bool;
          if (!(v_181)) {
            v_182 = (v_178.y >= v_7);
          } else {
            v_182 = true;
          }
          if (v_182) {
            v_177 = vec4<f32>();
            break;
          }
          let v_183 = textureSampleLevel(previousState, previousStateSmp, ((vec2<f32>(v_178) + vec2<f32>(0.5f)) / v_8), 0.0f);
          var v_184 : vec4<f32>;
          if ((WaterHistoryFsUniforms.historyCounts.z != 0i)) {
            var v_185 : vec4<f32> = vec4<f32>();
            v_185.y = ((v_183.y - 0.50196081399917602539f) * (2.00787401199340820312f * WaterHistoryFsUniforms.rippleCoefficients.z));
            v_184 = v_185;
          } else {
            v_184 = v_183;
          }
          v_177 = v_184;
        }
      }
      let v_186 = (v_176 + v_177.y);
      var v_187 : vec4<f32>;
      switch(0u) {
        default: {
          let v_188 = ((v_9 - vec2<i32>(0i, 1i)) + v_35);
          let v_189 = v_188.x;
          var v_190 : bool;
          if ((v_189 >= 0i)) {
            v_190 = (v_188.y < 0i);
          } else {
            v_190 = true;
          }
          var v_191 : bool;
          if (!(v_190)) {
            v_191 = (v_189 >= v_6);
          } else {
            v_191 = true;
          }
          var v_192 : bool;
          if (!(v_191)) {
            v_192 = (v_188.y >= v_7);
          } else {
            v_192 = true;
          }
          if (v_192) {
            v_187 = vec4<f32>();
            break;
          }
          let v_193 = textureSampleLevel(previousState, previousStateSmp, ((vec2<f32>(v_188) + vec2<f32>(0.5f)) / v_8), 0.0f);
          var v_194 : vec4<f32>;
          if ((WaterHistoryFsUniforms.historyCounts.z != 0i)) {
            var v_195 : vec4<f32> = vec4<f32>();
            v_195.y = ((v_193.y - 0.50196081399917602539f) * (2.00787401199340820312f * WaterHistoryFsUniforms.rippleCoefficients.z));
            v_194 = v_195;
          } else {
            v_194 = v_193;
          }
          v_187 = v_194;
        }
      }
      let v_196 = v_156.y;
      let v_197 = ((v_186 + v_187.y) - (4.0f * v_196));
      let v_198 = ((((2.0f * v_196) - v_156.z) + (WaterHistoryFsUniforms.rippleCoefficients.x * v_197)) * WaterHistoryFsUniforms.rippleCoefficients.y);
      var v_199 : f32;
      {
        var v_200 : f32;
        v_200 = v_198;
        var v_201 : i32;
        v_201 = 0i;
        loop {
          var v_202 : f32;
          let v_203 = v_201;
          let v_204 = v_200;
          if ((v_203 < 16i)) {
            if ((v_203 >= WaterHistoryFsUniforms.historyCounts.x)) {
              v_199 = v_204;
              break;
            }
            let v_205 = (distance(v_13, WaterHistoryFsUniforms.sources[v_203].xy) / WaterHistoryFsUniforms.sources[v_203].z);
            var v_206 : f32;
            if ((v_205 < 1.0f)) {
              v_206 = (v_204 + (WaterHistoryFsUniforms.sources[v_203].w * (1.0f - (v_205 * v_205))));
            } else {
              v_206 = v_204;
            }
            v_202 = v_206;
            continue;
          } else {
            v_199 = v_204;
            break;
          }

          continuing {
            v_200 = v_202;
            v_201 = (v_203 + 1i);
          }
        }
      }
      let v_207 = v_199;
      let v_208 = WaterHistoryFsUniforms.rain.w;
      var v_209 : bool;
      if ((v_208 > 0.0f)) {
        v_209 = (distance(v_13, WaterHistoryFsUniforms.rain.xy) < WaterHistoryFsUniforms.rain.z);
      } else {
        v_209 = false;
      }
      var v_210 : f32;
      if (v_209) {
        let v_211 = vec2<i32>(floor((v_13 / vec2<f32>(v_12, v_12))));
        let v_212 = WaterHistoryFsUniforms.historyParams.w;
        let v_213 = (((bitcast<u32>(v_211.x) * 1664525u) ^ (bitcast<u32>(v_211.y) * 22695477u)) ^ (bitcast<u32>(v_212) * 2654435761u));
        let v_214 = ((v_213 ^ (v_213 >> 16u)) * 2146121005u);
        let v_215 = ((v_214 ^ (v_214 >> 15u)) * 2221713035u);
        var v_216 : f32;
        if ((f32(((v_215 ^ (v_215 >> 16u)) & 16777215u)) < (v_208 * 16777216.0f))) {
          v_216 = (v_207 + WaterHistoryFsUniforms.rippleCoefficients.w);
        } else {
          v_216 = v_207;
        }
        v_210 = v_216;
      } else {
        v_210 = v_207;
      }
      let v_217 = v_210;
      let v_218 = WaterHistoryFsUniforms.rippleCoefficients.z;
      let v_219 = clamp(v_217, -(v_218), v_218);
      let v_220 = WaterHistoryFsUniforms.historyOrigin.w;
      var v_221 : bool;
      if ((v_220 > 0.0f)) {
        let v_222 = (v_9 + vec2<i32>(2i, 0i));
        var v_223 : bool;
        switch(0u) {
          default: {
            let v_224 = v_222.x;
            var v_225 : bool;
            if ((v_224 >= 0i)) {
              v_225 = (v_222.y < 0i);
            } else {
              v_225 = true;
            }
            var v_226 : bool;
            if (!(v_225)) {
              v_226 = (v_224 >= v_6);
            } else {
              v_226 = true;
            }
            var v_227 : bool;
            if (!(v_226)) {
              v_227 = (v_222.y >= v_7);
            } else {
              v_227 = true;
            }
            if (v_227) {
              v_223 = false;
              break;
            }
            v_223 = (textureSampleLevel(waterMask, waterMaskSmp, ((vec2<f32>(v_222) + vec2<f32>(0.5f)) / v_8), 0.0f).x <= 0.5f);
          }
        }
        var v_228 : bool;
        if (!(v_223)) {
          let v_229 = (v_9 - vec2<i32>(2i, 0i));
          var v_230 : bool;
          switch(0u) {
            default: {
              let v_231 = v_229.x;
              var v_232 : bool;
              if ((v_231 >= 0i)) {
                v_232 = (v_229.y < 0i);
              } else {
                v_232 = true;
              }
              var v_233 : bool;
              if (!(v_232)) {
                v_233 = (v_231 >= v_6);
              } else {
                v_233 = true;
              }
              var v_234 : bool;
              if (!(v_233)) {
                v_234 = (v_229.y >= v_7);
              } else {
                v_234 = true;
              }
              if (v_234) {
                v_230 = false;
                break;
              }
              v_230 = (textureSampleLevel(waterMask, waterMaskSmp, ((vec2<f32>(v_229) + vec2<f32>(0.5f)) / v_8), 0.0f).x <= 0.5f);
            }
          }
          v_228 = v_230;
        } else {
          v_228 = true;
        }
        var v_235 : bool;
        if (!(v_228)) {
          let v_236 = (v_9 + vec2<i32>(0i, 2i));
          var v_237 : bool;
          switch(0u) {
            default: {
              let v_238 = v_236.x;
              var v_239 : bool;
              if ((v_238 >= 0i)) {
                v_239 = (v_236.y < 0i);
              } else {
                v_239 = true;
              }
              var v_240 : bool;
              if (!(v_239)) {
                v_240 = (v_238 >= v_6);
              } else {
                v_240 = true;
              }
              var v_241 : bool;
              if (!(v_240)) {
                v_241 = (v_236.y >= v_7);
              } else {
                v_241 = true;
              }
              if (v_241) {
                v_237 = false;
                break;
              }
              v_237 = (textureSampleLevel(waterMask, waterMaskSmp, ((vec2<f32>(v_236) + vec2<f32>(0.5f)) / v_8), 0.0f).x <= 0.5f);
            }
          }
          v_235 = v_237;
        } else {
          v_235 = true;
        }
        var v_242 : bool;
        if (!(v_235)) {
          let v_243 = (v_9 - vec2<i32>(0i, 2i));
          var v_244 : bool;
          switch(0u) {
            default: {
              let v_245 = v_243.x;
              var v_246 : bool;
              if ((v_245 >= 0i)) {
                v_246 = (v_243.y < 0i);
              } else {
                v_246 = true;
              }
              var v_247 : bool;
              if (!(v_246)) {
                v_247 = (v_245 >= v_6);
              } else {
                v_247 = true;
              }
              var v_248 : bool;
              if (!(v_247)) {
                v_248 = (v_243.y >= v_7);
              } else {
                v_248 = true;
              }
              if (v_248) {
                v_244 = false;
                break;
              }
              v_244 = (textureSampleLevel(waterMask, waterMaskSmp, ((vec2<f32>(v_243) + vec2<f32>(0.5f)) / v_8), 0.0f).x <= 0.5f);
            }
          }
          v_242 = v_244;
        } else {
          v_242 = true;
        }
        v_221 = v_242;
      } else {
        v_221 = false;
      }
      var v_249 : f32;
      if (v_221) {
        v_249 = max(v_143, (smoothstep(0.05000000074505805969f, 0.20000000298023223877f, v_144) * v_220));
      } else {
        v_249 = v_143;
      }
      let v_250 = v_249;
      var v_251 : vec4<f32>;
      switch(0u) {
        default: {
          if ((WaterHistoryFsUniforms.historyCounts.z != 0i)) {
            let v_252 = max(v_218, 0.00000999999974737875f);
            v_251 = vec4<f32>(clamp(v_250, 0.0f, 1.0f), (0.50196081399917602539f + (clamp((v_219 / v_252), -1.0f, 1.0f) * 0.4980392158031463623f)), (0.50196081399917602539f + (clamp((v_196 / v_252), -1.0f, 1.0f) * 0.4980392158031463623f)), 0.0f);
            break;
          }
          v_251 = vec4<f32>(v_250, v_219, v_196, 0.0f);
        }
      }
      v_2 = v_251;
    }
  }
  v = v_2;
}

@fragment
fn main(@builtin(position) v_253 : vec4<f32>) -> @location(0u) vec4<f32> {
  main_inner(v_253);
  return v;
}
