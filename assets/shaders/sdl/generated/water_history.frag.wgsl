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
        let v_61 = normalize(WaterHistoryFsUniforms.waveParameters[0i].xy);
        let v_62 = WaterHistoryFsUniforms.coastRect.z;
        var v_63 : vec2<f32>;
        var v_64 : vec2<f32>;
        var v_65 : vec2<f32>;
        var v_66 : vec2<f32>;
        if ((v_62 > 0.0f)) {
          let v_67 = clamp(((v_13 - WaterHistoryFsUniforms.coastRect.xy) * v_62), vec2<f32>(), vec2<f32>(46.99900054931640625f));
          let v_68 = vec2<u32>(v_67);
          let v_69 = fract(v_67);
          let v_70 = ((v_68.y * 48u) + v_68.x);
          let v_71 = (WaterHistoryFsUniforms.coastNodes[(v_70 / 8u)][((v_70 / 2u) % 4u)] >> ((16u * (v_70 % 2u)) & 31u));
          let v_72 = (vec2<f32>(f32((v_71 & 255u)), f32(((v_71 >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
          let v_73 = (v_68 + vec2<u32>(1u, 0u));
          let v_74 = ((v_73.y * 48u) + v_73.x);
          let v_75 = (WaterHistoryFsUniforms.coastNodes[(v_74 / 8u)][((v_74 / 2u) % 4u)] >> ((16u * (v_74 % 2u)) & 31u));
          let v_76 = (vec2<f32>(f32((v_75 & 255u)), f32(((v_75 >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
          let v_77 = (v_68 + vec2<u32>(0u, 1u));
          let v_78 = ((v_77.y * 48u) + v_77.x);
          let v_79 = (WaterHistoryFsUniforms.coastNodes[(v_78 / 8u)][((v_78 / 2u) % 4u)] >> ((16u * (v_78 % 2u)) & 31u));
          let v_80 = (vec2<f32>(f32((v_79 & 255u)), f32(((v_79 >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
          let v_81 = (v_68 + vec2<u32>(1u));
          let v_82 = ((v_81.y * 48u) + v_81.x);
          let v_83 = (WaterHistoryFsUniforms.coastNodes[(v_82 / 8u)][((v_82 / 2u) % 4u)] >> ((16u * (v_82 % 2u)) & 31u));
          let v_84 = (vec2<f32>(f32((v_83 & 255u)), f32(((v_83 >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
          let v_85 = v_69.x;
          let v_86 = vec2<f32>(v_85, v_85);
          let v_87 = v_69.y;
          let v_88 = vec2<f32>(v_87, v_87);
          let v_89 = mix(mix(v_72, v_76, v_86), mix(v_80, v_84, v_86), v_88);
          let v_90 = (mix((v_76 - v_72), (v_84 - v_80), v_88) * v_62);
          let v_91 = (mix((v_80 - v_72), (v_84 - v_76), v_86) * v_62);
          v_63 = v_89;
          v_64 = v_91;
          v_65 = v_90;
          v_66 = (v_13 + (v_61 * v_89.y));
        } else {
          v_63 = vec2<f32>(1.0f, 0.0f);
          v_64 = vec2<f32>();
          v_65 = vec2<f32>();
          v_66 = v_13;
        }
        let v_92 = v_66;
        let v_93 = v_65;
        let v_94 = v_64;
        let v_95 = v_63;
        var v_96 : vec3<f32>;
        {
          var v_97 : vec3<f32>;
          v_97 = vec3<f32>();
          var v_98 : i32;
          v_98 = 0i;
          loop {
            let v_99 = v_98;
            let v_100 = v_97;
            if ((v_99 < 10i)) {
              continue;
            } else {
              v_96 = v_100;
              break;
            }

            continuing {
              let v_101 = WaterHistoryFsUniforms.waveParameters[v_99];
              let v_102 = v_101.xy;
              let v_103 = (dot(v_102, v_92) - v_101.w);
              let v_104 = sin(v_103);
              let v_105 = v_101.z;
              let v_106 = (length(v_102) * v_105);
              let v_107 = (v_102 * ((v_105 * cos(v_103)) * (1.0f + ((2.0f * v_106) * v_104))));
              v_97 = (v_100 + vec3<f32>((v_105 * (v_104 + (v_106 * ((v_104 * v_104) - 0.5f)))), v_107.x, v_107.y));
              v_98 = (v_99 + 1i);
            }
          }
        }
        let v_108 = v_96;
        let v_109 = v_108.yz;
        let v_110 = v_95.x;
        let v_111 = v_108.x;
        let v_112 = dot((((((v_109 + (vec2<f32>(v_93.y, v_94.y) * dot(v_109, v_61)))).xy * v_110) + (vec2<f32>(v_93.x, v_94.x) * v_111))).xy, v_61);
        let v_113 = vec2<f32>(dot(v_13, v_61), dot(v_13, vec2<f32>(-(v_61.y), v_61.x)));
        let v_114 = (v_113 * vec2<f32>(0.69999998807907104492f, 0.37000000476837158203f));
        let v_115 = floor(v_114);
        let v_116 = fract(v_114);
        let v_117 = ((v_116 * v_116) * (vec2<f32>(3.0f) - (v_116 * 2.0f)));
        let v_118 = v_117.x;
        let v_119 = mix(mix(fract((sin(dot(v_115, vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_115 + vec2<f32>(1.0f, 0.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_118), mix(fract((sin(dot((v_115 + vec2<f32>(0.0f, 1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_115 + vec2<f32>(1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_118), v_117.y);
        let v_120 = (v_113 * vec2<f32>(3.09999990463256835938f, 1.79999995231628417969f));
        let v_121 = floor(v_120);
        let v_122 = fract(v_120);
        let v_123 = ((v_122 * v_122) * (vec2<f32>(3.0f) - (v_122 * 2.0f)));
        let v_124 = v_123.x;
        let v_125 = mix(mix(fract((sin(dot(v_121, vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_121 + vec2<f32>(1.0f, 0.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_124), mix(fract((sin(dot((v_121 + vec2<f32>(0.0f, 1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_121 + vec2<f32>(1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_124), v_123.y);
        let v_126 = smoothstep(0.17000000178813934326f, 0.38999998569488525391f, ((0.18000000715255737305f * (v_119 - 0.5f)) - v_112));
        let v_127 = smoothstep(0.30000001192092895508f, 0.77999997138977050781f, ((0.55000001192092895508f * v_119) + (0.44999998807907104492f * v_125)));
        v_60 = max(v_59, ((smoothstep(0.60000002384185791016f, 1.70000004768371582031f, (v_111 * v_110)) * v_126) * v_127));
      } else {
        v_60 = v_59;
      }
      let v_128 = v_60;
      let v_129 = WaterHistoryFsUniforms.stampRect.z;
      var v_130 : f32;
      var v_131 : f32;
      if ((v_129 > 0.0f)) {
        let v_132 = ((v_13 - WaterHistoryFsUniforms.stampRect.xy) * v_129);
        let v_133 = v_132.x;
        let v_134 = WaterHistoryFsUniforms.stampRect.w;
        var v_135 : bool;
        if ((v_133 >= v_134)) {
          v_135 = (v_132.y >= v_134);
        } else {
          v_135 = false;
        }
        var v_136 : bool;
        if (v_135) {
          v_136 = (v_133 <= (1.0f - v_134));
        } else {
          v_136 = false;
        }
        var v_137 : bool;
        if (v_136) {
          v_137 = (v_132.y <= (1.0f - v_134));
        } else {
          v_137 = false;
        }
        var v_138 : f32;
        var v_139 : f32;
        if (v_137) {
          let v_140 = textureSampleLevel(stampField, stampFieldSmp, v_132, 0.0f);
          let v_141 = v_140.x;
          let v_142 = (clamp(v_140.w, 0.0f, 1.0f) * clamp((v_141 * 3.33333325386047363281f), 0.0f, 1.0f));
          let v_143 = max(v_141, 0.0f);
          let v_144 = max(v_128, clamp((v_142 * WaterHistoryFsUniforms.foamCoefficients.y), 0.0f, 1.0f));
          v_138 = v_143;
          v_139 = v_144;
        } else {
          v_138 = 0.0f;
          v_139 = v_128;
        }
        let v_145 = v_139;
        v_130 = v_138;
        v_131 = v_145;
      } else {
        v_130 = 0.0f;
        v_131 = v_128;
      }
      let v_146 = v_131;
      let v_147 = v_130;
      var v_148 : vec4<f32>;
      switch(0u) {
        default: {
          let v_149 = (v_9 + v_35);
          let v_150 = v_149.x;
          var v_151 : bool;
          if ((v_150 >= 0i)) {
            v_151 = (v_149.y < 0i);
          } else {
            v_151 = true;
          }
          var v_152 : bool;
          if (!(v_151)) {
            v_152 = (v_150 >= v_6);
          } else {
            v_152 = true;
          }
          var v_153 : bool;
          if (!(v_152)) {
            v_153 = (v_149.y >= v_7);
          } else {
            v_153 = true;
          }
          if (v_153) {
            v_148 = vec4<f32>();
            break;
          }
          let v_154 = textureSampleLevel(previousState, previousStateSmp, ((vec2<f32>(v_149) + vec2<f32>(0.5f)) / v_8), 0.0f);
          var v_155 : vec4<f32>;
          if ((WaterHistoryFsUniforms.historyCounts.z != 0i)) {
            let v_156 = (2.00787401199340820312f * WaterHistoryFsUniforms.rippleCoefficients.z);
            var v_157 : vec4<f32> = vec4<f32>();
            v_157.y = ((v_154.y - 0.50196081399917602539f) * v_156);
            var v_158 : vec4<f32> = v_157;
            v_158.z = ((v_154.z - 0.50196081399917602539f) * v_156);
            v_155 = v_158;
          } else {
            v_155 = v_154;
          }
          v_148 = v_155;
        }
      }
      let v_159 = v_148;
      var v_160 : vec4<f32>;
      switch(0u) {
        default: {
          let v_161 = ((v_9 + vec2<i32>(1i, 0i)) + v_35);
          let v_162 = v_161.x;
          var v_163 : bool;
          if ((v_162 >= 0i)) {
            v_163 = (v_161.y < 0i);
          } else {
            v_163 = true;
          }
          var v_164 : bool;
          if (!(v_163)) {
            v_164 = (v_162 >= v_6);
          } else {
            v_164 = true;
          }
          var v_165 : bool;
          if (!(v_164)) {
            v_165 = (v_161.y >= v_7);
          } else {
            v_165 = true;
          }
          if (v_165) {
            v_160 = vec4<f32>();
            break;
          }
          let v_166 = textureSampleLevel(previousState, previousStateSmp, ((vec2<f32>(v_161) + vec2<f32>(0.5f)) / v_8), 0.0f);
          var v_167 : vec4<f32>;
          if ((WaterHistoryFsUniforms.historyCounts.z != 0i)) {
            var v_168 : vec4<f32> = vec4<f32>();
            v_168.y = ((v_166.y - 0.50196081399917602539f) * (2.00787401199340820312f * WaterHistoryFsUniforms.rippleCoefficients.z));
            v_167 = v_168;
          } else {
            v_167 = v_166;
          }
          v_160 = v_167;
        }
      }
      let v_169 = v_160.y;
      var v_170 : vec4<f32>;
      switch(0u) {
        default: {
          let v_171 = ((v_9 - vec2<i32>(1i, 0i)) + v_35);
          let v_172 = v_171.x;
          var v_173 : bool;
          if ((v_172 >= 0i)) {
            v_173 = (v_171.y < 0i);
          } else {
            v_173 = true;
          }
          var v_174 : bool;
          if (!(v_173)) {
            v_174 = (v_172 >= v_6);
          } else {
            v_174 = true;
          }
          var v_175 : bool;
          if (!(v_174)) {
            v_175 = (v_171.y >= v_7);
          } else {
            v_175 = true;
          }
          if (v_175) {
            v_170 = vec4<f32>();
            break;
          }
          let v_176 = textureSampleLevel(previousState, previousStateSmp, ((vec2<f32>(v_171) + vec2<f32>(0.5f)) / v_8), 0.0f);
          var v_177 : vec4<f32>;
          if ((WaterHistoryFsUniforms.historyCounts.z != 0i)) {
            var v_178 : vec4<f32> = vec4<f32>();
            v_178.y = ((v_176.y - 0.50196081399917602539f) * (2.00787401199340820312f * WaterHistoryFsUniforms.rippleCoefficients.z));
            v_177 = v_178;
          } else {
            v_177 = v_176;
          }
          v_170 = v_177;
        }
      }
      let v_179 = (v_169 + v_170.y);
      var v_180 : vec4<f32>;
      switch(0u) {
        default: {
          let v_181 = ((v_9 + vec2<i32>(0i, 1i)) + v_35);
          let v_182 = v_181.x;
          var v_183 : bool;
          if ((v_182 >= 0i)) {
            v_183 = (v_181.y < 0i);
          } else {
            v_183 = true;
          }
          var v_184 : bool;
          if (!(v_183)) {
            v_184 = (v_182 >= v_6);
          } else {
            v_184 = true;
          }
          var v_185 : bool;
          if (!(v_184)) {
            v_185 = (v_181.y >= v_7);
          } else {
            v_185 = true;
          }
          if (v_185) {
            v_180 = vec4<f32>();
            break;
          }
          let v_186 = textureSampleLevel(previousState, previousStateSmp, ((vec2<f32>(v_181) + vec2<f32>(0.5f)) / v_8), 0.0f);
          var v_187 : vec4<f32>;
          if ((WaterHistoryFsUniforms.historyCounts.z != 0i)) {
            var v_188 : vec4<f32> = vec4<f32>();
            v_188.y = ((v_186.y - 0.50196081399917602539f) * (2.00787401199340820312f * WaterHistoryFsUniforms.rippleCoefficients.z));
            v_187 = v_188;
          } else {
            v_187 = v_186;
          }
          v_180 = v_187;
        }
      }
      let v_189 = (v_179 + v_180.y);
      var v_190 : vec4<f32>;
      switch(0u) {
        default: {
          let v_191 = ((v_9 - vec2<i32>(0i, 1i)) + v_35);
          let v_192 = v_191.x;
          var v_193 : bool;
          if ((v_192 >= 0i)) {
            v_193 = (v_191.y < 0i);
          } else {
            v_193 = true;
          }
          var v_194 : bool;
          if (!(v_193)) {
            v_194 = (v_192 >= v_6);
          } else {
            v_194 = true;
          }
          var v_195 : bool;
          if (!(v_194)) {
            v_195 = (v_191.y >= v_7);
          } else {
            v_195 = true;
          }
          if (v_195) {
            v_190 = vec4<f32>();
            break;
          }
          let v_196 = textureSampleLevel(previousState, previousStateSmp, ((vec2<f32>(v_191) + vec2<f32>(0.5f)) / v_8), 0.0f);
          var v_197 : vec4<f32>;
          if ((WaterHistoryFsUniforms.historyCounts.z != 0i)) {
            var v_198 : vec4<f32> = vec4<f32>();
            v_198.y = ((v_196.y - 0.50196081399917602539f) * (2.00787401199340820312f * WaterHistoryFsUniforms.rippleCoefficients.z));
            v_197 = v_198;
          } else {
            v_197 = v_196;
          }
          v_190 = v_197;
        }
      }
      let v_199 = v_159.y;
      let v_200 = ((v_189 + v_190.y) - (4.0f * v_199));
      let v_201 = ((((2.0f * v_199) - v_159.z) + (WaterHistoryFsUniforms.rippleCoefficients.x * v_200)) * WaterHistoryFsUniforms.rippleCoefficients.y);
      var v_202 : f32;
      {
        var v_203 : f32;
        v_203 = v_201;
        var v_204 : i32;
        v_204 = 0i;
        loop {
          var v_205 : f32;
          let v_206 = v_204;
          let v_207 = v_203;
          if ((v_206 < 16i)) {
            if ((v_206 >= WaterHistoryFsUniforms.historyCounts.x)) {
              v_202 = v_207;
              break;
            }
            let v_208 = (distance(v_13, WaterHistoryFsUniforms.sources[v_206].xy) / WaterHistoryFsUniforms.sources[v_206].z);
            var v_209 : f32;
            if ((v_208 < 1.0f)) {
              v_209 = (v_207 + (WaterHistoryFsUniforms.sources[v_206].w * (1.0f - (v_208 * v_208))));
            } else {
              v_209 = v_207;
            }
            v_205 = v_209;
            continue;
          } else {
            v_202 = v_207;
            break;
          }

          continuing {
            v_203 = v_205;
            v_204 = (v_206 + 1i);
          }
        }
      }
      let v_210 = v_202;
      let v_211 = WaterHistoryFsUniforms.rain.w;
      var v_212 : bool;
      if ((v_211 > 0.0f)) {
        v_212 = (distance(v_13, WaterHistoryFsUniforms.rain.xy) < WaterHistoryFsUniforms.rain.z);
      } else {
        v_212 = false;
      }
      var v_213 : f32;
      if (v_212) {
        let v_214 = vec2<i32>(floor((v_13 / vec2<f32>(v_12, v_12))));
        let v_215 = WaterHistoryFsUniforms.historyParams.w;
        let v_216 = (((bitcast<u32>(v_214.x) * 1664525u) ^ (bitcast<u32>(v_214.y) * 22695477u)) ^ (bitcast<u32>(v_215) * 2654435761u));
        let v_217 = ((v_216 ^ (v_216 >> 16u)) * 2146121005u);
        let v_218 = ((v_217 ^ (v_217 >> 15u)) * 2221713035u);
        var v_219 : f32;
        if ((f32(((v_218 ^ (v_218 >> 16u)) & 16777215u)) < (v_211 * 16777216.0f))) {
          v_219 = (v_210 + WaterHistoryFsUniforms.rippleCoefficients.w);
        } else {
          v_219 = v_210;
        }
        v_213 = v_219;
      } else {
        v_213 = v_210;
      }
      let v_220 = v_213;
      let v_221 = WaterHistoryFsUniforms.rippleCoefficients.z;
      let v_222 = clamp(v_220, -(v_221), v_221);
      let v_223 = WaterHistoryFsUniforms.historyOrigin.w;
      var v_224 : bool;
      if ((v_223 > 0.0f)) {
        let v_225 = (v_9 + vec2<i32>(2i, 0i));
        var v_226 : bool;
        switch(0u) {
          default: {
            let v_227 = v_225.x;
            var v_228 : bool;
            if ((v_227 >= 0i)) {
              v_228 = (v_225.y < 0i);
            } else {
              v_228 = true;
            }
            var v_229 : bool;
            if (!(v_228)) {
              v_229 = (v_227 >= v_6);
            } else {
              v_229 = true;
            }
            var v_230 : bool;
            if (!(v_229)) {
              v_230 = (v_225.y >= v_7);
            } else {
              v_230 = true;
            }
            if (v_230) {
              v_226 = false;
              break;
            }
            v_226 = (textureSampleLevel(waterMask, waterMaskSmp, ((vec2<f32>(v_225) + vec2<f32>(0.5f)) / v_8), 0.0f).x <= 0.5f);
          }
        }
        var v_231 : bool;
        if (!(v_226)) {
          let v_232 = (v_9 - vec2<i32>(2i, 0i));
          var v_233 : bool;
          switch(0u) {
            default: {
              let v_234 = v_232.x;
              var v_235 : bool;
              if ((v_234 >= 0i)) {
                v_235 = (v_232.y < 0i);
              } else {
                v_235 = true;
              }
              var v_236 : bool;
              if (!(v_235)) {
                v_236 = (v_234 >= v_6);
              } else {
                v_236 = true;
              }
              var v_237 : bool;
              if (!(v_236)) {
                v_237 = (v_232.y >= v_7);
              } else {
                v_237 = true;
              }
              if (v_237) {
                v_233 = false;
                break;
              }
              v_233 = (textureSampleLevel(waterMask, waterMaskSmp, ((vec2<f32>(v_232) + vec2<f32>(0.5f)) / v_8), 0.0f).x <= 0.5f);
            }
          }
          v_231 = v_233;
        } else {
          v_231 = true;
        }
        var v_238 : bool;
        if (!(v_231)) {
          let v_239 = (v_9 + vec2<i32>(0i, 2i));
          var v_240 : bool;
          switch(0u) {
            default: {
              let v_241 = v_239.x;
              var v_242 : bool;
              if ((v_241 >= 0i)) {
                v_242 = (v_239.y < 0i);
              } else {
                v_242 = true;
              }
              var v_243 : bool;
              if (!(v_242)) {
                v_243 = (v_241 >= v_6);
              } else {
                v_243 = true;
              }
              var v_244 : bool;
              if (!(v_243)) {
                v_244 = (v_239.y >= v_7);
              } else {
                v_244 = true;
              }
              if (v_244) {
                v_240 = false;
                break;
              }
              v_240 = (textureSampleLevel(waterMask, waterMaskSmp, ((vec2<f32>(v_239) + vec2<f32>(0.5f)) / v_8), 0.0f).x <= 0.5f);
            }
          }
          v_238 = v_240;
        } else {
          v_238 = true;
        }
        var v_245 : bool;
        if (!(v_238)) {
          let v_246 = (v_9 - vec2<i32>(0i, 2i));
          var v_247 : bool;
          switch(0u) {
            default: {
              let v_248 = v_246.x;
              var v_249 : bool;
              if ((v_248 >= 0i)) {
                v_249 = (v_246.y < 0i);
              } else {
                v_249 = true;
              }
              var v_250 : bool;
              if (!(v_249)) {
                v_250 = (v_248 >= v_6);
              } else {
                v_250 = true;
              }
              var v_251 : bool;
              if (!(v_250)) {
                v_251 = (v_246.y >= v_7);
              } else {
                v_251 = true;
              }
              if (v_251) {
                v_247 = false;
                break;
              }
              v_247 = (textureSampleLevel(waterMask, waterMaskSmp, ((vec2<f32>(v_246) + vec2<f32>(0.5f)) / v_8), 0.0f).x <= 0.5f);
            }
          }
          v_245 = v_247;
        } else {
          v_245 = true;
        }
        v_224 = v_245;
      } else {
        v_224 = false;
      }
      var v_252 : f32;
      if (v_224) {
        v_252 = max(v_146, (smoothstep(0.05000000074505805969f, 0.20000000298023223877f, v_147) * v_223));
      } else {
        v_252 = v_146;
      }
      let v_253 = v_252;
      var v_254 : vec4<f32>;
      switch(0u) {
        default: {
          if ((WaterHistoryFsUniforms.historyCounts.z != 0i)) {
            let v_255 = max(v_221, 0.00000999999974737875f);
            v_254 = vec4<f32>(clamp(v_253, 0.0f, 1.0f), (0.50196081399917602539f + (clamp((v_222 / v_255), -1.0f, 1.0f) * 0.4980392158031463623f)), (0.50196081399917602539f + (clamp((v_199 / v_255), -1.0f, 1.0f) * 0.4980392158031463623f)), 0.0f);
            break;
          }
          v_254 = vec4<f32>(v_253, v_222, v_199, 0.0f);
        }
      }
      v_2 = v_254;
    }
  }
  v = v_2;
}

@fragment
fn main(@builtin(position) v_256 : vec4<f32>) -> @location(0u) vec4<f32> {
  main_inner(v_256);
  return v;
}
