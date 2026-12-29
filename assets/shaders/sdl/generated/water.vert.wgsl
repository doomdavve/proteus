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
  coastRect : vec4<f32>,
  coastNodes : array<vec4<u32>, 288u>,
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
      let v_18 = v_5.xz;
      let v_19 = normalize(WaterVsUniforms.waveParameters[0i].xy);
      let v_20 = WaterVsUniforms.coastRect.z;
      var v_21 : vec2<f32>;
      var v_22 : vec2<f32>;
      if ((v_20 > 0.0f)) {
        let v_23 = clamp(((v_18 - WaterVsUniforms.coastRect.xy) * v_20), vec2<f32>(), vec2<f32>(46.99900054931640625f));
        let v_24 = vec2<u32>(v_23);
        let v_25 = fract(v_23);
        let v_26 = ((v_24.y * 48u) + v_24.x);
        let v_27 = (WaterVsUniforms.coastNodes[(v_26 / 8u)][((v_26 / 2u) % 4u)] >> ((16u * (v_26 % 2u)) & 31u));
        let v_28 = (v_24 + vec2<u32>(1u, 0u));
        let v_29 = ((v_28.y * 48u) + v_28.x);
        let v_30 = (WaterVsUniforms.coastNodes[(v_29 / 8u)][((v_29 / 2u) % 4u)] >> ((16u * (v_29 % 2u)) & 31u));
        let v_31 = (v_24 + vec2<u32>(0u, 1u));
        let v_32 = ((v_31.y * 48u) + v_31.x);
        let v_33 = (WaterVsUniforms.coastNodes[(v_32 / 8u)][((v_32 / 2u) % 4u)] >> ((16u * (v_32 % 2u)) & 31u));
        let v_34 = (v_24 + vec2<u32>(1u));
        let v_35 = ((v_34.y * 48u) + v_34.x);
        let v_36 = (WaterVsUniforms.coastNodes[(v_35 / 8u)][((v_35 / 2u) % 4u)] >> ((16u * (v_35 % 2u)) & 31u));
        let v_37 = v_25.x;
        let v_38 = vec2<f32>(v_37, v_37);
        let v_39 = v_25.y;
        let v_40 = mix(mix((vec2<f32>(f32((v_27 & 255u)), f32(((v_27 >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f)), (vec2<f32>(f32((v_30 & 255u)), f32(((v_30 >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f)), v_38), mix((vec2<f32>(f32((v_33 & 255u)), f32(((v_33 >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f)), (vec2<f32>(f32((v_36 & 255u)), f32(((v_36 >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f)), v_38), vec2<f32>(v_39, v_39));
        v_21 = v_40;
        v_22 = (v_18 + (v_19 * v_40.y));
      } else {
        v_21 = vec2<f32>(1.0f, 0.0f);
        v_22 = v_18;
      }
      let v_41 = v_22;
      let v_42 = v_21;
      var v_43 : vec3<f32>;
      {
        var v_44 : vec3<f32>;
        v_44 = vec3<f32>();
        var v_45 : i32;
        v_45 = 0i;
        loop {
          let v_46 = v_45;
          let v_47 = v_44;
          if ((v_46 < 10i)) {
            continue;
          } else {
            v_43 = v_47;
            break;
          }

          continuing {
            let v_48 = WaterVsUniforms.waveParameters[v_46];
            let v_49 = v_48.xy;
            let v_50 = sin((dot(v_49, v_41) - v_48.w));
            let v_51 = v_48.z;
            v_44 = (v_47 + vec3<f32>((v_51 * (v_50 + ((length(v_49) * v_51) * ((v_50 * v_50) - 0.5f)))), 0.0f, 0.0f));
            v_45 = (v_46 + 1i);
          }
        }
      }
      var v_52 : vec3<f32> = v_5;
      v_52.y = (v_43.x * v_42.x);
      v_17 = v_52;
    } else {
      var v_53 : vec3<f32> = v_5;
      v_53.y = 0.0f;
      let v_54 = v_53;
      var v_55 : vec3<f32>;
      {
        var v_56 : vec3<f32>;
        v_56 = v_54;
        var v_57 : i32;
        v_57 = 0i;
        loop {
          let v_58 = v_57;
          let v_59 = v_56;
          if ((v_58 < 3i)) {
            continue;
          } else {
            v_55 = v_59;
            break;
          }

          continuing {
            let v_60 = WaterVsUniforms.waveParameters[v_58];
            var v_61 : vec3<f32> = v_59;
            v_61.y = (v_59.y + (v_60.z * sin((dot(v_60.xy, v_59.xz) - v_60.w))));
            v_56 = v_61;
            v_57 = (v_58 + 1i);
          }
        }
      }
      v_17 = v_55;
    }
    let v_62 = v_17;
    let v_63 = v_62.xz;
    let v_64 = WaterVsUniforms.wakeParams.y;
    var v_65 : vec3<f32>;
    switch(0u) {
      default: {
        let v_66 = (v_63 - WaterVsUniforms.wakeParams.zw);
        let v_67 = (24.0f - v_66.x);
        let v_68 = (v_67 * 0.25f);
        let v_69 = (v_64 - v_68);
        let v_70 = WaterVsUniforms.wakeParams.x;
        var v_71 : bool;
        if (!((v_70 == 0.0f))) {
          v_71 = (v_68 <= 0.0f);
        } else {
          v_71 = true;
        }
        var v_72 : bool;
        if (!(v_71)) {
          v_72 = (v_68 >= 12.0f);
        } else {
          v_72 = true;
        }
        var v_73 : bool;
        if (!(v_72)) {
          v_73 = (v_69 <= 0.0f);
        } else {
          v_73 = true;
        }
        var v_74 : bool;
        if (!(v_73)) {
          v_74 = (v_69 >= 12.0f);
        } else {
          v_74 = true;
        }
        if (v_74) {
          v_65 = vec3<f32>();
          break;
        }
        let v_75 = (v_66.y + 8.0f);
        let v_76 = (sqrt(((v_75 * v_75) + 0.25f)) - (2.40000009536743164062f * v_69));
        if ((abs(v_76) >= 5.0f)) {
          v_65 = vec3<f32>();
          break;
        }
        let v_77 = (1.0f - ((v_76 * v_76) * 0.03999999910593032837f));
        let v_78 = (((sin((1.04719758033752441406f * v_76)) * v_77) * v_77) * v_77);
        let v_79 = sin((v_67 * 0.06544984877109527588f));
        let v_80 = sin((v_69 * 0.26179939508438110352f));
        v_65 = (vec3<f32>((((v_79 * v_79) * (v_80 * v_80)) * v_78), 0.0f, 0.0f) * v_70);
      }
    }
    let v_81 = v_65.x;
    var v_82 : vec3<f32>;
    switch(0u) {
      default: {
        if ((WaterVsUniforms.waveFlags.w != 0i)) {
          let v_83 = textureDimensions(objectWakeData, 0i);
          let v_84 = vec2<f32>(f32(v_83.x), f32(v_83.y));
          let v_85 = WaterVsUniforms.waveFlags.z;
          var v_86 : vec3<f32>;
          {
            var v_87 : vec3<f32>;
            v_87 = vec3<f32>();
            var v_88 : i32;
            v_88 = 0i;
            loop {
              var v_89 : vec3<f32>;
              let v_90 = v_88;
              let v_91 = v_87;
              if ((v_90 < 256i)) {
                if ((v_90 >= v_85)) {
                  v_86 = v_91;
                  break;
                }
                let v_92 = f32(v_90);
                let v_93 = textureSampleLevel(objectWakeData, objectWakeSmp, ((vec2<f32>(v_92, 0.0f) + vec2<f32>(0.5f)) / v_84), 0.0f);
                let v_94 = textureSampleLevel(objectWakeData, objectWakeSmp, ((vec2<f32>(v_92, 1.0f) + vec2<f32>(0.5f)) / v_84), 0.0f);
                var v_95 : bool;
                if ((v_90 >= WaterVsUniforms.objectFlags.x)) {
                  v_95 = (WaterVsUniforms.objectLives.y > 0.0f);
                } else {
                  v_95 = false;
                }
                var v_96 : f32;
                if (v_95) {
                  v_96 = WaterVsUniforms.objectLives.y;
                } else {
                  v_96 = WaterVsUniforms.objectLives.x;
                }
                let v_97 = v_96;
                var v_98 : vec3<f32>;
                switch(0u) {
                  default: {
                    let v_99 = (v_63 - v_93.xy);
                    let v_100 = dot(v_99, v_93.zw);
                    let v_101 = v_94.x;
                    if ((abs(v_100) >= v_101)) {
                      v_98 = vec3<f32>();
                      break;
                    }
                    let v_102 = dot(v_99, vec2<f32>(-(v_93.w), v_93.z));
                    let v_103 = v_94.y;
                    let v_104 = v_94.w;
                    let v_105 = (v_103 - (v_100 * v_104));
                    let v_106 = ((sqrt(((v_102 * v_102) + 0.25f)) - 0.89999997615814208984f) - (2.40000009536743164062f * v_105));
                    var v_107 : bool;
                    if (!((v_106 <= -7.0f))) {
                      v_107 = (v_106 >= 2.0f);
                    } else {
                      v_107 = true;
                    }
                    if (v_107) {
                      v_98 = vec3<f32>();
                      break;
                    }
                    let v_108 = (0.25f + (0.25f * step(0.0f, v_106)));
                    let v_109 = max(0.0f, (1.0f - (((v_106 * v_106) * v_108) * v_108)));
                    let v_110 = (v_106 + 4.5f);
                    let v_111 = max(0.0f, (1.0f - ((v_110 * v_110) * 0.15999999642372131348f)));
                    let v_112 = clamp((v_105 * 1.53846156597137451172f), 0.0f, 1.0f);
                    let v_113 = clamp(((v_105 - ((0.75f * v_97) - (v_101 * v_104))) / (0.25f * v_97)), 0.0f, 1.0f);
                    let v_114 = ((smoothstep(0.0f, 0.30000001192092895508f, v_103) * ((v_112 * v_112) * (3.0f - (2.0f * v_112)))) * (1.0f - ((v_113 * v_113) * (3.0f - (2.0f * v_113)))));
                    let v_115 = cos((1.57079637050628662109f * (v_100 / v_101)));
                    v_98 = (vec3<f32>(((v_114 * (v_115 * v_115)) * (((v_109 * v_109) * v_109) - (((0.28000000119209289551f * v_111) * v_111) * v_111))), 0.0f, 0.0f) * v_94.z);
                  }
                }
                v_89 = (v_91 + v_98);
                continue;
              } else {
                v_86 = v_91;
                break;
              }

              continuing {
                v_87 = v_89;
                v_88 = (v_90 + 1i);
              }
            }
          }
          v_82 = v_86;
          break;
        }
        let v_116 = min(WaterVsUniforms.waveFlags.z, 64i);
        var v_117 : f32;
        var v_118 : f32;
        {
          var v_119 : f32;
          v_119 = 0.0f;
          var v_120 : f32;
          v_120 = 0.0f;
          var v_121 : i32;
          v_121 = 0i;
          loop {
            var v_122 : f32;
            var v_123 : f32;
            let v_124 = v_121;
            let v_125 = v_120;
            let v_126 = v_119;
            if ((v_124 < v_116)) {
              let v_127 = WaterVsLegacyWakes.playerWakeOrigins[v_124];
              let v_128 = WaterVsLegacyWakes.playerWakeParameters[v_124];
              let v_129 = (v_63 - v_127.xy);
              let v_130 = dot(v_129, v_127.zw);
              let v_131 = v_128.x;
              if ((abs(v_130) >= v_131)) {
                v_122 = v_126;
                v_123 = v_125;
                continue;
              }
              let v_132 = (v_128.y - (v_130 * v_128.w));
              var v_133 : bool;
              if (!((v_132 <= 0.40000000596046447754f))) {
                v_133 = (v_132 >= 20.0f);
              } else {
                v_133 = true;
              }
              if (v_133) {
                v_122 = v_126;
                v_123 = v_125;
                continue;
              }
              let v_134 = dot(v_129, vec2<f32>(-(v_127.w), v_127.z));
              let v_135 = ((sqrt(((v_134 * v_134) + 0.25f)) - 0.89999997615814208984f) - (1.60000002384185791016f * v_132));
              if ((abs(v_135) >= 4.5f)) {
                v_122 = v_126;
                v_123 = v_125;
                continue;
              }
              let v_136 = (1.0f - ((v_130 * v_130) / (v_131 * v_131)));
              let v_137 = (1.0f - ((v_135 * v_135) * 0.04938271641731262207f));
              let v_138 = (((v_136 * v_136) * v_136) * ((v_137 * v_137) * v_137));
              let v_139 = clamp((v_132 - 0.40000000596046447754f), 0.0f, 1.0f);
              let v_140 = clamp(((v_132 - 14.0f) * 0.16666667163372039795f), 0.0f, 1.0f);
              v_122 = (v_126 + (v_138 * ((v_128.z * (((v_139 * v_139) * (3.0f - (2.0f * v_139))) * (1.0f - ((v_140 * v_140) * (3.0f - (2.0f * v_140)))))) * sin((1.04719758033752441406f * (v_135 - (1.39999997615814208984f * v_132)))))));
              v_123 = (v_125 + v_138);
              continue;
            } else {
              v_117 = v_125;
              v_118 = v_126;
              break;
            }

            continuing {
              let v_141 = v_123;
              v_119 = v_122;
              v_120 = v_141;
              v_121 = (v_124 + 1i);
            }
          }
        }
        let v_142 = v_118;
        let v_143 = v_117;
        let v_144 = sqrt((1.0f + (v_143 * v_143)));
        v_82 = (vec3<f32>(v_142, 0.0f, 0.0f) / vec3<f32>(v_144, v_144, v_144));
      }
    }
    let v_145 = (v_81 + v_82.x);
    var v_146 : vec4<f32>;
    switch(0u) {
      default: {
        let v_147 = WaterVsUniforms.vesselShape.x;
        var v_148 : bool;
        if (!((v_147 < 0.0f))) {
          v_148 = (WaterVsUniforms.vesselMotion.y <= 0.0f);
        } else {
          v_148 = true;
        }
        if (v_148) {
          v_146 = vec4<f32>();
          break;
        }
        let v_149 = WaterVsUniforms.vesselOrigin;
        let v_150 = (v_63 - v_149.xy);
        let v_151 = vec2<f32>(-(WaterVsUniforms.vesselOrigin.w), WaterVsUniforms.vesselOrigin.z);
        let v_152 = (dot(v_150, v_149.zw) / WaterVsUniforms.vesselMotion.x);
        let v_153 = (v_147 - v_152);
        var v_154 : bool;
        if (!((v_152 <= 0.0f))) {
          v_154 = (v_152 >= WaterVsUniforms.vesselMotion.z);
        } else {
          v_154 = true;
        }
        var v_155 : bool;
        if (!(v_154)) {
          v_155 = (v_153 <= 0.0f);
        } else {
          v_155 = true;
        }
        var v_156 : bool;
        if (!(v_155)) {
          v_156 = (v_153 >= WaterVsUniforms.vesselMotion.w);
        } else {
          v_156 = true;
        }
        if (v_156) {
          v_146 = vec4<f32>();
          break;
        }
        let v_157 = dot(v_150, v_151);
        let v_158 = (sqrt(((v_157 * v_157) + 4.0f)) - (WaterVsUniforms.vesselShape.z * v_153));
        let v_159 = abs(v_158);
        let v_160 = WaterVsUniforms.vesselShape.w;
        if ((v_159 >= v_160)) {
          v_146 = vec4<f32>();
          break;
        }
        let v_161 = (1.0f - ((v_158 * v_158) / (v_160 * v_160)));
        let v_162 = (((cos(((6.28318548202514648438f / WaterVsUniforms.vesselShape.y) * v_158)) * v_161) * v_161) * v_161);
        let v_163 = sin(((3.14159274101257324219f * v_152) / WaterVsUniforms.vesselMotion.z));
        let v_164 = sin(((3.14159274101257324219f * v_153) / WaterVsUniforms.vesselMotion.w));
        v_146 = (vec4<f32>((((v_163 * v_163) * (v_164 * v_164)) * v_162), 0.0f, 0.0f, 0.0f) * WaterVsUniforms.vesselMotion.y);
      }
    }
    let v_165 = (v_145 + v_146.x);
    var v_166 : vec4<f32>;
    switch(0u) {
      default: {
        let v_167 = WaterVsUniforms.stormArea.z;
        var v_168 : bool;
        if (!((v_167 <= 0.0f))) {
          v_168 = (WaterVsUniforms.stormArea.w <= 0.0f);
        } else {
          v_168 = true;
        }
        if (v_168) {
          v_166 = vec4<f32>();
          break;
        }
        let v_169 = (v_63 - WaterVsUniforms.stormArea.xy);
        let v_170 = (dot(v_169, v_169) / (v_167 * v_167));
        if ((v_170 >= 1.0f)) {
          v_166 = vec4<f32>();
          break;
        }
        let v_171 = (1.0f - v_170);
        v_9 = array<vec2<f32>, 4u>(vec2<f32>(-0.27000001072883605957f, -0.31999999284744262695f), vec2<f32>(-0.37999999523162841797f, -0.25999999046325683594f), vec2<f32>(-0.15999999642372131348f, -0.30000001192092895508f), vec2<f32>(-0.46999999880790710449f, -0.18000000715255737305f));
        v_10 = array<f32, 4u>(0.80000001192092895508f, 0.40000000596046447754f, 0.21999999880790710449f, 0.11999999731779098511f);
        v_11 = array<f32, 4u>(0.0f, 1.10000002384185791016f, 2.70000004768371582031f, 4.19999980926513671875f);
        let v_172 = (dot(v_169, vec2<f32>(-0.01300000026822090149f, 0.01700000092387199402f)) - WaterVsUniforms.stormMotion.z);
        var v_173 : vec4<f32>;
        {
          var v_174 : vec4<f32>;
          v_174 = vec4<f32>();
          var v_175 : i32;
          v_175 = 0i;
          loop {
            let v_176 = v_175;
            let v_177 = v_174;
            if ((v_176 < 4i)) {
              continue;
            } else {
              v_173 = v_177;
              break;
            }

            continuing {
              let v_178 = &(v_11[v_176]);
              let v_179 = (v_172 + (*(v_178) * 0.73000001907348632812f));
              let v_180 = (((dot(v_169, v_9[v_176]) + (0.85000002384185791016f * sin(v_179))) + *(v_178)) - WaterVsUniforms.stormPhase[v_176]);
              v_174 = (v_177 + vec4<f32>((((v_171 * v_171) * v_171) * ((WaterVsUniforms.stormArea.w * v_10[v_176]) * (sin(v_180) + (0.11999999731779098511f * sin(((2.0f * v_180) + 0.40000000596046447754f)))))), 0.0f, 0.0f, 0.0f));
              v_175 = (v_176 + 1i);
            }
          }
        }
        v_166 = v_173;
      }
    }
    let v_181 = (v_165 + v_166.x);
    var v_182 : vec4<f32>;
    {
      var v_183 : vec4<f32>;
      v_183 = vec4<f32>();
      var v_184 : i32;
      v_184 = 0i;
      loop {
        var v_185 : vec4<f32>;
        let v_186 = v_184;
        let v_187 = v_183;
        if ((v_186 < 4i)) {
          let v_188 = WaterVsUniforms.radialOrigin[v_186];
          let v_189 = v_188.w;
          if ((v_189 <= 0.0f)) {
            v_185 = v_187;
            continue;
          }
          let v_190 = v_188.z;
          let v_191 = (length((v_63 - v_188.xy)) - v_190);
          if ((abs((v_191 * 0.5f)) >= 1.0f)) {
            v_185 = v_187;
            continue;
          }
          let v_192 = (1.0f - (0.25f * (v_191 * v_191)));
          let v_193 = (1.0f - (v_190 / WaterVsUniforms.radialMotion[v_186].y));
          v_185 = (v_187 + vec4<f32>(((((v_189 * v_193) * v_193) * v_192) * v_192), 0.0f, 0.0f, 0.0f));
          continue;
        } else {
          v_182 = v_187;
          break;
        }

        continuing {
          v_183 = v_185;
          v_184 = (v_186 + 1i);
        }
      }
    }
    let v_194 = (v_62.y + (v_181 + v_182.x));
    var v_195 : vec3<f32> = v_62;
    v_195.y = v_194;
    let v_196 = v_195;
    var v_197 : vec3<f32>;
    if ((v_13 == 2i)) {
      var v_198 : vec3<f32> = v_196;
      v_198.y = (v_194 * (1.0f - smoothstep(WaterVsUniforms.wavePatch.z, WaterVsUniforms.wavePatch.w, length((v_196.xz - WaterVsUniforms.wavePatch.xy)))));
      v_197 = v_198;
    } else {
      v_197 = v_196;
    }
    v_16 = v_197;
  } else {
    v_16 = v_5;
  }
  let v_199 = v_16;
  let v_200 = (vec4<f32>(v_199.x, v_199.y, v_199.z, 1.0f) * transpose(WaterVsUniforms.matModel));
  let v_201 = (v_200 * transpose(WaterVsUniforms.viewProjection));
  var v_202 : bool;
  if (v_14) {
    v_202 = (v_13 != 0i);
  } else {
    v_202 = false;
  }
  let v_203 = v_202;
  let v_204 = select(v_8, vec4<f32>(0.17647059261798858643f, 0.30980393290519714355f, 0.40784314274787902832f, 1.0f), vec4<bool>(v_203, v_203, v_203, v_203));
  var v_205 : vec3<f32>;
  if (v_14) {
    v_205 = vec3<f32>(0.0f, 1.0f, 0.0f);
  } else {
    let v_206 = ((vec4<f32>(v_6.x, v_6.y, v_6.z, 0.0f) * transpose(WaterVsUniforms.matNormal))).xyz;
    let v_207 = length(v_206);
    var v_208 : vec3<f32>;
    if ((v_207 > 0.00000099999999747524f)) {
      v_208 = (v_206 / vec3<f32>(v_207, v_207, v_207));
    } else {
      v_208 = vec3<f32>(0.0f, 1.0f, 0.0f);
    }
    v_205 = v_208;
  }
  let v_209 = v_205;
  v = v_201;
  v_1 = v_7;
  v_2 = v_204;
  v_3 = v_200.xyz;
  v_4 = v_209;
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
fn main(@location(0u) v_210 : vec3<f32>, @location(1u) v_211 : vec4<f32>, @location(2u) v_212 : vec2<f32>, @location(3u) v_213 : vec4<f32>) -> tint_symbol_1 {
  main_inner(v_210, v_211, v_212, v_213);
  return tint_symbol_1(v, v_1, v_2, v_3, v_4);
}
