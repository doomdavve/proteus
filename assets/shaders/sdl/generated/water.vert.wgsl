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
      var v_18 : vec3<f32>;
      {
        var v_19 : vec3<f32>;
        v_19 = vec3<f32>();
        var v_20 : i32;
        v_20 = 0i;
        loop {
          let v_21 = v_20;
          let v_22 = v_19;
          if ((v_21 < 10i)) {
            continue;
          } else {
            v_18 = v_22;
            break;
          }

          continuing {
            let v_23 = WaterVsUniforms.waveParameters[v_21];
            let v_24 = v_23.xy;
            let v_25 = sin((dot(v_24, v_5.xz) - v_23.w));
            let v_26 = v_23.z;
            v_19 = (v_22 + vec3<f32>((v_26 * (v_25 + ((length(v_24) * v_26) * ((v_25 * v_25) - 0.5f)))), 0.0f, 0.0f));
            v_20 = (v_21 + 1i);
          }
        }
      }
      var v_27 : vec3<f32> = v_5;
      v_27.y = v_18.x;
      v_17 = v_27;
    } else {
      var v_28 : vec3<f32> = v_5;
      v_28.y = 0.0f;
      let v_29 = v_28;
      var v_30 : vec3<f32>;
      {
        var v_31 : vec3<f32>;
        v_31 = v_29;
        var v_32 : i32;
        v_32 = 0i;
        loop {
          let v_33 = v_32;
          let v_34 = v_31;
          if ((v_33 < 3i)) {
            continue;
          } else {
            v_30 = v_34;
            break;
          }

          continuing {
            let v_35 = WaterVsUniforms.waveParameters[v_33];
            var v_36 : vec3<f32> = v_34;
            v_36.y = (v_34.y + (v_35.z * sin((dot(v_35.xy, v_34.xz) - v_35.w))));
            v_31 = v_36;
            v_32 = (v_33 + 1i);
          }
        }
      }
      v_17 = v_30;
    }
    let v_37 = v_17;
    let v_38 = v_37.xz;
    let v_39 = WaterVsUniforms.wakeParams.y;
    var v_40 : vec3<f32>;
    switch(0u) {
      default: {
        let v_41 = (v_38 - WaterVsUniforms.wakeParams.zw);
        let v_42 = (24.0f - v_41.x);
        let v_43 = (v_42 * 0.25f);
        let v_44 = (v_39 - v_43);
        let v_45 = WaterVsUniforms.wakeParams.x;
        var v_46 : bool;
        if (!((v_45 == 0.0f))) {
          v_46 = (v_43 <= 0.0f);
        } else {
          v_46 = true;
        }
        var v_47 : bool;
        if (!(v_46)) {
          v_47 = (v_43 >= 12.0f);
        } else {
          v_47 = true;
        }
        var v_48 : bool;
        if (!(v_47)) {
          v_48 = (v_44 <= 0.0f);
        } else {
          v_48 = true;
        }
        var v_49 : bool;
        if (!(v_48)) {
          v_49 = (v_44 >= 12.0f);
        } else {
          v_49 = true;
        }
        if (v_49) {
          v_40 = vec3<f32>();
          break;
        }
        let v_50 = (v_41.y + 8.0f);
        let v_51 = (sqrt(((v_50 * v_50) + 0.25f)) - (2.40000009536743164062f * v_44));
        if ((abs(v_51) >= 5.0f)) {
          v_40 = vec3<f32>();
          break;
        }
        let v_52 = (1.0f - ((v_51 * v_51) * 0.03999999910593032837f));
        let v_53 = (((sin((1.04719758033752441406f * v_51)) * v_52) * v_52) * v_52);
        let v_54 = sin((v_42 * 0.06544984877109527588f));
        let v_55 = sin((v_44 * 0.26179939508438110352f));
        v_40 = (vec3<f32>((((v_54 * v_54) * (v_55 * v_55)) * v_53), 0.0f, 0.0f) * v_45);
      }
    }
    let v_56 = v_40.x;
    var v_57 : vec3<f32>;
    switch(0u) {
      default: {
        if ((WaterVsUniforms.waveFlags.w != 0i)) {
          let v_58 = textureDimensions(objectWakeData, 0i);
          let v_59 = vec2<f32>(f32(v_58.x), f32(v_58.y));
          let v_60 = WaterVsUniforms.waveFlags.z;
          var v_61 : vec3<f32>;
          {
            var v_62 : vec3<f32>;
            v_62 = vec3<f32>();
            var v_63 : i32;
            v_63 = 0i;
            loop {
              var v_64 : vec3<f32>;
              let v_65 = v_63;
              let v_66 = v_62;
              if ((v_65 < 256i)) {
                if ((v_65 >= v_60)) {
                  v_61 = v_66;
                  break;
                }
                let v_67 = f32(v_65);
                let v_68 = textureSampleLevel(objectWakeData, objectWakeSmp, ((vec2<f32>(v_67, 0.0f) + vec2<f32>(0.5f)) / v_59), 0.0f);
                let v_69 = textureSampleLevel(objectWakeData, objectWakeSmp, ((vec2<f32>(v_67, 1.0f) + vec2<f32>(0.5f)) / v_59), 0.0f);
                var v_70 : bool;
                if ((v_65 >= WaterVsUniforms.objectFlags.x)) {
                  v_70 = (WaterVsUniforms.objectLives.y > 0.0f);
                } else {
                  v_70 = false;
                }
                var v_71 : f32;
                if (v_70) {
                  v_71 = WaterVsUniforms.objectLives.y;
                } else {
                  v_71 = WaterVsUniforms.objectLives.x;
                }
                let v_72 = v_71;
                var v_73 : vec3<f32>;
                switch(0u) {
                  default: {
                    let v_74 = (v_38 - v_68.xy);
                    let v_75 = dot(v_74, v_68.zw);
                    let v_76 = v_69.x;
                    if ((abs(v_75) >= v_76)) {
                      v_73 = vec3<f32>();
                      break;
                    }
                    let v_77 = dot(v_74, vec2<f32>(-(v_68.w), v_68.z));
                    let v_78 = v_69.y;
                    let v_79 = v_69.w;
                    let v_80 = (v_78 - (v_75 * v_79));
                    let v_81 = ((sqrt(((v_77 * v_77) + 0.25f)) - 0.89999997615814208984f) - (2.40000009536743164062f * v_80));
                    var v_82 : bool;
                    if (!((v_81 <= -7.0f))) {
                      v_82 = (v_81 >= 2.0f);
                    } else {
                      v_82 = true;
                    }
                    if (v_82) {
                      v_73 = vec3<f32>();
                      break;
                    }
                    let v_83 = (0.25f + (0.25f * step(0.0f, v_81)));
                    let v_84 = max(0.0f, (1.0f - (((v_81 * v_81) * v_83) * v_83)));
                    let v_85 = (v_81 + 4.5f);
                    let v_86 = max(0.0f, (1.0f - ((v_85 * v_85) * 0.15999999642372131348f)));
                    let v_87 = clamp((v_80 * 1.53846156597137451172f), 0.0f, 1.0f);
                    let v_88 = clamp(((v_80 - ((0.75f * v_72) - (v_76 * v_79))) / (0.25f * v_72)), 0.0f, 1.0f);
                    let v_89 = ((smoothstep(0.0f, 0.30000001192092895508f, v_78) * ((v_87 * v_87) * (3.0f - (2.0f * v_87)))) * (1.0f - ((v_88 * v_88) * (3.0f - (2.0f * v_88)))));
                    let v_90 = cos((1.57079637050628662109f * (v_75 / v_76)));
                    v_73 = (vec3<f32>(((v_89 * (v_90 * v_90)) * (((v_84 * v_84) * v_84) - (((0.28000000119209289551f * v_86) * v_86) * v_86))), 0.0f, 0.0f) * v_69.z);
                  }
                }
                v_64 = (v_66 + v_73);
                continue;
              } else {
                v_61 = v_66;
                break;
              }

              continuing {
                v_62 = v_64;
                v_63 = (v_65 + 1i);
              }
            }
          }
          v_57 = v_61;
          break;
        }
        let v_91 = min(WaterVsUniforms.waveFlags.z, 64i);
        var v_92 : f32;
        var v_93 : f32;
        {
          var v_94 : f32;
          v_94 = 0.0f;
          var v_95 : f32;
          v_95 = 0.0f;
          var v_96 : i32;
          v_96 = 0i;
          loop {
            var v_97 : f32;
            var v_98 : f32;
            let v_99 = v_96;
            let v_100 = v_95;
            let v_101 = v_94;
            if ((v_99 < v_91)) {
              let v_102 = WaterVsLegacyWakes.playerWakeOrigins[v_99];
              let v_103 = WaterVsLegacyWakes.playerWakeParameters[v_99];
              let v_104 = (v_38 - v_102.xy);
              let v_105 = dot(v_104, v_102.zw);
              let v_106 = v_103.x;
              if ((abs(v_105) >= v_106)) {
                v_97 = v_101;
                v_98 = v_100;
                continue;
              }
              let v_107 = (v_103.y - (v_105 * v_103.w));
              var v_108 : bool;
              if (!((v_107 <= 0.40000000596046447754f))) {
                v_108 = (v_107 >= 20.0f);
              } else {
                v_108 = true;
              }
              if (v_108) {
                v_97 = v_101;
                v_98 = v_100;
                continue;
              }
              let v_109 = dot(v_104, vec2<f32>(-(v_102.w), v_102.z));
              let v_110 = ((sqrt(((v_109 * v_109) + 0.25f)) - 0.89999997615814208984f) - (1.60000002384185791016f * v_107));
              if ((abs(v_110) >= 4.5f)) {
                v_97 = v_101;
                v_98 = v_100;
                continue;
              }
              let v_111 = (1.0f - ((v_105 * v_105) / (v_106 * v_106)));
              let v_112 = (1.0f - ((v_110 * v_110) * 0.04938271641731262207f));
              let v_113 = (((v_111 * v_111) * v_111) * ((v_112 * v_112) * v_112));
              let v_114 = clamp((v_107 - 0.40000000596046447754f), 0.0f, 1.0f);
              let v_115 = clamp(((v_107 - 14.0f) * 0.16666667163372039795f), 0.0f, 1.0f);
              v_97 = (v_101 + (v_113 * ((v_103.z * (((v_114 * v_114) * (3.0f - (2.0f * v_114))) * (1.0f - ((v_115 * v_115) * (3.0f - (2.0f * v_115)))))) * sin((1.04719758033752441406f * (v_110 - (1.39999997615814208984f * v_107)))))));
              v_98 = (v_100 + v_113);
              continue;
            } else {
              v_92 = v_100;
              v_93 = v_101;
              break;
            }

            continuing {
              let v_116 = v_98;
              v_94 = v_97;
              v_95 = v_116;
              v_96 = (v_99 + 1i);
            }
          }
        }
        let v_117 = v_93;
        let v_118 = v_92;
        let v_119 = sqrt((1.0f + (v_118 * v_118)));
        v_57 = (vec3<f32>(v_117, 0.0f, 0.0f) / vec3<f32>(v_119, v_119, v_119));
      }
    }
    let v_120 = (v_56 + v_57.x);
    var v_121 : vec4<f32>;
    switch(0u) {
      default: {
        let v_122 = WaterVsUniforms.vesselShape.x;
        var v_123 : bool;
        if (!((v_122 < 0.0f))) {
          v_123 = (WaterVsUniforms.vesselMotion.y <= 0.0f);
        } else {
          v_123 = true;
        }
        if (v_123) {
          v_121 = vec4<f32>();
          break;
        }
        let v_124 = WaterVsUniforms.vesselOrigin;
        let v_125 = (v_38 - v_124.xy);
        let v_126 = vec2<f32>(-(WaterVsUniforms.vesselOrigin.w), WaterVsUniforms.vesselOrigin.z);
        let v_127 = (dot(v_125, v_124.zw) / WaterVsUniforms.vesselMotion.x);
        let v_128 = (v_122 - v_127);
        var v_129 : bool;
        if (!((v_127 <= 0.0f))) {
          v_129 = (v_127 >= WaterVsUniforms.vesselMotion.z);
        } else {
          v_129 = true;
        }
        var v_130 : bool;
        if (!(v_129)) {
          v_130 = (v_128 <= 0.0f);
        } else {
          v_130 = true;
        }
        var v_131 : bool;
        if (!(v_130)) {
          v_131 = (v_128 >= WaterVsUniforms.vesselMotion.w);
        } else {
          v_131 = true;
        }
        if (v_131) {
          v_121 = vec4<f32>();
          break;
        }
        let v_132 = dot(v_125, v_126);
        let v_133 = (sqrt(((v_132 * v_132) + 4.0f)) - (WaterVsUniforms.vesselShape.z * v_128));
        let v_134 = abs(v_133);
        let v_135 = WaterVsUniforms.vesselShape.w;
        if ((v_134 >= v_135)) {
          v_121 = vec4<f32>();
          break;
        }
        let v_136 = (1.0f - ((v_133 * v_133) / (v_135 * v_135)));
        let v_137 = (((cos(((6.28318548202514648438f / WaterVsUniforms.vesselShape.y) * v_133)) * v_136) * v_136) * v_136);
        let v_138 = sin(((3.14159274101257324219f * v_127) / WaterVsUniforms.vesselMotion.z));
        let v_139 = sin(((3.14159274101257324219f * v_128) / WaterVsUniforms.vesselMotion.w));
        v_121 = (vec4<f32>((((v_138 * v_138) * (v_139 * v_139)) * v_137), 0.0f, 0.0f, 0.0f) * WaterVsUniforms.vesselMotion.y);
      }
    }
    let v_140 = (v_120 + v_121.x);
    var v_141 : vec4<f32>;
    switch(0u) {
      default: {
        let v_142 = WaterVsUniforms.stormArea.z;
        var v_143 : bool;
        if (!((v_142 <= 0.0f))) {
          v_143 = (WaterVsUniforms.stormArea.w <= 0.0f);
        } else {
          v_143 = true;
        }
        if (v_143) {
          v_141 = vec4<f32>();
          break;
        }
        let v_144 = (v_38 - WaterVsUniforms.stormArea.xy);
        let v_145 = (dot(v_144, v_144) / (v_142 * v_142));
        if ((v_145 >= 1.0f)) {
          v_141 = vec4<f32>();
          break;
        }
        let v_146 = (1.0f - v_145);
        v_9 = array<vec2<f32>, 4u>(vec2<f32>(-0.27000001072883605957f, -0.31999999284744262695f), vec2<f32>(-0.37999999523162841797f, -0.25999999046325683594f), vec2<f32>(-0.15999999642372131348f, -0.30000001192092895508f), vec2<f32>(-0.46999999880790710449f, -0.18000000715255737305f));
        v_10 = array<f32, 4u>(0.80000001192092895508f, 0.40000000596046447754f, 0.21999999880790710449f, 0.11999999731779098511f);
        v_11 = array<f32, 4u>(0.0f, 1.10000002384185791016f, 2.70000004768371582031f, 4.19999980926513671875f);
        let v_147 = (dot(v_144, vec2<f32>(-0.01300000026822090149f, 0.01700000092387199402f)) - WaterVsUniforms.stormMotion.z);
        var v_148 : vec4<f32>;
        {
          var v_149 : vec4<f32>;
          v_149 = vec4<f32>();
          var v_150 : i32;
          v_150 = 0i;
          loop {
            let v_151 = v_150;
            let v_152 = v_149;
            if ((v_151 < 4i)) {
              continue;
            } else {
              v_148 = v_152;
              break;
            }

            continuing {
              let v_153 = &(v_11[v_151]);
              let v_154 = (v_147 + (*(v_153) * 0.73000001907348632812f));
              let v_155 = (((dot(v_144, v_9[v_151]) + (0.85000002384185791016f * sin(v_154))) + *(v_153)) - WaterVsUniforms.stormPhase[v_151]);
              v_149 = (v_152 + vec4<f32>((((v_146 * v_146) * v_146) * ((WaterVsUniforms.stormArea.w * v_10[v_151]) * (sin(v_155) + (0.11999999731779098511f * sin(((2.0f * v_155) + 0.40000000596046447754f)))))), 0.0f, 0.0f, 0.0f));
              v_150 = (v_151 + 1i);
            }
          }
        }
        v_141 = v_148;
      }
    }
    let v_156 = (v_140 + v_141.x);
    var v_157 : vec4<f32>;
    {
      var v_158 : vec4<f32>;
      v_158 = vec4<f32>();
      var v_159 : i32;
      v_159 = 0i;
      loop {
        var v_160 : vec4<f32>;
        let v_161 = v_159;
        let v_162 = v_158;
        if ((v_161 < 4i)) {
          let v_163 = WaterVsUniforms.radialOrigin[v_161];
          let v_164 = v_163.w;
          if ((v_164 <= 0.0f)) {
            v_160 = v_162;
            continue;
          }
          let v_165 = v_163.z;
          let v_166 = (length((v_38 - v_163.xy)) - v_165);
          if ((abs((v_166 * 0.5f)) >= 1.0f)) {
            v_160 = v_162;
            continue;
          }
          let v_167 = (1.0f - (0.25f * (v_166 * v_166)));
          let v_168 = (1.0f - (v_165 / WaterVsUniforms.radialMotion[v_161].y));
          v_160 = (v_162 + vec4<f32>(((((v_164 * v_168) * v_168) * v_167) * v_167), 0.0f, 0.0f, 0.0f));
          continue;
        } else {
          v_157 = v_162;
          break;
        }

        continuing {
          v_158 = v_160;
          v_159 = (v_161 + 1i);
        }
      }
    }
    let v_169 = (v_37.y + (v_156 + v_157.x));
    var v_170 : vec3<f32> = v_37;
    v_170.y = v_169;
    let v_171 = v_170;
    var v_172 : vec3<f32>;
    if ((v_13 == 2i)) {
      var v_173 : vec3<f32> = v_171;
      v_173.y = (v_169 * (1.0f - smoothstep(WaterVsUniforms.wavePatch.z, WaterVsUniforms.wavePatch.w, length((v_171.xz - WaterVsUniforms.wavePatch.xy)))));
      v_172 = v_173;
    } else {
      v_172 = v_171;
    }
    v_16 = v_172;
  } else {
    v_16 = v_5;
  }
  let v_174 = v_16;
  let v_175 = (vec4<f32>(v_174.x, v_174.y, v_174.z, 1.0f) * transpose(WaterVsUniforms.matModel));
  let v_176 = (v_175 * transpose(WaterVsUniforms.viewProjection));
  var v_177 : bool;
  if (v_14) {
    v_177 = (v_13 != 0i);
  } else {
    v_177 = false;
  }
  let v_178 = v_177;
  let v_179 = select(v_8, vec4<f32>(0.17647059261798858643f, 0.30980393290519714355f, 0.40784314274787902832f, 1.0f), vec4<bool>(v_178, v_178, v_178, v_178));
  var v_180 : vec3<f32>;
  if (v_14) {
    v_180 = vec3<f32>(0.0f, 1.0f, 0.0f);
  } else {
    let v_181 = ((vec4<f32>(v_6.x, v_6.y, v_6.z, 0.0f) * transpose(WaterVsUniforms.matNormal))).xyz;
    let v_182 = length(v_181);
    var v_183 : vec3<f32>;
    if ((v_182 > 0.00000099999999747524f)) {
      v_183 = (v_181 / vec3<f32>(v_182, v_182, v_182));
    } else {
      v_183 = vec3<f32>(0.0f, 1.0f, 0.0f);
    }
    v_180 = v_183;
  }
  let v_184 = v_180;
  v = v_176;
  v_1 = v_7;
  v_2 = v_179;
  v_3 = v_175.xyz;
  v_4 = v_184;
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
fn main(@location(0u) v_185 : vec3<f32>, @location(1u) v_186 : vec4<f32>, @location(2u) v_187 : vec2<f32>, @location(3u) v_188 : vec4<f32>) -> tint_symbol_1 {
  main_inner(v_185, v_186, v_187, v_188);
  return tint_symbol_1(v, v_1, v_2, v_3, v_4);
}
