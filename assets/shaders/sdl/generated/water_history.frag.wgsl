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
        let v_93 = normalize(WaterHistoryFsUniforms.waveParameters[0i].xy);
        var v_94 : vec3<f32>;
        {
          var v_95 : vec3<f32>;
          v_95 = vec3<f32>();
          var v_96 : i32;
          v_96 = 0i;
          loop {
            let v_97 = v_96;
            let v_98 = v_95;
            if ((v_97 < 10i)) {
              continue;
            } else {
              v_94 = v_98;
              break;
            }

            continuing {
              let v_99 = WaterHistoryFsUniforms.waveParameters[v_97];
              let v_100 = v_99.xy;
              let v_101 = (dot(v_100, (v_13 + (v_93 * v_90.y))) - v_99.w);
              let v_102 = sin(v_101);
              let v_103 = v_99.z;
              let v_104 = (length(v_100) * v_103);
              let v_105 = (v_100 * ((v_103 * cos(v_101)) * (1.0f + ((2.0f * v_104) * v_102))));
              v_95 = (v_98 + vec3<f32>((v_103 * (v_102 + (v_104 * ((v_102 * v_102) - 0.5f)))), v_105.x, v_105.y));
              v_96 = (v_97 + 1i);
            }
          }
        }
        let v_106 = v_94;
        let v_107 = v_106.yz;
        let v_108 = v_90.x;
        let v_109 = v_106.x;
        let v_110 = ((((v_107 + (vec2<f32>(v_91.y, v_92.y) * dot(v_107, v_93)))).xy * v_108) + (vec2<f32>(v_91.x, v_92.x) * v_109));
        var v_111 : f32;
        var v_112 : vec2<f32>;
        var v_113 : bool;
        switch(0u) {
          default: {
            let v_114 = dot(v_110.xy, v_93);
            let v_115 = vec2<f32>(-(v_93.y), v_93.x);
            let v_116 = vec2<f32>(dot(v_13, v_93), dot(v_13, v_115));
            let v_117 = (v_116 * vec2<f32>(0.69999998807907104492f, 0.37000000476837158203f));
            let v_118 = floor(v_117);
            let v_119 = fract(v_117);
            let v_120 = ((v_119 * v_119) * (vec2<f32>(3.0f) - (v_119 * 2.0f)));
            let v_121 = v_120.x;
            let v_122 = mix(mix(fract((sin(dot(v_118, vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_118 + vec2<f32>(1.0f, 0.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_121), mix(fract((sin(dot((v_118 + vec2<f32>(0.0f, 1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_118 + vec2<f32>(1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_121), v_120.y);
            let v_123 = (v_116 * vec2<f32>(3.09999990463256835938f, 1.79999995231628417969f));
            let v_124 = floor(v_123);
            let v_125 = fract(v_123);
            let v_126 = ((v_125 * v_125) * (vec2<f32>(3.0f) - (v_125 * 2.0f)));
            let v_127 = v_126.x;
            let v_128 = mix(mix(fract((sin(dot(v_124, vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_124 + vec2<f32>(1.0f, 0.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_127), mix(fract((sin(dot((v_124 + vec2<f32>(0.0f, 1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_124 + vec2<f32>(1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_127), v_126.y);
            let v_129 = smoothstep(0.17000000178813934326f, 0.38999998569488525391f, ((0.18000000715255737305f * (v_122 - 0.5f)) - v_114));
            let v_130 = smoothstep(0.30000001192092895508f, 0.77999997138977050781f, ((0.55000001192092895508f * v_122) + (0.44999998807907104492f * v_128)));
            let v_131 = ((smoothstep(0.60000002384185791016f, 1.70000004768371582031f, (v_109 * v_108)) * v_129) * v_130);
            let v_132 = (v_61 <= 0.0f);
            if (v_132) {
              v_111 = v_131;
              v_112 = v_115;
              v_113 = v_132;
              break;
            }
            var v_133 : vec2<f32>;
            if (v_62) {
              let v_134 = clamp(((v_13 - WaterHistoryFsUniforms.coastRect.xy) * v_61), vec2<f32>(), vec2<f32>(46.99900054931640625f));
              let v_135 = vec2<u32>(v_134);
              let v_136 = fract(v_134);
              let v_137 = ((v_135.y * 48u) + v_135.x);
              let v_138 = (vec2<f32>(0.0f, f32((((WaterHistoryFsUniforms.coastNodes[(v_137 / 8u)][((v_137 / 2u) % 4u)] >> ((16u * (v_137 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
              let v_139 = (v_135 + vec2<u32>(1u, 0u));
              let v_140 = ((v_139.y * 48u) + v_139.x);
              let v_141 = (vec2<f32>(0.0f, f32((((WaterHistoryFsUniforms.coastNodes[(v_140 / 8u)][((v_140 / 2u) % 4u)] >> ((16u * (v_140 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
              let v_142 = (v_135 + vec2<u32>(0u, 1u));
              let v_143 = ((v_142.y * 48u) + v_142.x);
              let v_144 = (vec2<f32>(0.0f, f32((((WaterHistoryFsUniforms.coastNodes[(v_143 / 8u)][((v_143 / 2u) % 4u)] >> ((16u * (v_143 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
              let v_145 = (v_135 + vec2<u32>(1u));
              let v_146 = ((v_145.y * 48u) + v_145.x);
              let v_147 = (vec2<f32>(0.0f, f32((((WaterHistoryFsUniforms.coastNodes[(v_146 / 8u)][((v_146 / 2u) % 4u)] >> ((16u * (v_146 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
              let v_148 = v_136.x;
              let v_149 = vec2<f32>(v_148, v_148);
              let v_150 = v_136.y;
              v_133 = mix(mix(v_138, v_141, v_149), mix(v_144, v_147, v_149), vec2<f32>(v_150, v_150));
            } else {
              v_133 = vec2<f32>(1.0f, 0.0f);
            }
            if ((v_133.y <= 0.25f)) {
              v_111 = v_131;
              v_112 = v_115;
              v_113 = v_132;
              break;
            }
            var v_151 : f32;
            switch(0u) {
              default: {
                if (v_132) {
                  v_151 = 1.0f;
                  break;
                }
                var v_152 : vec2<f32>;
                if (v_62) {
                  let v_153 = clamp(((v_13 - WaterHistoryFsUniforms.coastRect.xy) * v_61), vec2<f32>(), vec2<f32>(46.99900054931640625f));
                  let v_154 = vec2<u32>(v_153);
                  let v_155 = fract(v_153);
                  let v_156 = ((v_154.y * 48u) + v_154.x);
                  let v_157 = (vec2<f32>(f32(((WaterHistoryFsUniforms.coastNodes[(v_156 / 8u)][((v_156 / 2u) % 4u)] >> ((16u * (v_156 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                  let v_158 = (v_154 + vec2<u32>(1u, 0u));
                  let v_159 = ((v_158.y * 48u) + v_158.x);
                  let v_160 = (vec2<f32>(f32(((WaterHistoryFsUniforms.coastNodes[(v_159 / 8u)][((v_159 / 2u) % 4u)] >> ((16u * (v_159 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                  let v_161 = (v_154 + vec2<u32>(0u, 1u));
                  let v_162 = ((v_161.y * 48u) + v_161.x);
                  let v_163 = (vec2<f32>(f32(((WaterHistoryFsUniforms.coastNodes[(v_162 / 8u)][((v_162 / 2u) % 4u)] >> ((16u * (v_162 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                  let v_164 = (v_154 + vec2<u32>(1u));
                  let v_165 = ((v_164.y * 48u) + v_164.x);
                  let v_166 = (vec2<f32>(f32(((WaterHistoryFsUniforms.coastNodes[(v_165 / 8u)][((v_165 / 2u) % 4u)] >> ((16u * (v_165 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                  let v_167 = v_155.x;
                  let v_168 = vec2<f32>(v_167, v_167);
                  let v_169 = v_155.y;
                  v_152 = mix(mix(v_157, v_160, v_168), mix(v_163, v_166, v_168), vec2<f32>(v_169, v_169));
                } else {
                  v_152 = vec2<f32>(1.0f, 0.0f);
                }
                let v_170 = v_152;
                var v_171 : vec2<f32>;
                if (v_62) {
                  let v_172 = clamp((((v_13 - (v_93 * 18.0f)) - WaterHistoryFsUniforms.coastRect.xy) * v_61), vec2<f32>(), vec2<f32>(46.99900054931640625f));
                  let v_173 = vec2<u32>(v_172);
                  let v_174 = fract(v_172);
                  let v_175 = ((v_173.y * 48u) + v_173.x);
                  let v_176 = (vec2<f32>(f32(((WaterHistoryFsUniforms.coastNodes[(v_175 / 8u)][((v_175 / 2u) % 4u)] >> ((16u * (v_175 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                  let v_177 = (v_173 + vec2<u32>(1u, 0u));
                  let v_178 = ((v_177.y * 48u) + v_177.x);
                  let v_179 = (vec2<f32>(f32(((WaterHistoryFsUniforms.coastNodes[(v_178 / 8u)][((v_178 / 2u) % 4u)] >> ((16u * (v_178 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                  let v_180 = (v_173 + vec2<u32>(0u, 1u));
                  let v_181 = ((v_180.y * 48u) + v_180.x);
                  let v_182 = (vec2<f32>(f32(((WaterHistoryFsUniforms.coastNodes[(v_181 / 8u)][((v_181 / 2u) % 4u)] >> ((16u * (v_181 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                  let v_183 = (v_173 + vec2<u32>(1u));
                  let v_184 = ((v_183.y * 48u) + v_183.x);
                  let v_185 = (vec2<f32>(f32(((WaterHistoryFsUniforms.coastNodes[(v_184 / 8u)][((v_184 / 2u) % 4u)] >> ((16u * (v_184 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                  let v_186 = v_174.x;
                  let v_187 = vec2<f32>(v_186, v_186);
                  let v_188 = v_174.y;
                  v_171 = mix(mix(v_176, v_179, v_187), mix(v_182, v_185, v_187), vec2<f32>(v_188, v_188));
                } else {
                  v_171 = vec2<f32>(1.0f, 0.0f);
                }
                let v_189 = v_171;
                var v_190 : vec2<f32>;
                if (v_62) {
                  let v_191 = clamp((((v_13 - (v_93 * 30.0f)) - WaterHistoryFsUniforms.coastRect.xy) * v_61), vec2<f32>(), vec2<f32>(46.99900054931640625f));
                  let v_192 = vec2<u32>(v_191);
                  let v_193 = fract(v_191);
                  let v_194 = ((v_192.y * 48u) + v_192.x);
                  let v_195 = (vec2<f32>(f32(((WaterHistoryFsUniforms.coastNodes[(v_194 / 8u)][((v_194 / 2u) % 4u)] >> ((16u * (v_194 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                  let v_196 = (v_192 + vec2<u32>(1u, 0u));
                  let v_197 = ((v_196.y * 48u) + v_196.x);
                  let v_198 = (vec2<f32>(f32(((WaterHistoryFsUniforms.coastNodes[(v_197 / 8u)][((v_197 / 2u) % 4u)] >> ((16u * (v_197 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                  let v_199 = (v_192 + vec2<u32>(0u, 1u));
                  let v_200 = ((v_199.y * 48u) + v_199.x);
                  let v_201 = (vec2<f32>(f32(((WaterHistoryFsUniforms.coastNodes[(v_200 / 8u)][((v_200 / 2u) % 4u)] >> ((16u * (v_200 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                  let v_202 = (v_192 + vec2<u32>(1u));
                  let v_203 = ((v_202.y * 48u) + v_202.x);
                  let v_204 = (vec2<f32>(f32(((WaterHistoryFsUniforms.coastNodes[(v_203 / 8u)][((v_203 / 2u) % 4u)] >> ((16u * (v_203 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                  let v_205 = v_193.x;
                  let v_206 = vec2<f32>(v_205, v_205);
                  let v_207 = v_193.y;
                  v_190 = mix(mix(v_195, v_198, v_206), mix(v_201, v_204, v_206), vec2<f32>(v_207, v_207));
                } else {
                  v_190 = vec2<f32>(1.0f, 0.0f);
                }
                let v_208 = v_190;
                let v_209 = (smoothstep(0.10000000149011611938f, 0.41999998688697814941f, v_189.x) * smoothstep(0.34999999403953552246f, 0.80000001192092895508f, v_208.x));
                v_151 = max(smoothstep(0.28000000119209289551f, 0.72000002861022949219f, v_170.x), v_209);
              }
            }
            let v_210 = v_151;
            if ((v_210 <= 0.00499999988824129105f)) {
              v_111 = v_131;
              v_112 = v_115;
              v_113 = v_132;
              break;
            }
            var v_211 : vec2<f32>;
            var v_212 : vec2<f32>;
            var v_213 : vec2<f32>;
            if (v_62) {
              let v_214 = clamp(((v_13 - WaterHistoryFsUniforms.coastRect.xy) * v_61), vec2<f32>(), vec2<f32>(46.99900054931640625f));
              let v_215 = vec2<u32>(v_214);
              let v_216 = fract(v_214);
              let v_217 = ((v_215.y * 48u) + v_215.x);
              let v_218 = (vec2<f32>(0.0f, f32((((WaterHistoryFsUniforms.coastNodes[(v_217 / 8u)][((v_217 / 2u) % 4u)] >> ((16u * (v_217 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
              let v_219 = (v_215 + vec2<u32>(1u, 0u));
              let v_220 = ((v_219.y * 48u) + v_219.x);
              let v_221 = (vec2<f32>(0.0f, f32((((WaterHistoryFsUniforms.coastNodes[(v_220 / 8u)][((v_220 / 2u) % 4u)] >> ((16u * (v_220 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
              let v_222 = (v_215 + vec2<u32>(0u, 1u));
              let v_223 = ((v_222.y * 48u) + v_222.x);
              let v_224 = (vec2<f32>(0.0f, f32((((WaterHistoryFsUniforms.coastNodes[(v_223 / 8u)][((v_223 / 2u) % 4u)] >> ((16u * (v_223 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
              let v_225 = (v_215 + vec2<u32>(1u));
              let v_226 = ((v_225.y * 48u) + v_225.x);
              let v_227 = (vec2<f32>(0.0f, f32((((WaterHistoryFsUniforms.coastNodes[(v_226 / 8u)][((v_226 / 2u) % 4u)] >> ((16u * (v_226 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
              let v_228 = v_216.x;
              let v_229 = vec2<f32>(v_228, v_228);
              let v_230 = v_216.y;
              let v_231 = vec2<f32>(v_230, v_230);
              let v_232 = mix(mix(v_218, v_221, v_229), mix(v_224, v_227, v_229), v_231);
              let v_233 = (mix((v_221 - v_218), (v_227 - v_224), v_231) * v_61);
              v_211 = (mix((v_224 - v_218), (v_227 - v_221), v_229) * v_61);
              v_212 = v_233;
              v_213 = v_232;
            } else {
              v_211 = vec2<f32>();
              v_212 = vec2<f32>();
              v_213 = vec2<f32>(1.0f, 0.0f);
            }
            let v_234 = v_213;
            let v_235 = v_212;
            let v_236 = v_211;
            let v_237 = v_234.y;
            var v_238 : vec3<f32>;
            {
              var v_239 : vec3<f32>;
              v_239 = vec3<f32>();
              var v_240 : i32;
              v_240 = 0i;
              loop {
                let v_241 = v_240;
                let v_242 = v_239;
                if ((v_241 < 10i)) {
                  continue;
                } else {
                  v_238 = v_242;
                  break;
                }

                continuing {
                  let v_243 = WaterHistoryFsUniforms.waveParameters[v_241];
                  let v_244 = v_243.xy;
                  let v_245 = (dot(v_244, (v_13 + (v_93 * v_237))) - v_243.w);
                  let v_246 = sin(v_245);
                  let v_247 = v_243.z;
                  let v_248 = (length(v_244) * v_247);
                  let v_249 = (v_244 * ((v_247 * cos(v_245)) * (1.0f + ((2.0f * v_248) * v_246))));
                  v_239 = (v_242 + vec3<f32>((v_247 * (v_246 + (v_248 * ((v_246 * v_246) - 0.5f)))), v_249.x, v_249.y));
                  v_240 = (v_241 + 1i);
                }
              }
            }
            let v_250 = v_238;
            let v_251 = v_250.yz;
            let v_252 = dot(((v_251 + (vec2<f32>(v_235.y, v_236.y) * dot(v_251, v_93)))).xy, v_93);
            let v_253 = (v_116 * vec2<f32>(0.85000002384185791016f, 0.41999998688697814941f));
            let v_254 = floor(v_253);
            let v_255 = fract(v_253);
            let v_256 = ((v_255 * v_255) * (vec2<f32>(3.0f) - (v_255 * 2.0f)));
            let v_257 = v_256.x;
            let v_258 = mix(mix(fract((sin(dot(v_254, vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_254 + vec2<f32>(1.0f, 0.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_257), mix(fract((sin(dot((v_254 + vec2<f32>(0.0f, 1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_254 + vec2<f32>(1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_257), v_256.y);
            let v_259 = (v_116 * vec2<f32>(3.59999990463256835938f, 2.20000004768371582031f));
            let v_260 = floor(v_259);
            let v_261 = fract(v_259);
            let v_262 = ((v_261 * v_261) * (vec2<f32>(3.0f) - (v_261 * 2.0f)));
            let v_263 = v_262.x;
            let v_264 = smoothstep(0.23999999463558197021f, 0.74000000953674316406f, ((0.55000001192092895508f * v_258) + (0.44999998807907104492f * mix(mix(fract((sin(dot(v_260, vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_260 + vec2<f32>(1.0f, 0.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_263), mix(fract((sin(dot((v_260 + vec2<f32>(0.0f, 1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_260 + vec2<f32>(1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_263), v_262.y))));
            let v_265 = (smoothstep(0.34999999403953552246f, 4.19999980926513671875f, v_237) * v_210);
            let v_266 = (v_258 - 0.5f);
            let v_267 = smoothstep(0.09000000357627868652f, 0.30000001192092895508f, ((0.15999999642372131348f * v_266) - v_252));
            let v_268 = v_250.x;
            v_111 = max(v_131, max((((v_265 * v_267) * smoothstep(0.21999999880790710449f, 1.04999995231628417969f, v_268)) * v_264), ((((smoothstep(3.79999995231628417969f, 4.94999980926513671875f, v_237) * v_210) * smoothstep(-0.28000000119209289551f, 0.55000001192092895508f, (v_268 + (0.23999999463558197021f * v_266)))) * v_264) * 0.89999997615814208984f)));
            v_112 = v_115;
            v_113 = v_132;
          }
        }
        let v_269 = v_113;
        let v_270 = v_112;
        let v_271 = max(v_59, v_111);
        var v_272 : f32;
        if (v_62) {
          let v_273 = (v_93 * 2.0f);
          let v_274 = (v_9 + vec2<i32>(round(v_273)));
          var v_275 : bool;
          switch(0u) {
            default: {
              let v_276 = v_274.x;
              var v_277 : bool;
              if ((v_276 >= 0i)) {
                v_277 = (v_274.y < 0i);
              } else {
                v_277 = true;
              }
              var v_278 : bool;
              if (!(v_277)) {
                v_278 = (v_276 >= v_6);
              } else {
                v_278 = true;
              }
              var v_279 : bool;
              if (!(v_278)) {
                v_279 = (v_274.y >= v_7);
              } else {
                v_279 = true;
              }
              if (v_279) {
                v_275 = false;
                break;
              }
              v_275 = (textureSampleLevel(waterMask, waterMaskSmp, ((vec2<f32>(v_274) + vec2<f32>(0.5f)) / v_8), 0.0f).x <= 0.5f);
            }
          }
          var v_280 : bool;
          if (!(v_275)) {
            let v_281 = (v_9 + vec2<i32>(round((v_93 * 4.0f))));
            var v_282 : bool;
            switch(0u) {
              default: {
                let v_283 = v_281.x;
                var v_284 : bool;
                if ((v_283 >= 0i)) {
                  v_284 = (v_281.y < 0i);
                } else {
                  v_284 = true;
                }
                var v_285 : bool;
                if (!(v_284)) {
                  v_285 = (v_283 >= v_6);
                } else {
                  v_285 = true;
                }
                var v_286 : bool;
                if (!(v_285)) {
                  v_286 = (v_281.y >= v_7);
                } else {
                  v_286 = true;
                }
                if (v_286) {
                  v_282 = false;
                  break;
                }
                v_282 = (textureSampleLevel(waterMask, waterMaskSmp, ((vec2<f32>(v_281) + vec2<f32>(0.5f)) / v_8), 0.0f).x <= 0.5f);
              }
            }
            v_280 = v_282;
          } else {
            v_280 = true;
          }
          var v_287 : bool;
          if (!(v_280)) {
            let v_288 = (v_9 + vec2<i32>(round((v_273 + (v_270 * 2.0f)))));
            var v_289 : bool;
            switch(0u) {
              default: {
                let v_290 = v_288.x;
                var v_291 : bool;
                if ((v_290 >= 0i)) {
                  v_291 = (v_288.y < 0i);
                } else {
                  v_291 = true;
                }
                var v_292 : bool;
                if (!(v_291)) {
                  v_292 = (v_290 >= v_6);
                } else {
                  v_292 = true;
                }
                var v_293 : bool;
                if (!(v_292)) {
                  v_293 = (v_288.y >= v_7);
                } else {
                  v_293 = true;
                }
                if (v_293) {
                  v_289 = false;
                  break;
                }
                v_289 = (textureSampleLevel(waterMask, waterMaskSmp, ((vec2<f32>(v_288) + vec2<f32>(0.5f)) / v_8), 0.0f).x <= 0.5f);
              }
            }
            v_287 = v_289;
          } else {
            v_287 = true;
          }
          var v_294 : bool;
          if (!(v_287)) {
            let v_295 = (v_9 + vec2<i32>(round((v_273 - (v_270 * 2.0f)))));
            var v_296 : bool;
            switch(0u) {
              default: {
                let v_297 = v_295.x;
                var v_298 : bool;
                if ((v_297 >= 0i)) {
                  v_298 = (v_295.y < 0i);
                } else {
                  v_298 = true;
                }
                var v_299 : bool;
                if (!(v_298)) {
                  v_299 = (v_297 >= v_6);
                } else {
                  v_299 = true;
                }
                var v_300 : bool;
                if (!(v_299)) {
                  v_300 = (v_295.y >= v_7);
                } else {
                  v_300 = true;
                }
                if (v_300) {
                  v_296 = false;
                  break;
                }
                v_296 = (textureSampleLevel(waterMask, waterMaskSmp, ((vec2<f32>(v_295) + vec2<f32>(0.5f)) / v_8), 0.0f).x <= 0.5f);
              }
            }
            v_294 = v_296;
          } else {
            v_294 = true;
          }
          let v_301 = v_294;
          var v_302 : bool;
          if (!(v_301)) {
            let v_303 = (v_9 + vec2<i32>(round((v_93 * 8.0f))));
            var v_304 : bool;
            switch(0u) {
              default: {
                let v_305 = v_303.x;
                var v_306 : bool;
                if ((v_305 >= 0i)) {
                  v_306 = (v_303.y < 0i);
                } else {
                  v_306 = true;
                }
                var v_307 : bool;
                if (!(v_306)) {
                  v_307 = (v_305 >= v_6);
                } else {
                  v_307 = true;
                }
                var v_308 : bool;
                if (!(v_307)) {
                  v_308 = (v_303.y >= v_7);
                } else {
                  v_308 = true;
                }
                if (v_308) {
                  v_304 = false;
                  break;
                }
                v_304 = (textureSampleLevel(waterMask, waterMaskSmp, ((vec2<f32>(v_303) + vec2<f32>(0.5f)) / v_8), 0.0f).x <= 0.5f);
              }
            }
            v_302 = v_304;
          } else {
            v_302 = true;
          }
          var v_309 : bool;
          if (!(v_302)) {
            let v_310 = (v_9 + vec2<i32>(round((v_93 * 13.0f))));
            var v_311 : bool;
            switch(0u) {
              default: {
                let v_312 = v_310.x;
                var v_313 : bool;
                if ((v_312 >= 0i)) {
                  v_313 = (v_310.y < 0i);
                } else {
                  v_313 = true;
                }
                var v_314 : bool;
                if (!(v_313)) {
                  v_314 = (v_312 >= v_6);
                } else {
                  v_314 = true;
                }
                var v_315 : bool;
                if (!(v_314)) {
                  v_315 = (v_310.y >= v_7);
                } else {
                  v_315 = true;
                }
                if (v_315) {
                  v_311 = false;
                  break;
                }
                v_311 = (textureSampleLevel(waterMask, waterMaskSmp, ((vec2<f32>(v_310) + vec2<f32>(0.5f)) / v_8), 0.0f).x <= 0.5f);
              }
            }
            v_309 = v_311;
          } else {
            v_309 = true;
          }
          let v_316 = v_309;
          let v_317 = (v_9 - vec2<i32>(round((v_93 * 4.0f))));
          var v_318 : bool;
          switch(0u) {
            default: {
              let v_319 = v_317.x;
              var v_320 : bool;
              if ((v_319 >= 0i)) {
                v_320 = (v_317.y < 0i);
              } else {
                v_320 = true;
              }
              var v_321 : bool;
              if (!(v_320)) {
                v_321 = (v_319 >= v_6);
              } else {
                v_321 = true;
              }
              var v_322 : bool;
              if (!(v_321)) {
                v_322 = (v_317.y >= v_7);
              } else {
                v_322 = true;
              }
              if (v_322) {
                v_318 = false;
                break;
              }
              v_318 = (textureSampleLevel(waterMask, waterMaskSmp, ((vec2<f32>(v_317) + vec2<f32>(0.5f)) / v_8), 0.0f).x <= 0.5f);
            }
          }
          var v_323 : bool;
          if (!(v_318)) {
            let v_324 = (v_9 - vec2<i32>(round((v_93 * 10.0f))));
            var v_325 : bool;
            switch(0u) {
              default: {
                let v_326 = v_324.x;
                var v_327 : bool;
                if ((v_326 >= 0i)) {
                  v_327 = (v_324.y < 0i);
                } else {
                  v_327 = true;
                }
                var v_328 : bool;
                if (!(v_327)) {
                  v_328 = (v_326 >= v_6);
                } else {
                  v_328 = true;
                }
                var v_329 : bool;
                if (!(v_328)) {
                  v_329 = (v_324.y >= v_7);
                } else {
                  v_329 = true;
                }
                if (v_329) {
                  v_325 = false;
                  break;
                }
                v_325 = (textureSampleLevel(waterMask, waterMaskSmp, ((vec2<f32>(v_324) + vec2<f32>(0.5f)) / v_8), 0.0f).x <= 0.5f);
              }
            }
            v_323 = !(v_325);
          } else {
            v_323 = false;
          }
          var v_330 : f32;
          if (select(false, v_323, v_316)) {
            var v_331 : f32;
            switch(0u) {
              default: {
                if (v_269) {
                  v_331 = 1.0f;
                  break;
                }
                var v_332 : vec2<f32>;
                if (v_62) {
                  let v_333 = clamp(((v_13 - WaterHistoryFsUniforms.coastRect.xy) * v_61), vec2<f32>(), vec2<f32>(46.99900054931640625f));
                  let v_334 = vec2<u32>(v_333);
                  let v_335 = fract(v_333);
                  let v_336 = ((v_334.y * 48u) + v_334.x);
                  let v_337 = (vec2<f32>(f32(((WaterHistoryFsUniforms.coastNodes[(v_336 / 8u)][((v_336 / 2u) % 4u)] >> ((16u * (v_336 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                  let v_338 = (v_334 + vec2<u32>(1u, 0u));
                  let v_339 = ((v_338.y * 48u) + v_338.x);
                  let v_340 = (vec2<f32>(f32(((WaterHistoryFsUniforms.coastNodes[(v_339 / 8u)][((v_339 / 2u) % 4u)] >> ((16u * (v_339 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                  let v_341 = (v_334 + vec2<u32>(0u, 1u));
                  let v_342 = ((v_341.y * 48u) + v_341.x);
                  let v_343 = (vec2<f32>(f32(((WaterHistoryFsUniforms.coastNodes[(v_342 / 8u)][((v_342 / 2u) % 4u)] >> ((16u * (v_342 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                  let v_344 = (v_334 + vec2<u32>(1u));
                  let v_345 = ((v_344.y * 48u) + v_344.x);
                  let v_346 = (vec2<f32>(f32(((WaterHistoryFsUniforms.coastNodes[(v_345 / 8u)][((v_345 / 2u) % 4u)] >> ((16u * (v_345 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                  let v_347 = v_335.x;
                  let v_348 = vec2<f32>(v_347, v_347);
                  let v_349 = v_335.y;
                  v_332 = mix(mix(v_337, v_340, v_348), mix(v_343, v_346, v_348), vec2<f32>(v_349, v_349));
                } else {
                  v_332 = vec2<f32>(1.0f, 0.0f);
                }
                let v_350 = v_332;
                var v_351 : vec2<f32>;
                if (v_62) {
                  let v_352 = clamp((((v_13 - (v_93 * 18.0f)) - WaterHistoryFsUniforms.coastRect.xy) * v_61), vec2<f32>(), vec2<f32>(46.99900054931640625f));
                  let v_353 = vec2<u32>(v_352);
                  let v_354 = fract(v_352);
                  let v_355 = ((v_353.y * 48u) + v_353.x);
                  let v_356 = (vec2<f32>(f32(((WaterHistoryFsUniforms.coastNodes[(v_355 / 8u)][((v_355 / 2u) % 4u)] >> ((16u * (v_355 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                  let v_357 = (v_353 + vec2<u32>(1u, 0u));
                  let v_358 = ((v_357.y * 48u) + v_357.x);
                  let v_359 = (vec2<f32>(f32(((WaterHistoryFsUniforms.coastNodes[(v_358 / 8u)][((v_358 / 2u) % 4u)] >> ((16u * (v_358 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                  let v_360 = (v_353 + vec2<u32>(0u, 1u));
                  let v_361 = ((v_360.y * 48u) + v_360.x);
                  let v_362 = (vec2<f32>(f32(((WaterHistoryFsUniforms.coastNodes[(v_361 / 8u)][((v_361 / 2u) % 4u)] >> ((16u * (v_361 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                  let v_363 = (v_353 + vec2<u32>(1u));
                  let v_364 = ((v_363.y * 48u) + v_363.x);
                  let v_365 = (vec2<f32>(f32(((WaterHistoryFsUniforms.coastNodes[(v_364 / 8u)][((v_364 / 2u) % 4u)] >> ((16u * (v_364 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                  let v_366 = v_354.x;
                  let v_367 = vec2<f32>(v_366, v_366);
                  let v_368 = v_354.y;
                  v_351 = mix(mix(v_356, v_359, v_367), mix(v_362, v_365, v_367), vec2<f32>(v_368, v_368));
                } else {
                  v_351 = vec2<f32>(1.0f, 0.0f);
                }
                let v_369 = v_351;
                var v_370 : vec2<f32>;
                if (v_62) {
                  let v_371 = clamp((((v_13 - (v_93 * 30.0f)) - WaterHistoryFsUniforms.coastRect.xy) * v_61), vec2<f32>(), vec2<f32>(46.99900054931640625f));
                  let v_372 = vec2<u32>(v_371);
                  let v_373 = fract(v_371);
                  let v_374 = ((v_372.y * 48u) + v_372.x);
                  let v_375 = (vec2<f32>(f32(((WaterHistoryFsUniforms.coastNodes[(v_374 / 8u)][((v_374 / 2u) % 4u)] >> ((16u * (v_374 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                  let v_376 = (v_372 + vec2<u32>(1u, 0u));
                  let v_377 = ((v_376.y * 48u) + v_376.x);
                  let v_378 = (vec2<f32>(f32(((WaterHistoryFsUniforms.coastNodes[(v_377 / 8u)][((v_377 / 2u) % 4u)] >> ((16u * (v_377 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                  let v_379 = (v_372 + vec2<u32>(0u, 1u));
                  let v_380 = ((v_379.y * 48u) + v_379.x);
                  let v_381 = (vec2<f32>(f32(((WaterHistoryFsUniforms.coastNodes[(v_380 / 8u)][((v_380 / 2u) % 4u)] >> ((16u * (v_380 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                  let v_382 = (v_372 + vec2<u32>(1u));
                  let v_383 = ((v_382.y * 48u) + v_382.x);
                  let v_384 = (vec2<f32>(f32(((WaterHistoryFsUniforms.coastNodes[(v_383 / 8u)][((v_383 / 2u) % 4u)] >> ((16u * (v_383 % 2u)) & 31u)) & 255u)), 0.0f) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                  let v_385 = v_373.x;
                  let v_386 = vec2<f32>(v_385, v_385);
                  let v_387 = v_373.y;
                  v_370 = mix(mix(v_375, v_378, v_386), mix(v_381, v_384, v_386), vec2<f32>(v_387, v_387));
                } else {
                  v_370 = vec2<f32>(1.0f, 0.0f);
                }
                let v_388 = v_370;
                let v_389 = (smoothstep(0.10000000149011611938f, 0.41999998688697814941f, v_369.x) * smoothstep(0.34999999403953552246f, 0.80000001192092895508f, v_388.x));
                v_331 = max(smoothstep(0.28000000119209289551f, 0.72000002861022949219f, v_350.x), v_389);
              }
            }
            let v_390 = v_331;
            var v_391 : f32;
            if ((v_390 > 0.00999999977648258209f)) {
              var v_392 : vec2<f32>;
              if (v_62) {
                let v_393 = clamp(((v_13 - WaterHistoryFsUniforms.coastRect.xy) * v_61), vec2<f32>(), vec2<f32>(46.99900054931640625f));
                let v_394 = vec2<u32>(v_393);
                let v_395 = fract(v_393);
                let v_396 = ((v_394.y * 48u) + v_394.x);
                let v_397 = (vec2<f32>(0.0f, f32((((WaterHistoryFsUniforms.coastNodes[(v_396 / 8u)][((v_396 / 2u) % 4u)] >> ((16u * (v_396 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                let v_398 = (v_394 + vec2<u32>(1u, 0u));
                let v_399 = ((v_398.y * 48u) + v_398.x);
                let v_400 = (vec2<f32>(0.0f, f32((((WaterHistoryFsUniforms.coastNodes[(v_399 / 8u)][((v_399 / 2u) % 4u)] >> ((16u * (v_399 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                let v_401 = (v_394 + vec2<u32>(0u, 1u));
                let v_402 = ((v_401.y * 48u) + v_401.x);
                let v_403 = (vec2<f32>(0.0f, f32((((WaterHistoryFsUniforms.coastNodes[(v_402 / 8u)][((v_402 / 2u) % 4u)] >> ((16u * (v_402 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                let v_404 = (v_394 + vec2<u32>(1u));
                let v_405 = ((v_404.y * 48u) + v_404.x);
                let v_406 = (vec2<f32>(0.0f, f32((((WaterHistoryFsUniforms.coastNodes[(v_405 / 8u)][((v_405 / 2u) % 4u)] >> ((16u * (v_405 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
                let v_407 = v_395.x;
                let v_408 = vec2<f32>(v_407, v_407);
                let v_409 = v_395.y;
                v_392 = mix(mix(v_397, v_400, v_408), mix(v_403, v_406, v_408), vec2<f32>(v_409, v_409));
              } else {
                v_392 = vec2<f32>(1.0f, 0.0f);
              }
              let v_410 = (v_13 + (v_93 * v_392.y));
              var v_411 : vec3<f32>;
              {
                var v_412 : vec3<f32>;
                v_412 = vec3<f32>();
                var v_413 : i32;
                v_413 = 0i;
                loop {
                  let v_414 = v_413;
                  let v_415 = v_412;
                  if ((v_414 < 10i)) {
                    continue;
                  } else {
                    v_411 = v_415;
                    break;
                  }

                  continuing {
                    let v_416 = WaterHistoryFsUniforms.waveParameters[v_414];
                    let v_417 = v_416.xy;
                    let v_418 = sin((dot(v_417, v_410) - v_416.w));
                    let v_419 = v_416.z;
                    v_412 = (v_415 + vec3<f32>((v_419 * (v_418 + ((length(v_417) * v_419) * ((v_418 * v_418) - 0.5f)))), 0.0f, 0.0f));
                    v_413 = (v_414 + 1i);
                  }
                }
              }
              let v_420 = v_411;
              let v_421 = (v_13 * 0.55000001192092895508f);
              let v_422 = floor(v_421);
              let v_423 = fract(v_421);
              let v_424 = ((v_423 * v_423) * (vec2<f32>(3.0f) - (v_423 * 2.0f)));
              let v_425 = v_424.x;
              let v_426 = (0.60000002384185791016f * mix(mix(fract((sin(dot(v_422, vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_422 + vec2<f32>(1.0f, 0.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_425), mix(fract((sin(dot((v_422 + vec2<f32>(0.0f, 1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_422 + vec2<f32>(1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_425), v_424.y));
              let v_427 = ((v_13 * 1.89999997615814208984f) + vec2<f32>(11.30000019073486328125f));
              let v_428 = floor(v_427);
              let v_429 = fract(v_427);
              let v_430 = ((v_429 * v_429) * (vec2<f32>(3.0f) - (v_429 * 2.0f)));
              let v_431 = v_430.x;
              let v_432 = (v_426 + (0.40000000596046447754f * mix(mix(fract((sin(dot(v_428, vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_428 + vec2<f32>(1.0f, 0.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_431), mix(fract((sin(dot((v_428 + vec2<f32>(0.0f, 1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), fract((sin(dot((v_428 + vec2<f32>(1.0f)), vec2<f32>(127.09999847412109375f, 311.70001220703125f))) * 43758.546875f)), v_431), v_430.y)));
              let v_433 = smoothstep(-0.34999999403953552246f, 0.5f, (v_420.x + (0.30000001192092895508f * (v_432 - 0.5f))));
              var v_434 : f32;
              if (v_301) {
                v_434 = (0.30000001192092895508f + (0.69999998807907104492f * v_433));
              } else {
                v_434 = (0.85000002384185791016f * v_433);
              }
              v_391 = max(v_271, ((v_434 * v_390) * smoothstep(0.21999999880790710449f, 0.69999998807907104492f, v_432)));
            } else {
              v_391 = v_271;
            }
            v_330 = v_391;
          } else {
            v_330 = v_271;
          }
          v_272 = v_330;
        } else {
          v_272 = v_271;
        }
        v_60 = v_272;
      } else {
        v_60 = v_59;
      }
      let v_435 = v_60;
      let v_436 = WaterHistoryFsUniforms.stampRect.z;
      var v_437 : f32;
      var v_438 : f32;
      if ((v_436 > 0.0f)) {
        let v_439 = ((v_13 - WaterHistoryFsUniforms.stampRect.xy) * v_436);
        let v_440 = v_439.x;
        let v_441 = WaterHistoryFsUniforms.stampRect.w;
        var v_442 : bool;
        if ((v_440 >= v_441)) {
          v_442 = (v_439.y >= v_441);
        } else {
          v_442 = false;
        }
        var v_443 : bool;
        if (v_442) {
          v_443 = (v_440 <= (1.0f - v_441));
        } else {
          v_443 = false;
        }
        var v_444 : bool;
        if (v_443) {
          v_444 = (v_439.y <= (1.0f - v_441));
        } else {
          v_444 = false;
        }
        var v_445 : f32;
        var v_446 : f32;
        if (v_444) {
          let v_447 = textureSampleLevel(stampField, stampFieldSmp, v_439, 0.0f);
          let v_448 = v_447.x;
          let v_449 = (clamp(v_447.w, 0.0f, 1.0f) * clamp((v_448 * 3.33333325386047363281f), 0.0f, 1.0f));
          let v_450 = max(v_448, 0.0f);
          let v_451 = max(v_435, clamp((v_449 * WaterHistoryFsUniforms.foamCoefficients.y), 0.0f, 1.0f));
          v_445 = v_450;
          v_446 = v_451;
        } else {
          v_445 = 0.0f;
          v_446 = v_435;
        }
        let v_452 = v_446;
        v_437 = v_445;
        v_438 = v_452;
      } else {
        v_437 = 0.0f;
        v_438 = v_435;
      }
      let v_453 = v_438;
      let v_454 = v_437;
      var v_455 : vec4<f32>;
      switch(0u) {
        default: {
          let v_456 = (v_9 + v_35);
          let v_457 = v_456.x;
          var v_458 : bool;
          if ((v_457 >= 0i)) {
            v_458 = (v_456.y < 0i);
          } else {
            v_458 = true;
          }
          var v_459 : bool;
          if (!(v_458)) {
            v_459 = (v_457 >= v_6);
          } else {
            v_459 = true;
          }
          var v_460 : bool;
          if (!(v_459)) {
            v_460 = (v_456.y >= v_7);
          } else {
            v_460 = true;
          }
          if (v_460) {
            v_455 = vec4<f32>();
            break;
          }
          let v_461 = textureSampleLevel(previousState, previousStateSmp, ((vec2<f32>(v_456) + vec2<f32>(0.5f)) / v_8), 0.0f);
          var v_462 : vec4<f32>;
          if ((WaterHistoryFsUniforms.historyCounts.z != 0i)) {
            let v_463 = (2.00787401199340820312f * WaterHistoryFsUniforms.rippleCoefficients.z);
            var v_464 : vec4<f32> = vec4<f32>();
            v_464.y = ((v_461.y - 0.50196081399917602539f) * v_463);
            var v_465 : vec4<f32> = v_464;
            v_465.z = ((v_461.z - 0.50196081399917602539f) * v_463);
            v_462 = v_465;
          } else {
            v_462 = v_461;
          }
          v_455 = v_462;
        }
      }
      let v_466 = v_455;
      var v_467 : vec4<f32>;
      switch(0u) {
        default: {
          let v_468 = ((v_9 + vec2<i32>(1i, 0i)) + v_35);
          let v_469 = v_468.x;
          var v_470 : bool;
          if ((v_469 >= 0i)) {
            v_470 = (v_468.y < 0i);
          } else {
            v_470 = true;
          }
          var v_471 : bool;
          if (!(v_470)) {
            v_471 = (v_469 >= v_6);
          } else {
            v_471 = true;
          }
          var v_472 : bool;
          if (!(v_471)) {
            v_472 = (v_468.y >= v_7);
          } else {
            v_472 = true;
          }
          if (v_472) {
            v_467 = vec4<f32>();
            break;
          }
          let v_473 = textureSampleLevel(previousState, previousStateSmp, ((vec2<f32>(v_468) + vec2<f32>(0.5f)) / v_8), 0.0f);
          var v_474 : vec4<f32>;
          if ((WaterHistoryFsUniforms.historyCounts.z != 0i)) {
            var v_475 : vec4<f32> = vec4<f32>();
            v_475.y = ((v_473.y - 0.50196081399917602539f) * (2.00787401199340820312f * WaterHistoryFsUniforms.rippleCoefficients.z));
            v_474 = v_475;
          } else {
            v_474 = v_473;
          }
          v_467 = v_474;
        }
      }
      let v_476 = v_467.y;
      var v_477 : vec4<f32>;
      switch(0u) {
        default: {
          let v_478 = ((v_9 - vec2<i32>(1i, 0i)) + v_35);
          let v_479 = v_478.x;
          var v_480 : bool;
          if ((v_479 >= 0i)) {
            v_480 = (v_478.y < 0i);
          } else {
            v_480 = true;
          }
          var v_481 : bool;
          if (!(v_480)) {
            v_481 = (v_479 >= v_6);
          } else {
            v_481 = true;
          }
          var v_482 : bool;
          if (!(v_481)) {
            v_482 = (v_478.y >= v_7);
          } else {
            v_482 = true;
          }
          if (v_482) {
            v_477 = vec4<f32>();
            break;
          }
          let v_483 = textureSampleLevel(previousState, previousStateSmp, ((vec2<f32>(v_478) + vec2<f32>(0.5f)) / v_8), 0.0f);
          var v_484 : vec4<f32>;
          if ((WaterHistoryFsUniforms.historyCounts.z != 0i)) {
            var v_485 : vec4<f32> = vec4<f32>();
            v_485.y = ((v_483.y - 0.50196081399917602539f) * (2.00787401199340820312f * WaterHistoryFsUniforms.rippleCoefficients.z));
            v_484 = v_485;
          } else {
            v_484 = v_483;
          }
          v_477 = v_484;
        }
      }
      let v_486 = (v_476 + v_477.y);
      var v_487 : vec4<f32>;
      switch(0u) {
        default: {
          let v_488 = ((v_9 + vec2<i32>(0i, 1i)) + v_35);
          let v_489 = v_488.x;
          var v_490 : bool;
          if ((v_489 >= 0i)) {
            v_490 = (v_488.y < 0i);
          } else {
            v_490 = true;
          }
          var v_491 : bool;
          if (!(v_490)) {
            v_491 = (v_489 >= v_6);
          } else {
            v_491 = true;
          }
          var v_492 : bool;
          if (!(v_491)) {
            v_492 = (v_488.y >= v_7);
          } else {
            v_492 = true;
          }
          if (v_492) {
            v_487 = vec4<f32>();
            break;
          }
          let v_493 = textureSampleLevel(previousState, previousStateSmp, ((vec2<f32>(v_488) + vec2<f32>(0.5f)) / v_8), 0.0f);
          var v_494 : vec4<f32>;
          if ((WaterHistoryFsUniforms.historyCounts.z != 0i)) {
            var v_495 : vec4<f32> = vec4<f32>();
            v_495.y = ((v_493.y - 0.50196081399917602539f) * (2.00787401199340820312f * WaterHistoryFsUniforms.rippleCoefficients.z));
            v_494 = v_495;
          } else {
            v_494 = v_493;
          }
          v_487 = v_494;
        }
      }
      let v_496 = (v_486 + v_487.y);
      var v_497 : vec4<f32>;
      switch(0u) {
        default: {
          let v_498 = ((v_9 - vec2<i32>(0i, 1i)) + v_35);
          let v_499 = v_498.x;
          var v_500 : bool;
          if ((v_499 >= 0i)) {
            v_500 = (v_498.y < 0i);
          } else {
            v_500 = true;
          }
          var v_501 : bool;
          if (!(v_500)) {
            v_501 = (v_499 >= v_6);
          } else {
            v_501 = true;
          }
          var v_502 : bool;
          if (!(v_501)) {
            v_502 = (v_498.y >= v_7);
          } else {
            v_502 = true;
          }
          if (v_502) {
            v_497 = vec4<f32>();
            break;
          }
          let v_503 = textureSampleLevel(previousState, previousStateSmp, ((vec2<f32>(v_498) + vec2<f32>(0.5f)) / v_8), 0.0f);
          var v_504 : vec4<f32>;
          if ((WaterHistoryFsUniforms.historyCounts.z != 0i)) {
            var v_505 : vec4<f32> = vec4<f32>();
            v_505.y = ((v_503.y - 0.50196081399917602539f) * (2.00787401199340820312f * WaterHistoryFsUniforms.rippleCoefficients.z));
            v_504 = v_505;
          } else {
            v_504 = v_503;
          }
          v_497 = v_504;
        }
      }
      let v_506 = v_466.y;
      let v_507 = ((v_496 + v_497.y) - (4.0f * v_506));
      let v_508 = ((((2.0f * v_506) - v_466.z) + (WaterHistoryFsUniforms.rippleCoefficients.x * v_507)) * WaterHistoryFsUniforms.rippleCoefficients.y);
      var v_509 : f32;
      {
        var v_510 : f32;
        v_510 = v_508;
        var v_511 : i32;
        v_511 = 0i;
        loop {
          var v_512 : f32;
          let v_513 = v_511;
          let v_514 = v_510;
          if ((v_513 < 16i)) {
            if ((v_513 >= WaterHistoryFsUniforms.historyCounts.x)) {
              v_509 = v_514;
              break;
            }
            let v_515 = (distance(v_13, WaterHistoryFsUniforms.sources[v_513].xy) / WaterHistoryFsUniforms.sources[v_513].z);
            var v_516 : f32;
            if ((v_515 < 1.0f)) {
              v_516 = (v_514 + (WaterHistoryFsUniforms.sources[v_513].w * (1.0f - (v_515 * v_515))));
            } else {
              v_516 = v_514;
            }
            v_512 = v_516;
            continue;
          } else {
            v_509 = v_514;
            break;
          }

          continuing {
            v_510 = v_512;
            v_511 = (v_513 + 1i);
          }
        }
      }
      let v_517 = v_509;
      let v_518 = WaterHistoryFsUniforms.rain.w;
      var v_519 : bool;
      if ((v_518 > 0.0f)) {
        v_519 = (distance(v_13, WaterHistoryFsUniforms.rain.xy) < WaterHistoryFsUniforms.rain.z);
      } else {
        v_519 = false;
      }
      var v_520 : f32;
      if (v_519) {
        let v_521 = vec2<i32>(floor((v_13 / vec2<f32>(v_12, v_12))));
        let v_522 = WaterHistoryFsUniforms.historyParams.w;
        let v_523 = (((bitcast<u32>(v_521.x) * 1664525u) ^ (bitcast<u32>(v_521.y) * 22695477u)) ^ (bitcast<u32>(v_522) * 2654435761u));
        let v_524 = ((v_523 ^ (v_523 >> 16u)) * 2146121005u);
        let v_525 = ((v_524 ^ (v_524 >> 15u)) * 2221713035u);
        var v_526 : f32;
        if ((f32(((v_525 ^ (v_525 >> 16u)) & 16777215u)) < (v_518 * 16777216.0f))) {
          v_526 = (v_517 + WaterHistoryFsUniforms.rippleCoefficients.w);
        } else {
          v_526 = v_517;
        }
        v_520 = v_526;
      } else {
        v_520 = v_517;
      }
      let v_527 = v_520;
      let v_528 = WaterHistoryFsUniforms.rippleCoefficients.z;
      let v_529 = clamp(v_527, -(v_528), v_528);
      let v_530 = WaterHistoryFsUniforms.historyOrigin.w;
      var v_531 : bool;
      if ((v_530 > 0.0f)) {
        let v_532 = (v_9 + vec2<i32>(2i, 0i));
        var v_533 : bool;
        switch(0u) {
          default: {
            let v_534 = v_532.x;
            var v_535 : bool;
            if ((v_534 >= 0i)) {
              v_535 = (v_532.y < 0i);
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
              v_537 = (v_532.y >= v_7);
            } else {
              v_537 = true;
            }
            if (v_537) {
              v_533 = false;
              break;
            }
            v_533 = (textureSampleLevel(waterMask, waterMaskSmp, ((vec2<f32>(v_532) + vec2<f32>(0.5f)) / v_8), 0.0f).x <= 0.5f);
          }
        }
        var v_538 : bool;
        if (!(v_533)) {
          let v_539 = (v_9 - vec2<i32>(2i, 0i));
          var v_540 : bool;
          switch(0u) {
            default: {
              let v_541 = v_539.x;
              var v_542 : bool;
              if ((v_541 >= 0i)) {
                v_542 = (v_539.y < 0i);
              } else {
                v_542 = true;
              }
              var v_543 : bool;
              if (!(v_542)) {
                v_543 = (v_541 >= v_6);
              } else {
                v_543 = true;
              }
              var v_544 : bool;
              if (!(v_543)) {
                v_544 = (v_539.y >= v_7);
              } else {
                v_544 = true;
              }
              if (v_544) {
                v_540 = false;
                break;
              }
              v_540 = (textureSampleLevel(waterMask, waterMaskSmp, ((vec2<f32>(v_539) + vec2<f32>(0.5f)) / v_8), 0.0f).x <= 0.5f);
            }
          }
          v_538 = v_540;
        } else {
          v_538 = true;
        }
        var v_545 : bool;
        if (!(v_538)) {
          let v_546 = (v_9 + vec2<i32>(0i, 2i));
          var v_547 : bool;
          switch(0u) {
            default: {
              let v_548 = v_546.x;
              var v_549 : bool;
              if ((v_548 >= 0i)) {
                v_549 = (v_546.y < 0i);
              } else {
                v_549 = true;
              }
              var v_550 : bool;
              if (!(v_549)) {
                v_550 = (v_548 >= v_6);
              } else {
                v_550 = true;
              }
              var v_551 : bool;
              if (!(v_550)) {
                v_551 = (v_546.y >= v_7);
              } else {
                v_551 = true;
              }
              if (v_551) {
                v_547 = false;
                break;
              }
              v_547 = (textureSampleLevel(waterMask, waterMaskSmp, ((vec2<f32>(v_546) + vec2<f32>(0.5f)) / v_8), 0.0f).x <= 0.5f);
            }
          }
          v_545 = v_547;
        } else {
          v_545 = true;
        }
        var v_552 : bool;
        if (!(v_545)) {
          let v_553 = (v_9 - vec2<i32>(0i, 2i));
          var v_554 : bool;
          switch(0u) {
            default: {
              let v_555 = v_553.x;
              var v_556 : bool;
              if ((v_555 >= 0i)) {
                v_556 = (v_553.y < 0i);
              } else {
                v_556 = true;
              }
              var v_557 : bool;
              if (!(v_556)) {
                v_557 = (v_555 >= v_6);
              } else {
                v_557 = true;
              }
              var v_558 : bool;
              if (!(v_557)) {
                v_558 = (v_553.y >= v_7);
              } else {
                v_558 = true;
              }
              if (v_558) {
                v_554 = false;
                break;
              }
              v_554 = (textureSampleLevel(waterMask, waterMaskSmp, ((vec2<f32>(v_553) + vec2<f32>(0.5f)) / v_8), 0.0f).x <= 0.5f);
            }
          }
          v_552 = v_554;
        } else {
          v_552 = true;
        }
        v_531 = v_552;
      } else {
        v_531 = false;
      }
      var v_559 : f32;
      if (v_531) {
        v_559 = max(v_453, (smoothstep(0.05000000074505805969f, 0.20000000298023223877f, v_454) * v_530));
      } else {
        v_559 = v_453;
      }
      let v_560 = v_559;
      var v_561 : vec4<f32>;
      switch(0u) {
        default: {
          if ((WaterHistoryFsUniforms.historyCounts.z != 0i)) {
            let v_562 = max(v_528, 0.00000999999974737875f);
            v_561 = vec4<f32>(clamp(v_560, 0.0f, 1.0f), (0.50196081399917602539f + (clamp((v_529 / v_562), -1.0f, 1.0f) * 0.4980392158031463623f)), (0.50196081399917602539f + (clamp((v_506 / v_562), -1.0f, 1.0f) * 0.4980392158031463623f)), 0.0f);
            break;
          }
          v_561 = vec4<f32>(v_560, v_529, v_506, 0.0f);
        }
      }
      v_2 = v_561;
    }
  }
  v = v_2;
}

@fragment
fn main(@builtin(position) v_563 : vec4<f32>) -> @location(0u) vec4<f32> {
  main_inner(v_563);
  return v;
}
