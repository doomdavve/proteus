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
        var v_61 : vec3<f32>;
        {
          var v_62 : vec3<f32>;
          v_62 = vec3<f32>();
          var v_63 : i32;
          v_63 = 0i;
          loop {
            let v_64 = v_63;
            let v_65 = v_62;
            if ((v_64 < 10i)) {
              continue;
            } else {
              v_61 = v_65;
              break;
            }

            continuing {
              let v_66 = WaterHistoryFsUniforms.waveParameters[v_64];
              let v_67 = v_66.xy;
              let v_68 = (dot(v_67, v_13) - v_66.w);
              let v_69 = sin(v_68);
              let v_70 = v_66.z;
              let v_71 = (length(v_67) * v_70);
              let v_72 = (v_67 * ((v_70 * cos(v_68)) * (1.0f + ((2.0f * v_71) * v_69))));
              v_62 = (v_65 + vec3<f32>((v_70 * (v_69 + (v_71 * ((v_69 * v_69) - 0.5f)))), v_72.x, v_72.y));
              v_63 = (v_64 + 1i);
            }
          }
        }
        let v_73 = v_61;
        let v_74 = normalize(WaterHistoryFsUniforms.waveParameters[0i].xy);
        let v_75 = dot(v_73.yz, v_74);
        let v_76 = vec2<f32>(dot(v_13, v_74), dot(v_13, vec2<f32>(-(v_74.y), v_74.x)));
        let v_77 = (v_76 * vec2<f32>(0.69999998807907104492f, 0.37000000476837158203f));
        let v_78 = floor(v_77);
        let v_79 = fract(v_77);
        let v_80 = ((v_79 * v_79) * (vec2<f32>(3.0f) - (v_79 * 2.0f)));
        let v_81 = v_80.x;
        let v_82 = mix(mix(fract((sin(dot(v_78, vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_78 + vec2<f32>(1.0f, 0.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_81), mix(fract((sin(dot((v_78 + vec2<f32>(0.0f, 1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_78 + vec2<f32>(1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_81), v_80.y);
        let v_83 = (v_76 * vec2<f32>(3.09999990463256835938f, 1.79999995231628417969f));
        let v_84 = floor(v_83);
        let v_85 = fract(v_83);
        let v_86 = ((v_85 * v_85) * (vec2<f32>(3.0f) - (v_85 * 2.0f)));
        let v_87 = v_86.x;
        let v_88 = mix(mix(fract((sin(dot(v_84, vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_84 + vec2<f32>(1.0f, 0.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_87), mix(fract((sin(dot((v_84 + vec2<f32>(0.0f, 1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_84 + vec2<f32>(1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_87), v_86.y);
        let v_89 = smoothstep(0.17000000178813934326f, 0.38999998569488525391f, ((0.18000000715255737305f * (v_82 - 0.5f)) - v_75));
        let v_90 = smoothstep(0.30000001192092895508f, 0.77999997138977050781f, ((0.55000001192092895508f * v_82) + (0.44999998807907104492f * v_88)));
        v_60 = max(v_59, ((smoothstep(0.60000002384185791016f, 1.70000004768371582031f, v_73.x) * v_89) * v_90));
      } else {
        v_60 = v_59;
      }
      let v_91 = v_60;
      let v_92 = WaterHistoryFsUniforms.stampRect.z;
      var v_93 : f32;
      var v_94 : f32;
      if ((v_92 > 0.0f)) {
        let v_95 = ((v_13 - WaterHistoryFsUniforms.stampRect.xy) * v_92);
        let v_96 = v_95.x;
        let v_97 = WaterHistoryFsUniforms.stampRect.w;
        var v_98 : bool;
        if ((v_96 >= v_97)) {
          v_98 = (v_95.y >= v_97);
        } else {
          v_98 = false;
        }
        var v_99 : bool;
        if (v_98) {
          v_99 = (v_96 <= (1.0f - v_97));
        } else {
          v_99 = false;
        }
        var v_100 : bool;
        if (v_99) {
          v_100 = (v_95.y <= (1.0f - v_97));
        } else {
          v_100 = false;
        }
        var v_101 : f32;
        var v_102 : f32;
        if (v_100) {
          let v_103 = textureSampleLevel(stampField, stampFieldSmp, v_95, 0.0f);
          let v_104 = v_103.x;
          let v_105 = (clamp(v_103.w, 0.0f, 1.0f) * clamp((v_104 * 3.33333325386047363281f), 0.0f, 1.0f));
          let v_106 = max(v_104, 0.0f);
          let v_107 = max(v_91, clamp((v_105 * WaterHistoryFsUniforms.foamCoefficients.y), 0.0f, 1.0f));
          v_101 = v_106;
          v_102 = v_107;
        } else {
          v_101 = 0.0f;
          v_102 = v_91;
        }
        let v_108 = v_102;
        v_93 = v_101;
        v_94 = v_108;
      } else {
        v_93 = 0.0f;
        v_94 = v_91;
      }
      let v_109 = v_94;
      let v_110 = v_93;
      var v_111 : vec4<f32>;
      switch(0u) {
        default: {
          let v_112 = (v_9 + v_35);
          let v_113 = v_112.x;
          var v_114 : bool;
          if ((v_113 >= 0i)) {
            v_114 = (v_112.y < 0i);
          } else {
            v_114 = true;
          }
          var v_115 : bool;
          if (!(v_114)) {
            v_115 = (v_113 >= v_6);
          } else {
            v_115 = true;
          }
          var v_116 : bool;
          if (!(v_115)) {
            v_116 = (v_112.y >= v_7);
          } else {
            v_116 = true;
          }
          if (v_116) {
            v_111 = vec4<f32>();
            break;
          }
          let v_117 = textureSampleLevel(previousState, previousStateSmp, ((vec2<f32>(v_112) + vec2<f32>(0.5f)) / v_8), 0.0f);
          var v_118 : vec4<f32>;
          if ((WaterHistoryFsUniforms.historyCounts.z != 0i)) {
            let v_119 = (2.00787401199340820312f * WaterHistoryFsUniforms.rippleCoefficients.z);
            var v_120 : vec4<f32> = vec4<f32>();
            v_120.y = ((v_117.y - 0.50196081399917602539f) * v_119);
            var v_121 : vec4<f32> = v_120;
            v_121.z = ((v_117.z - 0.50196081399917602539f) * v_119);
            v_118 = v_121;
          } else {
            v_118 = v_117;
          }
          v_111 = v_118;
        }
      }
      let v_122 = v_111;
      var v_123 : vec4<f32>;
      switch(0u) {
        default: {
          let v_124 = ((v_9 + vec2<i32>(1i, 0i)) + v_35);
          let v_125 = v_124.x;
          var v_126 : bool;
          if ((v_125 >= 0i)) {
            v_126 = (v_124.y < 0i);
          } else {
            v_126 = true;
          }
          var v_127 : bool;
          if (!(v_126)) {
            v_127 = (v_125 >= v_6);
          } else {
            v_127 = true;
          }
          var v_128 : bool;
          if (!(v_127)) {
            v_128 = (v_124.y >= v_7);
          } else {
            v_128 = true;
          }
          if (v_128) {
            v_123 = vec4<f32>();
            break;
          }
          let v_129 = textureSampleLevel(previousState, previousStateSmp, ((vec2<f32>(v_124) + vec2<f32>(0.5f)) / v_8), 0.0f);
          var v_130 : vec4<f32>;
          if ((WaterHistoryFsUniforms.historyCounts.z != 0i)) {
            var v_131 : vec4<f32> = vec4<f32>();
            v_131.y = ((v_129.y - 0.50196081399917602539f) * (2.00787401199340820312f * WaterHistoryFsUniforms.rippleCoefficients.z));
            v_130 = v_131;
          } else {
            v_130 = v_129;
          }
          v_123 = v_130;
        }
      }
      let v_132 = v_123.y;
      var v_133 : vec4<f32>;
      switch(0u) {
        default: {
          let v_134 = ((v_9 - vec2<i32>(1i, 0i)) + v_35);
          let v_135 = v_134.x;
          var v_136 : bool;
          if ((v_135 >= 0i)) {
            v_136 = (v_134.y < 0i);
          } else {
            v_136 = true;
          }
          var v_137 : bool;
          if (!(v_136)) {
            v_137 = (v_135 >= v_6);
          } else {
            v_137 = true;
          }
          var v_138 : bool;
          if (!(v_137)) {
            v_138 = (v_134.y >= v_7);
          } else {
            v_138 = true;
          }
          if (v_138) {
            v_133 = vec4<f32>();
            break;
          }
          let v_139 = textureSampleLevel(previousState, previousStateSmp, ((vec2<f32>(v_134) + vec2<f32>(0.5f)) / v_8), 0.0f);
          var v_140 : vec4<f32>;
          if ((WaterHistoryFsUniforms.historyCounts.z != 0i)) {
            var v_141 : vec4<f32> = vec4<f32>();
            v_141.y = ((v_139.y - 0.50196081399917602539f) * (2.00787401199340820312f * WaterHistoryFsUniforms.rippleCoefficients.z));
            v_140 = v_141;
          } else {
            v_140 = v_139;
          }
          v_133 = v_140;
        }
      }
      let v_142 = (v_132 + v_133.y);
      var v_143 : vec4<f32>;
      switch(0u) {
        default: {
          let v_144 = ((v_9 + vec2<i32>(0i, 1i)) + v_35);
          let v_145 = v_144.x;
          var v_146 : bool;
          if ((v_145 >= 0i)) {
            v_146 = (v_144.y < 0i);
          } else {
            v_146 = true;
          }
          var v_147 : bool;
          if (!(v_146)) {
            v_147 = (v_145 >= v_6);
          } else {
            v_147 = true;
          }
          var v_148 : bool;
          if (!(v_147)) {
            v_148 = (v_144.y >= v_7);
          } else {
            v_148 = true;
          }
          if (v_148) {
            v_143 = vec4<f32>();
            break;
          }
          let v_149 = textureSampleLevel(previousState, previousStateSmp, ((vec2<f32>(v_144) + vec2<f32>(0.5f)) / v_8), 0.0f);
          var v_150 : vec4<f32>;
          if ((WaterHistoryFsUniforms.historyCounts.z != 0i)) {
            var v_151 : vec4<f32> = vec4<f32>();
            v_151.y = ((v_149.y - 0.50196081399917602539f) * (2.00787401199340820312f * WaterHistoryFsUniforms.rippleCoefficients.z));
            v_150 = v_151;
          } else {
            v_150 = v_149;
          }
          v_143 = v_150;
        }
      }
      let v_152 = (v_142 + v_143.y);
      var v_153 : vec4<f32>;
      switch(0u) {
        default: {
          let v_154 = ((v_9 - vec2<i32>(0i, 1i)) + v_35);
          let v_155 = v_154.x;
          var v_156 : bool;
          if ((v_155 >= 0i)) {
            v_156 = (v_154.y < 0i);
          } else {
            v_156 = true;
          }
          var v_157 : bool;
          if (!(v_156)) {
            v_157 = (v_155 >= v_6);
          } else {
            v_157 = true;
          }
          var v_158 : bool;
          if (!(v_157)) {
            v_158 = (v_154.y >= v_7);
          } else {
            v_158 = true;
          }
          if (v_158) {
            v_153 = vec4<f32>();
            break;
          }
          let v_159 = textureSampleLevel(previousState, previousStateSmp, ((vec2<f32>(v_154) + vec2<f32>(0.5f)) / v_8), 0.0f);
          var v_160 : vec4<f32>;
          if ((WaterHistoryFsUniforms.historyCounts.z != 0i)) {
            var v_161 : vec4<f32> = vec4<f32>();
            v_161.y = ((v_159.y - 0.50196081399917602539f) * (2.00787401199340820312f * WaterHistoryFsUniforms.rippleCoefficients.z));
            v_160 = v_161;
          } else {
            v_160 = v_159;
          }
          v_153 = v_160;
        }
      }
      let v_162 = v_122.y;
      let v_163 = ((v_152 + v_153.y) - (4.0f * v_162));
      let v_164 = ((((2.0f * v_162) - v_122.z) + (WaterHistoryFsUniforms.rippleCoefficients.x * v_163)) * WaterHistoryFsUniforms.rippleCoefficients.y);
      var v_165 : f32;
      {
        var v_166 : f32;
        v_166 = v_164;
        var v_167 : i32;
        v_167 = 0i;
        loop {
          var v_168 : f32;
          let v_169 = v_167;
          let v_170 = v_166;
          if ((v_169 < 16i)) {
            if ((v_169 >= WaterHistoryFsUniforms.historyCounts.x)) {
              v_165 = v_170;
              break;
            }
            let v_171 = (distance(v_13, WaterHistoryFsUniforms.sources[v_169].xy) / WaterHistoryFsUniforms.sources[v_169].z);
            var v_172 : f32;
            if ((v_171 < 1.0f)) {
              v_172 = (v_170 + (WaterHistoryFsUniforms.sources[v_169].w * (1.0f - (v_171 * v_171))));
            } else {
              v_172 = v_170;
            }
            v_168 = v_172;
            continue;
          } else {
            v_165 = v_170;
            break;
          }

          continuing {
            v_166 = v_168;
            v_167 = (v_169 + 1i);
          }
        }
      }
      let v_173 = v_165;
      let v_174 = WaterHistoryFsUniforms.rain.w;
      var v_175 : bool;
      if ((v_174 > 0.0f)) {
        v_175 = (distance(v_13, WaterHistoryFsUniforms.rain.xy) < WaterHistoryFsUniforms.rain.z);
      } else {
        v_175 = false;
      }
      var v_176 : f32;
      if (v_175) {
        let v_177 = vec2<i32>(floor((v_13 / vec2<f32>(v_12, v_12))));
        let v_178 = WaterHistoryFsUniforms.historyParams.w;
        let v_179 = (((bitcast<u32>(v_177.x) * 1664525u) ^ (bitcast<u32>(v_177.y) * 22695477u)) ^ (bitcast<u32>(v_178) * 2654435761u));
        let v_180 = ((v_179 ^ (v_179 >> 16u)) * 2146121005u);
        let v_181 = ((v_180 ^ (v_180 >> 15u)) * 2221713035u);
        var v_182 : f32;
        if ((f32(((v_181 ^ (v_181 >> 16u)) & 16777215u)) < (v_174 * 16777216.0f))) {
          v_182 = (v_173 + WaterHistoryFsUniforms.rippleCoefficients.w);
        } else {
          v_182 = v_173;
        }
        v_176 = v_182;
      } else {
        v_176 = v_173;
      }
      let v_183 = v_176;
      let v_184 = WaterHistoryFsUniforms.rippleCoefficients.z;
      let v_185 = clamp(v_183, -(v_184), v_184);
      let v_186 = WaterHistoryFsUniforms.historyOrigin.w;
      var v_187 : bool;
      if ((v_186 > 0.0f)) {
        let v_188 = (v_9 + vec2<i32>(2i, 0i));
        var v_189 : bool;
        switch(0u) {
          default: {
            let v_190 = v_188.x;
            var v_191 : bool;
            if ((v_190 >= 0i)) {
              v_191 = (v_188.y < 0i);
            } else {
              v_191 = true;
            }
            var v_192 : bool;
            if (!(v_191)) {
              v_192 = (v_190 >= v_6);
            } else {
              v_192 = true;
            }
            var v_193 : bool;
            if (!(v_192)) {
              v_193 = (v_188.y >= v_7);
            } else {
              v_193 = true;
            }
            if (v_193) {
              v_189 = false;
              break;
            }
            v_189 = (textureSampleLevel(waterMask, waterMaskSmp, ((vec2<f32>(v_188) + vec2<f32>(0.5f)) / v_8), 0.0f).x <= 0.5f);
          }
        }
        var v_194 : bool;
        if (!(v_189)) {
          let v_195 = (v_9 - vec2<i32>(2i, 0i));
          var v_196 : bool;
          switch(0u) {
            default: {
              let v_197 = v_195.x;
              var v_198 : bool;
              if ((v_197 >= 0i)) {
                v_198 = (v_195.y < 0i);
              } else {
                v_198 = true;
              }
              var v_199 : bool;
              if (!(v_198)) {
                v_199 = (v_197 >= v_6);
              } else {
                v_199 = true;
              }
              var v_200 : bool;
              if (!(v_199)) {
                v_200 = (v_195.y >= v_7);
              } else {
                v_200 = true;
              }
              if (v_200) {
                v_196 = false;
                break;
              }
              v_196 = (textureSampleLevel(waterMask, waterMaskSmp, ((vec2<f32>(v_195) + vec2<f32>(0.5f)) / v_8), 0.0f).x <= 0.5f);
            }
          }
          v_194 = v_196;
        } else {
          v_194 = true;
        }
        var v_201 : bool;
        if (!(v_194)) {
          let v_202 = (v_9 + vec2<i32>(0i, 2i));
          var v_203 : bool;
          switch(0u) {
            default: {
              let v_204 = v_202.x;
              var v_205 : bool;
              if ((v_204 >= 0i)) {
                v_205 = (v_202.y < 0i);
              } else {
                v_205 = true;
              }
              var v_206 : bool;
              if (!(v_205)) {
                v_206 = (v_204 >= v_6);
              } else {
                v_206 = true;
              }
              var v_207 : bool;
              if (!(v_206)) {
                v_207 = (v_202.y >= v_7);
              } else {
                v_207 = true;
              }
              if (v_207) {
                v_203 = false;
                break;
              }
              v_203 = (textureSampleLevel(waterMask, waterMaskSmp, ((vec2<f32>(v_202) + vec2<f32>(0.5f)) / v_8), 0.0f).x <= 0.5f);
            }
          }
          v_201 = v_203;
        } else {
          v_201 = true;
        }
        var v_208 : bool;
        if (!(v_201)) {
          let v_209 = (v_9 - vec2<i32>(0i, 2i));
          var v_210 : bool;
          switch(0u) {
            default: {
              let v_211 = v_209.x;
              var v_212 : bool;
              if ((v_211 >= 0i)) {
                v_212 = (v_209.y < 0i);
              } else {
                v_212 = true;
              }
              var v_213 : bool;
              if (!(v_212)) {
                v_213 = (v_211 >= v_6);
              } else {
                v_213 = true;
              }
              var v_214 : bool;
              if (!(v_213)) {
                v_214 = (v_209.y >= v_7);
              } else {
                v_214 = true;
              }
              if (v_214) {
                v_210 = false;
                break;
              }
              v_210 = (textureSampleLevel(waterMask, waterMaskSmp, ((vec2<f32>(v_209) + vec2<f32>(0.5f)) / v_8), 0.0f).x <= 0.5f);
            }
          }
          v_208 = v_210;
        } else {
          v_208 = true;
        }
        v_187 = v_208;
      } else {
        v_187 = false;
      }
      var v_215 : f32;
      if (v_187) {
        v_215 = max(v_109, (smoothstep(0.05000000074505805969f, 0.20000000298023223877f, v_110) * v_186));
      } else {
        v_215 = v_109;
      }
      let v_216 = v_215;
      var v_217 : vec4<f32>;
      switch(0u) {
        default: {
          if ((WaterHistoryFsUniforms.historyCounts.z != 0i)) {
            let v_218 = max(v_184, 0.00000999999974737875f);
            v_217 = vec4<f32>(clamp(v_216, 0.0f, 1.0f), (0.50196081399917602539f + (clamp((v_185 / v_218), -1.0f, 1.0f) * 0.4980392158031463623f)), (0.50196081399917602539f + (clamp((v_162 / v_218), -1.0f, 1.0f) * 0.4980392158031463623f)), 0.0f);
            break;
          }
          v_217 = vec4<f32>(v_216, v_185, v_162, 0.0f);
        }
      }
      v_2 = v_217;
    }
  }
  v = v_2;
}

@fragment
fn main(@builtin(position) v_219 : vec4<f32>) -> @location(0u) vec4<f32> {
  main_inner(v_219);
  return v;
}
