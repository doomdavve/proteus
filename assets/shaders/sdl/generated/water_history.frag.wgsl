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
      let v_60 = WaterHistoryFsUniforms.stampRect.z;
      var v_61 : f32;
      var v_62 : f32;
      if ((v_60 > 0.0f)) {
        let v_63 = ((v_13 - WaterHistoryFsUniforms.stampRect.xy) * v_60);
        let v_64 = v_63.x;
        let v_65 = WaterHistoryFsUniforms.stampRect.w;
        var v_66 : bool;
        if ((v_64 >= v_65)) {
          v_66 = (v_63.y >= v_65);
        } else {
          v_66 = false;
        }
        var v_67 : bool;
        if (v_66) {
          v_67 = (v_64 <= (1.0f - v_65));
        } else {
          v_67 = false;
        }
        var v_68 : bool;
        if (v_67) {
          v_68 = (v_63.y <= (1.0f - v_65));
        } else {
          v_68 = false;
        }
        var v_69 : f32;
        var v_70 : f32;
        if (v_68) {
          let v_71 = textureSampleLevel(stampField, stampFieldSmp, v_63, 0.0f);
          let v_72 = v_71.x;
          let v_73 = (clamp(v_71.w, 0.0f, 1.0f) * clamp((v_72 * 3.33333325386047363281f), 0.0f, 1.0f));
          let v_74 = max(v_72, 0.0f);
          let v_75 = max(v_59, clamp((v_73 * WaterHistoryFsUniforms.foamCoefficients.y), 0.0f, 1.0f));
          v_69 = v_74;
          v_70 = v_75;
        } else {
          v_69 = 0.0f;
          v_70 = v_59;
        }
        let v_76 = v_70;
        v_61 = v_69;
        v_62 = v_76;
      } else {
        v_61 = 0.0f;
        v_62 = v_59;
      }
      let v_77 = v_62;
      let v_78 = v_61;
      var v_79 : vec4<f32>;
      switch(0u) {
        default: {
          let v_80 = (v_9 + v_35);
          let v_81 = v_80.x;
          var v_82 : bool;
          if ((v_81 >= 0i)) {
            v_82 = (v_80.y < 0i);
          } else {
            v_82 = true;
          }
          var v_83 : bool;
          if (!(v_82)) {
            v_83 = (v_81 >= v_6);
          } else {
            v_83 = true;
          }
          var v_84 : bool;
          if (!(v_83)) {
            v_84 = (v_80.y >= v_7);
          } else {
            v_84 = true;
          }
          if (v_84) {
            v_79 = vec4<f32>();
            break;
          }
          let v_85 = textureSampleLevel(previousState, previousStateSmp, ((vec2<f32>(v_80) + vec2<f32>(0.5f)) / v_8), 0.0f);
          var v_86 : vec4<f32>;
          if ((WaterHistoryFsUniforms.historyCounts.z != 0i)) {
            let v_87 = (2.00787401199340820312f * WaterHistoryFsUniforms.rippleCoefficients.z);
            var v_88 : vec4<f32> = vec4<f32>();
            v_88.y = ((v_85.y - 0.50196081399917602539f) * v_87);
            var v_89 : vec4<f32> = v_88;
            v_89.z = ((v_85.z - 0.50196081399917602539f) * v_87);
            v_86 = v_89;
          } else {
            v_86 = v_85;
          }
          v_79 = v_86;
        }
      }
      let v_90 = v_79;
      var v_91 : vec4<f32>;
      switch(0u) {
        default: {
          let v_92 = ((v_9 + vec2<i32>(1i, 0i)) + v_35);
          let v_93 = v_92.x;
          var v_94 : bool;
          if ((v_93 >= 0i)) {
            v_94 = (v_92.y < 0i);
          } else {
            v_94 = true;
          }
          var v_95 : bool;
          if (!(v_94)) {
            v_95 = (v_93 >= v_6);
          } else {
            v_95 = true;
          }
          var v_96 : bool;
          if (!(v_95)) {
            v_96 = (v_92.y >= v_7);
          } else {
            v_96 = true;
          }
          if (v_96) {
            v_91 = vec4<f32>();
            break;
          }
          let v_97 = textureSampleLevel(previousState, previousStateSmp, ((vec2<f32>(v_92) + vec2<f32>(0.5f)) / v_8), 0.0f);
          var v_98 : vec4<f32>;
          if ((WaterHistoryFsUniforms.historyCounts.z != 0i)) {
            var v_99 : vec4<f32> = vec4<f32>();
            v_99.y = ((v_97.y - 0.50196081399917602539f) * (2.00787401199340820312f * WaterHistoryFsUniforms.rippleCoefficients.z));
            v_98 = v_99;
          } else {
            v_98 = v_97;
          }
          v_91 = v_98;
        }
      }
      let v_100 = v_91.y;
      var v_101 : vec4<f32>;
      switch(0u) {
        default: {
          let v_102 = ((v_9 - vec2<i32>(1i, 0i)) + v_35);
          let v_103 = v_102.x;
          var v_104 : bool;
          if ((v_103 >= 0i)) {
            v_104 = (v_102.y < 0i);
          } else {
            v_104 = true;
          }
          var v_105 : bool;
          if (!(v_104)) {
            v_105 = (v_103 >= v_6);
          } else {
            v_105 = true;
          }
          var v_106 : bool;
          if (!(v_105)) {
            v_106 = (v_102.y >= v_7);
          } else {
            v_106 = true;
          }
          if (v_106) {
            v_101 = vec4<f32>();
            break;
          }
          let v_107 = textureSampleLevel(previousState, previousStateSmp, ((vec2<f32>(v_102) + vec2<f32>(0.5f)) / v_8), 0.0f);
          var v_108 : vec4<f32>;
          if ((WaterHistoryFsUniforms.historyCounts.z != 0i)) {
            var v_109 : vec4<f32> = vec4<f32>();
            v_109.y = ((v_107.y - 0.50196081399917602539f) * (2.00787401199340820312f * WaterHistoryFsUniforms.rippleCoefficients.z));
            v_108 = v_109;
          } else {
            v_108 = v_107;
          }
          v_101 = v_108;
        }
      }
      let v_110 = (v_100 + v_101.y);
      var v_111 : vec4<f32>;
      switch(0u) {
        default: {
          let v_112 = ((v_9 + vec2<i32>(0i, 1i)) + v_35);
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
            var v_119 : vec4<f32> = vec4<f32>();
            v_119.y = ((v_117.y - 0.50196081399917602539f) * (2.00787401199340820312f * WaterHistoryFsUniforms.rippleCoefficients.z));
            v_118 = v_119;
          } else {
            v_118 = v_117;
          }
          v_111 = v_118;
        }
      }
      let v_120 = (v_110 + v_111.y);
      var v_121 : vec4<f32>;
      switch(0u) {
        default: {
          let v_122 = ((v_9 - vec2<i32>(0i, 1i)) + v_35);
          let v_123 = v_122.x;
          var v_124 : bool;
          if ((v_123 >= 0i)) {
            v_124 = (v_122.y < 0i);
          } else {
            v_124 = true;
          }
          var v_125 : bool;
          if (!(v_124)) {
            v_125 = (v_123 >= v_6);
          } else {
            v_125 = true;
          }
          var v_126 : bool;
          if (!(v_125)) {
            v_126 = (v_122.y >= v_7);
          } else {
            v_126 = true;
          }
          if (v_126) {
            v_121 = vec4<f32>();
            break;
          }
          let v_127 = textureSampleLevel(previousState, previousStateSmp, ((vec2<f32>(v_122) + vec2<f32>(0.5f)) / v_8), 0.0f);
          var v_128 : vec4<f32>;
          if ((WaterHistoryFsUniforms.historyCounts.z != 0i)) {
            var v_129 : vec4<f32> = vec4<f32>();
            v_129.y = ((v_127.y - 0.50196081399917602539f) * (2.00787401199340820312f * WaterHistoryFsUniforms.rippleCoefficients.z));
            v_128 = v_129;
          } else {
            v_128 = v_127;
          }
          v_121 = v_128;
        }
      }
      let v_130 = v_90.y;
      let v_131 = ((v_120 + v_121.y) - (4.0f * v_130));
      let v_132 = ((((2.0f * v_130) - v_90.z) + (WaterHistoryFsUniforms.rippleCoefficients.x * v_131)) * WaterHistoryFsUniforms.rippleCoefficients.y);
      var v_133 : f32;
      {
        var v_134 : f32;
        v_134 = v_132;
        var v_135 : i32;
        v_135 = 0i;
        loop {
          var v_136 : f32;
          let v_137 = v_135;
          let v_138 = v_134;
          if ((v_137 < 16i)) {
            if ((v_137 >= WaterHistoryFsUniforms.historyCounts.x)) {
              v_133 = v_138;
              break;
            }
            let v_139 = (distance(v_13, WaterHistoryFsUniforms.sources[v_137].xy) / WaterHistoryFsUniforms.sources[v_137].z);
            var v_140 : f32;
            if ((v_139 < 1.0f)) {
              v_140 = (v_138 + (WaterHistoryFsUniforms.sources[v_137].w * (1.0f - (v_139 * v_139))));
            } else {
              v_140 = v_138;
            }
            v_136 = v_140;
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
      let v_141 = v_133;
      let v_142 = WaterHistoryFsUniforms.rain.w;
      var v_143 : bool;
      if ((v_142 > 0.0f)) {
        v_143 = (distance(v_13, WaterHistoryFsUniforms.rain.xy) < WaterHistoryFsUniforms.rain.z);
      } else {
        v_143 = false;
      }
      var v_144 : f32;
      if (v_143) {
        let v_145 = vec2<i32>(floor((v_13 / vec2<f32>(v_12, v_12))));
        let v_146 = WaterHistoryFsUniforms.historyParams.w;
        let v_147 = (((bitcast<u32>(v_145.x) * 1664525u) ^ (bitcast<u32>(v_145.y) * 22695477u)) ^ (bitcast<u32>(v_146) * 2654435761u));
        let v_148 = ((v_147 ^ (v_147 >> 16u)) * 2146121005u);
        let v_149 = ((v_148 ^ (v_148 >> 15u)) * 2221713035u);
        var v_150 : f32;
        if ((f32(((v_149 ^ (v_149 >> 16u)) & 16777215u)) < (v_142 * 16777216.0f))) {
          v_150 = (v_141 + WaterHistoryFsUniforms.rippleCoefficients.w);
        } else {
          v_150 = v_141;
        }
        v_144 = v_150;
      } else {
        v_144 = v_141;
      }
      let v_151 = v_144;
      let v_152 = WaterHistoryFsUniforms.rippleCoefficients.z;
      let v_153 = clamp(v_151, -(v_152), v_152);
      let v_154 = WaterHistoryFsUniforms.historyOrigin.w;
      var v_155 : bool;
      if ((v_154 > 0.0f)) {
        let v_156 = (v_9 + vec2<i32>(2i, 0i));
        var v_157 : bool;
        switch(0u) {
          default: {
            let v_158 = v_156.x;
            var v_159 : bool;
            if ((v_158 >= 0i)) {
              v_159 = (v_156.y < 0i);
            } else {
              v_159 = true;
            }
            var v_160 : bool;
            if (!(v_159)) {
              v_160 = (v_158 >= v_6);
            } else {
              v_160 = true;
            }
            var v_161 : bool;
            if (!(v_160)) {
              v_161 = (v_156.y >= v_7);
            } else {
              v_161 = true;
            }
            if (v_161) {
              v_157 = false;
              break;
            }
            v_157 = (textureSampleLevel(waterMask, waterMaskSmp, ((vec2<f32>(v_156) + vec2<f32>(0.5f)) / v_8), 0.0f).x <= 0.5f);
          }
        }
        var v_162 : bool;
        if (!(v_157)) {
          let v_163 = (v_9 - vec2<i32>(2i, 0i));
          var v_164 : bool;
          switch(0u) {
            default: {
              let v_165 = v_163.x;
              var v_166 : bool;
              if ((v_165 >= 0i)) {
                v_166 = (v_163.y < 0i);
              } else {
                v_166 = true;
              }
              var v_167 : bool;
              if (!(v_166)) {
                v_167 = (v_165 >= v_6);
              } else {
                v_167 = true;
              }
              var v_168 : bool;
              if (!(v_167)) {
                v_168 = (v_163.y >= v_7);
              } else {
                v_168 = true;
              }
              if (v_168) {
                v_164 = false;
                break;
              }
              v_164 = (textureSampleLevel(waterMask, waterMaskSmp, ((vec2<f32>(v_163) + vec2<f32>(0.5f)) / v_8), 0.0f).x <= 0.5f);
            }
          }
          v_162 = v_164;
        } else {
          v_162 = true;
        }
        var v_169 : bool;
        if (!(v_162)) {
          let v_170 = (v_9 + vec2<i32>(0i, 2i));
          var v_171 : bool;
          switch(0u) {
            default: {
              let v_172 = v_170.x;
              var v_173 : bool;
              if ((v_172 >= 0i)) {
                v_173 = (v_170.y < 0i);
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
                v_175 = (v_170.y >= v_7);
              } else {
                v_175 = true;
              }
              if (v_175) {
                v_171 = false;
                break;
              }
              v_171 = (textureSampleLevel(waterMask, waterMaskSmp, ((vec2<f32>(v_170) + vec2<f32>(0.5f)) / v_8), 0.0f).x <= 0.5f);
            }
          }
          v_169 = v_171;
        } else {
          v_169 = true;
        }
        var v_176 : bool;
        if (!(v_169)) {
          let v_177 = (v_9 - vec2<i32>(0i, 2i));
          var v_178 : bool;
          switch(0u) {
            default: {
              let v_179 = v_177.x;
              var v_180 : bool;
              if ((v_179 >= 0i)) {
                v_180 = (v_177.y < 0i);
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
                v_182 = (v_177.y >= v_7);
              } else {
                v_182 = true;
              }
              if (v_182) {
                v_178 = false;
                break;
              }
              v_178 = (textureSampleLevel(waterMask, waterMaskSmp, ((vec2<f32>(v_177) + vec2<f32>(0.5f)) / v_8), 0.0f).x <= 0.5f);
            }
          }
          v_176 = v_178;
        } else {
          v_176 = true;
        }
        v_155 = v_176;
      } else {
        v_155 = false;
      }
      var v_183 : f32;
      if (v_155) {
        v_183 = max(v_77, (smoothstep(0.05000000074505805969f, 0.20000000298023223877f, v_78) * v_154));
      } else {
        v_183 = v_77;
      }
      let v_184 = v_183;
      var v_185 : vec4<f32>;
      switch(0u) {
        default: {
          if ((WaterHistoryFsUniforms.historyCounts.z != 0i)) {
            let v_186 = max(v_152, 0.00000999999974737875f);
            v_185 = vec4<f32>(clamp(v_184, 0.0f, 1.0f), (0.50196081399917602539f + (clamp((v_153 / v_186), -1.0f, 1.0f) * 0.4980392158031463623f)), (0.50196081399917602539f + (clamp((v_130 / v_186), -1.0f, 1.0f) * 0.4980392158031463623f)), 0.0f);
            break;
          }
          v_185 = vec4<f32>(v_184, v_153, v_130, 0.0f);
        }
      }
      v_2 = v_185;
    }
  }
  v = v_2;
}

@fragment
fn main(@builtin(position) v_187 : vec4<f32>) -> @location(0u) vec4<f32> {
  main_inner(v_187);
  return v;
}
