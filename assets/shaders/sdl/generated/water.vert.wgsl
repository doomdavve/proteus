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
  waveParameters : array<vec4<f32>, 3u>,
  radialOrigin : array<vec4<f32>, 4u>,
  radialMotion : array<vec4<f32>, 4u>,
  stormArea : vec4<f32>,
  stormPhase : vec4<f32>,
  stormMotion : vec4<f32>,
  vesselOrigin : vec4<f32>,
  vesselMotion : vec4<f32>,
  vesselShape : vec4<f32>,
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
    var v_17 : vec3<f32> = v_5;
    v_17.y = 0.0f;
    let v_18 = v_17;
    var v_19 : vec3<f32>;
    {
      var v_20 : vec3<f32>;
      v_20 = v_18;
      var v_21 : i32;
      v_21 = 0i;
      loop {
        let v_22 = v_21;
        let v_23 = v_20;
        if ((v_22 < 3i)) {
          continue;
        } else {
          v_19 = v_23;
          break;
        }

        continuing {
          let v_24 = WaterVsUniforms.waveParameters[v_22];
          var v_25 : vec3<f32> = v_23;
          v_25.y = (v_23.y + (v_24.z * sin((dot(v_24.xy, v_23.xz) - v_24.w))));
          v_20 = v_25;
          v_21 = (v_22 + 1i);
        }
      }
    }
    let v_26 = v_19;
    let v_27 = v_26.xz;
    let v_28 = WaterVsUniforms.wakeParams.y;
    var v_29 : vec3<f32>;
    switch(0u) {
      default: {
        let v_30 = (v_27 - WaterVsUniforms.wakeParams.zw);
        let v_31 = (24.0f - v_30.x);
        let v_32 = (v_31 * 0.25f);
        let v_33 = (v_28 - v_32);
        let v_34 = WaterVsUniforms.wakeParams.x;
        var v_35 : bool;
        if (!((v_34 == 0.0f))) {
          v_35 = (v_32 <= 0.0f);
        } else {
          v_35 = true;
        }
        var v_36 : bool;
        if (!(v_35)) {
          v_36 = (v_32 >= 12.0f);
        } else {
          v_36 = true;
        }
        var v_37 : bool;
        if (!(v_36)) {
          v_37 = (v_33 <= 0.0f);
        } else {
          v_37 = true;
        }
        var v_38 : bool;
        if (!(v_37)) {
          v_38 = (v_33 >= 12.0f);
        } else {
          v_38 = true;
        }
        if (v_38) {
          v_29 = vec3<f32>();
          break;
        }
        let v_39 = (v_30.y + 8.0f);
        let v_40 = (sqrt(((v_39 * v_39) + 0.25f)) - (2.40000009536743164062f * v_33));
        if ((abs(v_40) >= 5.0f)) {
          v_29 = vec3<f32>();
          break;
        }
        let v_41 = (1.0f - ((v_40 * v_40) * 0.03999999910593032837f));
        let v_42 = (((sin((1.04719758033752441406f * v_40)) * v_41) * v_41) * v_41);
        let v_43 = sin((v_31 * 0.06544984877109527588f));
        let v_44 = sin((v_33 * 0.26179939508438110352f));
        v_29 = (vec3<f32>((((v_43 * v_43) * (v_44 * v_44)) * v_42), 0.0f, 0.0f) * v_34);
      }
    }
    let v_45 = v_29.x;
    var v_46 : vec3<f32>;
    switch(0u) {
      default: {
        if ((WaterVsUniforms.waveFlags.w != 0i)) {
          let v_47 = textureDimensions(objectWakeData, 0i);
          let v_48 = vec2<f32>(f32(v_47.x), f32(v_47.y));
          let v_49 = WaterVsUniforms.waveFlags.z;
          var v_50 : vec3<f32>;
          {
            var v_51 : vec3<f32>;
            v_51 = vec3<f32>();
            var v_52 : i32;
            v_52 = 0i;
            loop {
              var v_53 : vec3<f32>;
              let v_54 = v_52;
              let v_55 = v_51;
              if ((v_54 < 256i)) {
                if ((v_54 >= v_49)) {
                  v_50 = v_55;
                  break;
                }
                let v_56 = f32(v_54);
                let v_57 = textureSampleLevel(objectWakeData, objectWakeSmp, ((vec2<f32>(v_56, 0.0f) + vec2<f32>(0.5f)) / v_48), 0.0f);
                let v_58 = textureSampleLevel(objectWakeData, objectWakeSmp, ((vec2<f32>(v_56, 1.0f) + vec2<f32>(0.5f)) / v_48), 0.0f);
                var v_59 : bool;
                if ((v_54 >= WaterVsUniforms.objectFlags.x)) {
                  v_59 = (WaterVsUniforms.objectLives.y > 0.0f);
                } else {
                  v_59 = false;
                }
                var v_60 : f32;
                if (v_59) {
                  v_60 = WaterVsUniforms.objectLives.y;
                } else {
                  v_60 = WaterVsUniforms.objectLives.x;
                }
                let v_61 = v_60;
                var v_62 : vec3<f32>;
                switch(0u) {
                  default: {
                    let v_63 = (v_27 - v_57.xy);
                    let v_64 = dot(v_63, v_57.zw);
                    let v_65 = v_58.x;
                    if ((abs(v_64) >= v_65)) {
                      v_62 = vec3<f32>();
                      break;
                    }
                    let v_66 = dot(v_63, vec2<f32>(-(v_57.w), v_57.z));
                    let v_67 = v_58.y;
                    let v_68 = v_58.w;
                    let v_69 = (v_67 - (v_64 * v_68));
                    let v_70 = ((sqrt(((v_66 * v_66) + 0.25f)) - 0.89999997615814208984f) - (2.40000009536743164062f * v_69));
                    var v_71 : bool;
                    if (!((v_70 <= -7.0f))) {
                      v_71 = (v_70 >= 2.0f);
                    } else {
                      v_71 = true;
                    }
                    if (v_71) {
                      v_62 = vec3<f32>();
                      break;
                    }
                    let v_72 = (0.25f + (0.25f * step(0.0f, v_70)));
                    let v_73 = max(0.0f, (1.0f - (((v_70 * v_70) * v_72) * v_72)));
                    let v_74 = (v_70 + 4.5f);
                    let v_75 = max(0.0f, (1.0f - ((v_74 * v_74) * 0.15999999642372131348f)));
                    let v_76 = clamp((v_69 * 1.53846156597137451172f), 0.0f, 1.0f);
                    let v_77 = clamp(((v_69 - ((0.75f * v_61) - (v_65 * v_68))) / (0.25f * v_61)), 0.0f, 1.0f);
                    let v_78 = ((smoothstep(0.0f, 0.30000001192092895508f, v_67) * ((v_76 * v_76) * (3.0f - (2.0f * v_76)))) * (1.0f - ((v_77 * v_77) * (3.0f - (2.0f * v_77)))));
                    let v_79 = cos((1.57079637050628662109f * (v_64 / v_65)));
                    v_62 = (vec3<f32>(((v_78 * (v_79 * v_79)) * (((v_73 * v_73) * v_73) - (((0.28000000119209289551f * v_75) * v_75) * v_75))), 0.0f, 0.0f) * v_58.z);
                  }
                }
                v_53 = (v_55 + v_62);
                continue;
              } else {
                v_50 = v_55;
                break;
              }

              continuing {
                v_51 = v_53;
                v_52 = (v_54 + 1i);
              }
            }
          }
          v_46 = v_50;
          break;
        }
        let v_80 = min(WaterVsUniforms.waveFlags.z, 64i);
        var v_81 : f32;
        var v_82 : f32;
        {
          var v_83 : f32;
          v_83 = 0.0f;
          var v_84 : f32;
          v_84 = 0.0f;
          var v_85 : i32;
          v_85 = 0i;
          loop {
            var v_86 : f32;
            var v_87 : f32;
            let v_88 = v_85;
            let v_89 = v_84;
            let v_90 = v_83;
            if ((v_88 < v_80)) {
              let v_91 = WaterVsLegacyWakes.playerWakeOrigins[v_88];
              let v_92 = WaterVsLegacyWakes.playerWakeParameters[v_88];
              let v_93 = (v_27 - v_91.xy);
              let v_94 = dot(v_93, v_91.zw);
              let v_95 = v_92.x;
              if ((abs(v_94) >= v_95)) {
                v_86 = v_90;
                v_87 = v_89;
                continue;
              }
              let v_96 = (v_92.y - (v_94 * v_92.w));
              var v_97 : bool;
              if (!((v_96 <= 0.40000000596046447754f))) {
                v_97 = (v_96 >= 20.0f);
              } else {
                v_97 = true;
              }
              if (v_97) {
                v_86 = v_90;
                v_87 = v_89;
                continue;
              }
              let v_98 = dot(v_93, vec2<f32>(-(v_91.w), v_91.z));
              let v_99 = ((sqrt(((v_98 * v_98) + 0.25f)) - 0.89999997615814208984f) - (1.60000002384185791016f * v_96));
              if ((abs(v_99) >= 4.5f)) {
                v_86 = v_90;
                v_87 = v_89;
                continue;
              }
              let v_100 = (1.0f - ((v_94 * v_94) / (v_95 * v_95)));
              let v_101 = (1.0f - ((v_99 * v_99) * 0.04938271641731262207f));
              let v_102 = (((v_100 * v_100) * v_100) * ((v_101 * v_101) * v_101));
              let v_103 = clamp((v_96 - 0.40000000596046447754f), 0.0f, 1.0f);
              let v_104 = clamp(((v_96 - 14.0f) * 0.16666667163372039795f), 0.0f, 1.0f);
              v_86 = (v_90 + (v_102 * ((v_92.z * (((v_103 * v_103) * (3.0f - (2.0f * v_103))) * (1.0f - ((v_104 * v_104) * (3.0f - (2.0f * v_104)))))) * sin((1.04719758033752441406f * (v_99 - (1.39999997615814208984f * v_96)))))));
              v_87 = (v_89 + v_102);
              continue;
            } else {
              v_81 = v_89;
              v_82 = v_90;
              break;
            }

            continuing {
              let v_105 = v_87;
              v_83 = v_86;
              v_84 = v_105;
              v_85 = (v_88 + 1i);
            }
          }
        }
        let v_106 = v_82;
        let v_107 = v_81;
        let v_108 = sqrt((1.0f + (v_107 * v_107)));
        v_46 = (vec3<f32>(v_106, 0.0f, 0.0f) / vec3<f32>(v_108, v_108, v_108));
      }
    }
    let v_109 = (v_45 + v_46.x);
    var v_110 : vec4<f32>;
    switch(0u) {
      default: {
        let v_111 = WaterVsUniforms.vesselShape.x;
        var v_112 : bool;
        if (!((v_111 < 0.0f))) {
          v_112 = (WaterVsUniforms.vesselMotion.y <= 0.0f);
        } else {
          v_112 = true;
        }
        if (v_112) {
          v_110 = vec4<f32>();
          break;
        }
        let v_113 = WaterVsUniforms.vesselOrigin;
        let v_114 = (v_27 - v_113.xy);
        let v_115 = vec2<f32>(-(WaterVsUniforms.vesselOrigin.w), WaterVsUniforms.vesselOrigin.z);
        let v_116 = (dot(v_114, v_113.zw) / WaterVsUniforms.vesselMotion.x);
        let v_117 = (v_111 - v_116);
        var v_118 : bool;
        if (!((v_116 <= 0.0f))) {
          v_118 = (v_116 >= WaterVsUniforms.vesselMotion.z);
        } else {
          v_118 = true;
        }
        var v_119 : bool;
        if (!(v_118)) {
          v_119 = (v_117 <= 0.0f);
        } else {
          v_119 = true;
        }
        var v_120 : bool;
        if (!(v_119)) {
          v_120 = (v_117 >= WaterVsUniforms.vesselMotion.w);
        } else {
          v_120 = true;
        }
        if (v_120) {
          v_110 = vec4<f32>();
          break;
        }
        let v_121 = dot(v_114, v_115);
        let v_122 = (sqrt(((v_121 * v_121) + 4.0f)) - (WaterVsUniforms.vesselShape.z * v_117));
        let v_123 = abs(v_122);
        let v_124 = WaterVsUniforms.vesselShape.w;
        if ((v_123 >= v_124)) {
          v_110 = vec4<f32>();
          break;
        }
        let v_125 = (1.0f - ((v_122 * v_122) / (v_124 * v_124)));
        let v_126 = (((cos(((6.28318548202514648438f / WaterVsUniforms.vesselShape.y) * v_122)) * v_125) * v_125) * v_125);
        let v_127 = sin(((3.14159274101257324219f * v_116) / WaterVsUniforms.vesselMotion.z));
        let v_128 = sin(((3.14159274101257324219f * v_117) / WaterVsUniforms.vesselMotion.w));
        v_110 = (vec4<f32>((((v_127 * v_127) * (v_128 * v_128)) * v_126), 0.0f, 0.0f, 0.0f) * WaterVsUniforms.vesselMotion.y);
      }
    }
    let v_129 = (v_109 + v_110.x);
    var v_130 : vec4<f32>;
    switch(0u) {
      default: {
        let v_131 = WaterVsUniforms.stormArea.z;
        var v_132 : bool;
        if (!((v_131 <= 0.0f))) {
          v_132 = (WaterVsUniforms.stormArea.w <= 0.0f);
        } else {
          v_132 = true;
        }
        if (v_132) {
          v_130 = vec4<f32>();
          break;
        }
        let v_133 = (v_27 - WaterVsUniforms.stormArea.xy);
        let v_134 = (dot(v_133, v_133) / (v_131 * v_131));
        if ((v_134 >= 1.0f)) {
          v_130 = vec4<f32>();
          break;
        }
        let v_135 = (1.0f - v_134);
        v_9 = array<vec2<f32>, 4u>(vec2<f32>(-0.27000001072883605957f, -0.31999999284744262695f), vec2<f32>(-0.37999999523162841797f, -0.25999999046325683594f), vec2<f32>(-0.15999999642372131348f, -0.30000001192092895508f), vec2<f32>(-0.46999999880790710449f, -0.18000000715255737305f));
        v_10 = array<f32, 4u>(0.80000001192092895508f, 0.40000000596046447754f, 0.21999999880790710449f, 0.11999999731779098511f);
        v_11 = array<f32, 4u>(0.0f, 1.10000002384185791016f, 2.70000004768371582031f, 4.19999980926513671875f);
        let v_136 = (dot(v_133, vec2<f32>(-0.01300000026822090149f, 0.01700000092387199402f)) - WaterVsUniforms.stormMotion.z);
        var v_137 : vec4<f32>;
        {
          var v_138 : vec4<f32>;
          v_138 = vec4<f32>();
          var v_139 : i32;
          v_139 = 0i;
          loop {
            let v_140 = v_139;
            let v_141 = v_138;
            if ((v_140 < 4i)) {
              continue;
            } else {
              v_137 = v_141;
              break;
            }

            continuing {
              let v_142 = &(v_11[v_140]);
              let v_143 = (v_136 + (*(v_142) * 0.73000001907348632812f));
              let v_144 = (((dot(v_133, v_9[v_140]) + (0.85000002384185791016f * sin(v_143))) + *(v_142)) - WaterVsUniforms.stormPhase[v_140]);
              v_138 = (v_141 + vec4<f32>((((v_135 * v_135) * v_135) * ((WaterVsUniforms.stormArea.w * v_10[v_140]) * (sin(v_144) + (0.11999999731779098511f * sin(((2.0f * v_144) + 0.40000000596046447754f)))))), 0.0f, 0.0f, 0.0f));
              v_139 = (v_140 + 1i);
            }
          }
        }
        v_130 = v_137;
      }
    }
    let v_145 = (v_129 + v_130.x);
    var v_146 : vec4<f32>;
    {
      var v_147 : vec4<f32>;
      v_147 = vec4<f32>();
      var v_148 : i32;
      v_148 = 0i;
      loop {
        var v_149 : vec4<f32>;
        let v_150 = v_148;
        let v_151 = v_147;
        if ((v_150 < 4i)) {
          let v_152 = WaterVsUniforms.radialOrigin[v_150];
          let v_153 = v_152.w;
          if ((v_153 <= 0.0f)) {
            v_149 = v_151;
            continue;
          }
          let v_154 = v_152.z;
          let v_155 = (length((v_27 - v_152.xy)) - v_154);
          if ((abs((v_155 * 0.5f)) >= 1.0f)) {
            v_149 = v_151;
            continue;
          }
          let v_156 = (1.0f - (0.25f * (v_155 * v_155)));
          let v_157 = (1.0f - (v_154 / WaterVsUniforms.radialMotion[v_150].y));
          v_149 = (v_151 + vec4<f32>(((((v_153 * v_157) * v_157) * v_156) * v_156), 0.0f, 0.0f, 0.0f));
          continue;
        } else {
          v_146 = v_151;
          break;
        }

        continuing {
          v_147 = v_149;
          v_148 = (v_150 + 1i);
        }
      }
    }
    let v_158 = (v_26.y + (v_145 + v_146.x));
    var v_159 : vec3<f32> = v_26;
    v_159.y = v_158;
    let v_160 = v_159;
    var v_161 : vec3<f32>;
    if ((v_13 == 2i)) {
      var v_162 : vec3<f32> = v_160;
      v_162.y = (v_158 * (1.0f - smoothstep(WaterVsUniforms.wavePatch.z, WaterVsUniforms.wavePatch.w, length((v_160.xz - WaterVsUniforms.wavePatch.xy)))));
      v_161 = v_162;
    } else {
      v_161 = v_160;
    }
    v_16 = v_161;
  } else {
    v_16 = v_5;
  }
  let v_163 = v_16;
  let v_164 = (vec4<f32>(v_163.x, v_163.y, v_163.z, 1.0f) * transpose(WaterVsUniforms.matModel));
  let v_165 = (v_164 * transpose(WaterVsUniforms.viewProjection));
  var v_166 : bool;
  if (v_14) {
    v_166 = (v_13 != 0i);
  } else {
    v_166 = false;
  }
  let v_167 = v_166;
  let v_168 = select(v_8, vec4<f32>(0.17647059261798858643f, 0.30980393290519714355f, 0.40784314274787902832f, 1.0f), vec4<bool>(v_167, v_167, v_167, v_167));
  var v_169 : vec3<f32>;
  if (v_14) {
    v_169 = vec3<f32>(0.0f, 1.0f, 0.0f);
  } else {
    let v_170 = ((vec4<f32>(v_6.x, v_6.y, v_6.z, 0.0f) * transpose(WaterVsUniforms.matNormal))).xyz;
    let v_171 = length(v_170);
    var v_172 : vec3<f32>;
    if ((v_171 > 0.00000099999999747524f)) {
      v_172 = (v_170 / vec3<f32>(v_171, v_171, v_171));
    } else {
      v_172 = vec3<f32>(0.0f, 1.0f, 0.0f);
    }
    v_169 = v_172;
  }
  let v_173 = v_169;
  v = v_165;
  v_1 = v_7;
  v_2 = v_168;
  v_3 = v_164.xyz;
  v_4 = v_173;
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
fn main(@location(0u) v_174 : vec3<f32>, @location(1u) v_175 : vec4<f32>, @location(2u) v_176 : vec2<f32>, @location(3u) v_177 : vec4<f32>) -> tint_symbol_1 {
  main_inner(v_174, v_175, v_176, v_177);
  return tint_symbol_1(v, v_1, v_2, v_3, v_4);
}
