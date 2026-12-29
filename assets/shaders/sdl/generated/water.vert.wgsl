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
      let v_19 = WaterVsUniforms.coastRect.z;
      var v_20 : vec2<f32>;
      if ((v_19 > 0.0f)) {
        let v_21 = clamp(((v_18 - WaterVsUniforms.coastRect.xy) * v_19), vec2<f32>(), vec2<f32>(46.99900054931640625f));
        let v_22 = vec2<u32>(v_21);
        let v_23 = fract(v_21);
        let v_24 = ((v_22.y * 48u) + v_22.x);
        let v_25 = (WaterVsUniforms.coastNodes[(v_24 / 8u)][((v_24 / 2u) % 4u)] >> ((16u * (v_24 % 2u)) & 31u));
        let v_26 = (v_22 + vec2<u32>(1u, 0u));
        let v_27 = ((v_26.y * 48u) + v_26.x);
        let v_28 = (WaterVsUniforms.coastNodes[(v_27 / 8u)][((v_27 / 2u) % 4u)] >> ((16u * (v_27 % 2u)) & 31u));
        let v_29 = (v_22 + vec2<u32>(0u, 1u));
        let v_30 = ((v_29.y * 48u) + v_29.x);
        let v_31 = (WaterVsUniforms.coastNodes[(v_30 / 8u)][((v_30 / 2u) % 4u)] >> ((16u * (v_30 % 2u)) & 31u));
        let v_32 = (v_22 + vec2<u32>(1u));
        let v_33 = ((v_32.y * 48u) + v_32.x);
        let v_34 = (WaterVsUniforms.coastNodes[(v_33 / 8u)][((v_33 / 2u) % 4u)] >> ((16u * (v_33 % 2u)) & 31u));
        let v_35 = v_23.x;
        let v_36 = vec2<f32>(v_35, v_35);
        let v_37 = v_23.y;
        v_20 = mix(mix((vec2<f32>(f32((v_25 & 255u)), f32(((v_25 >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f)), (vec2<f32>(f32((v_28 & 255u)), f32(((v_28 >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f)), v_36), mix((vec2<f32>(f32((v_31 & 255u)), f32(((v_31 >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f)), (vec2<f32>(f32((v_34 & 255u)), f32(((v_34 >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f)), v_36), vec2<f32>(v_37, v_37));
      } else {
        v_20 = vec2<f32>(1.0f, 0.0f);
      }
      let v_38 = v_20;
      let v_39 = (v_18 + (normalize(WaterVsUniforms.waveParameters[0i].xy) * v_38.y));
      var v_40 : vec3<f32>;
      {
        var v_41 : vec3<f32>;
        v_41 = vec3<f32>();
        var v_42 : i32;
        v_42 = 0i;
        loop {
          let v_43 = v_42;
          let v_44 = v_41;
          if ((v_43 < 10i)) {
            continue;
          } else {
            v_40 = v_44;
            break;
          }

          continuing {
            let v_45 = WaterVsUniforms.waveParameters[v_43];
            let v_46 = v_45.xy;
            let v_47 = sin((dot(v_46, v_39) - v_45.w));
            let v_48 = v_45.z;
            v_41 = (v_44 + vec3<f32>((v_48 * (v_47 + ((length(v_46) * v_48) * ((v_47 * v_47) - 0.5f)))), 0.0f, 0.0f));
            v_42 = (v_43 + 1i);
          }
        }
      }
      var v_49 : vec3<f32> = v_5;
      v_49.y = (v_40.x * v_38.x);
      v_17 = v_49;
    } else {
      var v_50 : vec3<f32> = v_5;
      v_50.y = 0.0f;
      let v_51 = v_50;
      var v_52 : vec3<f32>;
      {
        var v_53 : vec3<f32>;
        v_53 = v_51;
        var v_54 : i32;
        v_54 = 0i;
        loop {
          let v_55 = v_54;
          let v_56 = v_53;
          if ((v_55 < 3i)) {
            continue;
          } else {
            v_52 = v_56;
            break;
          }

          continuing {
            let v_57 = WaterVsUniforms.waveParameters[v_55];
            var v_58 : vec3<f32> = v_56;
            v_58.y = (v_56.y + (v_57.z * sin((dot(v_57.xy, v_56.xz) - v_57.w))));
            v_53 = v_58;
            v_54 = (v_55 + 1i);
          }
        }
      }
      v_17 = v_52;
    }
    let v_59 = v_17;
    let v_60 = v_59.xz;
    let v_61 = WaterVsUniforms.wakeParams.y;
    var v_62 : vec3<f32>;
    switch(0u) {
      default: {
        let v_63 = (v_60 - WaterVsUniforms.wakeParams.zw);
        let v_64 = (24.0f - v_63.x);
        let v_65 = (v_64 * 0.25f);
        let v_66 = (v_61 - v_65);
        let v_67 = WaterVsUniforms.wakeParams.x;
        var v_68 : bool;
        if (!((v_67 == 0.0f))) {
          v_68 = (v_65 <= 0.0f);
        } else {
          v_68 = true;
        }
        var v_69 : bool;
        if (!(v_68)) {
          v_69 = (v_65 >= 12.0f);
        } else {
          v_69 = true;
        }
        var v_70 : bool;
        if (!(v_69)) {
          v_70 = (v_66 <= 0.0f);
        } else {
          v_70 = true;
        }
        var v_71 : bool;
        if (!(v_70)) {
          v_71 = (v_66 >= 12.0f);
        } else {
          v_71 = true;
        }
        if (v_71) {
          v_62 = vec3<f32>();
          break;
        }
        let v_72 = (v_63.y + 8.0f);
        let v_73 = (sqrt(((v_72 * v_72) + 0.25f)) - (2.40000009536743164062f * v_66));
        if ((abs(v_73) >= 5.0f)) {
          v_62 = vec3<f32>();
          break;
        }
        let v_74 = (1.0f - ((v_73 * v_73) * 0.03999999910593032837f));
        let v_75 = (((sin((1.04719758033752441406f * v_73)) * v_74) * v_74) * v_74);
        let v_76 = sin((v_64 * 0.06544984877109527588f));
        let v_77 = sin((v_66 * 0.26179939508438110352f));
        v_62 = (vec3<f32>((((v_76 * v_76) * (v_77 * v_77)) * v_75), 0.0f, 0.0f) * v_67);
      }
    }
    let v_78 = v_62.x;
    var v_79 : vec3<f32>;
    switch(0u) {
      default: {
        if ((WaterVsUniforms.waveFlags.w != 0i)) {
          let v_80 = textureDimensions(objectWakeData, 0i);
          let v_81 = vec2<f32>(f32(v_80.x), f32(v_80.y));
          let v_82 = WaterVsUniforms.waveFlags.z;
          var v_83 : vec3<f32>;
          {
            var v_84 : vec3<f32>;
            v_84 = vec3<f32>();
            var v_85 : i32;
            v_85 = 0i;
            loop {
              var v_86 : vec3<f32>;
              let v_87 = v_85;
              let v_88 = v_84;
              if ((v_87 < 256i)) {
                if ((v_87 >= v_82)) {
                  v_83 = v_88;
                  break;
                }
                let v_89 = f32(v_87);
                let v_90 = textureSampleLevel(objectWakeData, objectWakeSmp, ((vec2<f32>(v_89, 0.0f) + vec2<f32>(0.5f)) / v_81), 0.0f);
                let v_91 = textureSampleLevel(objectWakeData, objectWakeSmp, ((vec2<f32>(v_89, 1.0f) + vec2<f32>(0.5f)) / v_81), 0.0f);
                var v_92 : bool;
                if ((v_87 >= WaterVsUniforms.objectFlags.x)) {
                  v_92 = (WaterVsUniforms.objectLives.y > 0.0f);
                } else {
                  v_92 = false;
                }
                var v_93 : f32;
                if (v_92) {
                  v_93 = WaterVsUniforms.objectLives.y;
                } else {
                  v_93 = WaterVsUniforms.objectLives.x;
                }
                let v_94 = v_93;
                var v_95 : vec3<f32>;
                switch(0u) {
                  default: {
                    let v_96 = (v_60 - v_90.xy);
                    let v_97 = dot(v_96, v_90.zw);
                    let v_98 = v_91.x;
                    if ((abs(v_97) >= v_98)) {
                      v_95 = vec3<f32>();
                      break;
                    }
                    let v_99 = dot(v_96, vec2<f32>(-(v_90.w), v_90.z));
                    let v_100 = v_91.y;
                    let v_101 = v_91.w;
                    let v_102 = (v_100 - (v_97 * v_101));
                    let v_103 = ((sqrt(((v_99 * v_99) + 0.25f)) - 0.89999997615814208984f) - (2.40000009536743164062f * v_102));
                    var v_104 : bool;
                    if (!((v_103 <= -7.0f))) {
                      v_104 = (v_103 >= 2.0f);
                    } else {
                      v_104 = true;
                    }
                    if (v_104) {
                      v_95 = vec3<f32>();
                      break;
                    }
                    let v_105 = (0.25f + (0.25f * step(0.0f, v_103)));
                    let v_106 = max(0.0f, (1.0f - (((v_103 * v_103) * v_105) * v_105)));
                    let v_107 = (v_103 + 4.5f);
                    let v_108 = max(0.0f, (1.0f - ((v_107 * v_107) * 0.15999999642372131348f)));
                    let v_109 = clamp((v_102 * 1.53846156597137451172f), 0.0f, 1.0f);
                    let v_110 = clamp(((v_102 - ((0.75f * v_94) - (v_98 * v_101))) / (0.25f * v_94)), 0.0f, 1.0f);
                    let v_111 = ((smoothstep(0.0f, 0.30000001192092895508f, v_100) * ((v_109 * v_109) * (3.0f - (2.0f * v_109)))) * (1.0f - ((v_110 * v_110) * (3.0f - (2.0f * v_110)))));
                    let v_112 = cos((1.57079637050628662109f * (v_97 / v_98)));
                    v_95 = (vec3<f32>(((v_111 * (v_112 * v_112)) * (((v_106 * v_106) * v_106) - (((0.28000000119209289551f * v_108) * v_108) * v_108))), 0.0f, 0.0f) * v_91.z);
                  }
                }
                v_86 = (v_88 + v_95);
                continue;
              } else {
                v_83 = v_88;
                break;
              }

              continuing {
                v_84 = v_86;
                v_85 = (v_87 + 1i);
              }
            }
          }
          v_79 = v_83;
          break;
        }
        let v_113 = min(WaterVsUniforms.waveFlags.z, 64i);
        var v_114 : f32;
        var v_115 : f32;
        {
          var v_116 : f32;
          v_116 = 0.0f;
          var v_117 : f32;
          v_117 = 0.0f;
          var v_118 : i32;
          v_118 = 0i;
          loop {
            var v_119 : f32;
            var v_120 : f32;
            let v_121 = v_118;
            let v_122 = v_117;
            let v_123 = v_116;
            if ((v_121 < v_113)) {
              let v_124 = WaterVsLegacyWakes.playerWakeOrigins[v_121];
              let v_125 = WaterVsLegacyWakes.playerWakeParameters[v_121];
              let v_126 = (v_60 - v_124.xy);
              let v_127 = dot(v_126, v_124.zw);
              let v_128 = v_125.x;
              if ((abs(v_127) >= v_128)) {
                v_119 = v_123;
                v_120 = v_122;
                continue;
              }
              let v_129 = (v_125.y - (v_127 * v_125.w));
              var v_130 : bool;
              if (!((v_129 <= 0.40000000596046447754f))) {
                v_130 = (v_129 >= 20.0f);
              } else {
                v_130 = true;
              }
              if (v_130) {
                v_119 = v_123;
                v_120 = v_122;
                continue;
              }
              let v_131 = dot(v_126, vec2<f32>(-(v_124.w), v_124.z));
              let v_132 = ((sqrt(((v_131 * v_131) + 0.25f)) - 0.89999997615814208984f) - (1.60000002384185791016f * v_129));
              if ((abs(v_132) >= 4.5f)) {
                v_119 = v_123;
                v_120 = v_122;
                continue;
              }
              let v_133 = (1.0f - ((v_127 * v_127) / (v_128 * v_128)));
              let v_134 = (1.0f - ((v_132 * v_132) * 0.04938271641731262207f));
              let v_135 = (((v_133 * v_133) * v_133) * ((v_134 * v_134) * v_134));
              let v_136 = clamp((v_129 - 0.40000000596046447754f), 0.0f, 1.0f);
              let v_137 = clamp(((v_129 - 14.0f) * 0.16666667163372039795f), 0.0f, 1.0f);
              v_119 = (v_123 + (v_135 * ((v_125.z * (((v_136 * v_136) * (3.0f - (2.0f * v_136))) * (1.0f - ((v_137 * v_137) * (3.0f - (2.0f * v_137)))))) * sin((1.04719758033752441406f * (v_132 - (1.39999997615814208984f * v_129)))))));
              v_120 = (v_122 + v_135);
              continue;
            } else {
              v_114 = v_122;
              v_115 = v_123;
              break;
            }

            continuing {
              let v_138 = v_120;
              v_116 = v_119;
              v_117 = v_138;
              v_118 = (v_121 + 1i);
            }
          }
        }
        let v_139 = v_115;
        let v_140 = v_114;
        let v_141 = sqrt((1.0f + (v_140 * v_140)));
        v_79 = (vec3<f32>(v_139, 0.0f, 0.0f) / vec3<f32>(v_141, v_141, v_141));
      }
    }
    let v_142 = (v_78 + v_79.x);
    var v_143 : vec4<f32>;
    switch(0u) {
      default: {
        let v_144 = WaterVsUniforms.vesselShape.x;
        var v_145 : bool;
        if (!((v_144 < 0.0f))) {
          v_145 = (WaterVsUniforms.vesselMotion.y <= 0.0f);
        } else {
          v_145 = true;
        }
        if (v_145) {
          v_143 = vec4<f32>();
          break;
        }
        let v_146 = WaterVsUniforms.vesselOrigin;
        let v_147 = (v_60 - v_146.xy);
        let v_148 = vec2<f32>(-(WaterVsUniforms.vesselOrigin.w), WaterVsUniforms.vesselOrigin.z);
        let v_149 = (dot(v_147, v_146.zw) / WaterVsUniforms.vesselMotion.x);
        let v_150 = (v_144 - v_149);
        var v_151 : bool;
        if (!((v_149 <= 0.0f))) {
          v_151 = (v_149 >= WaterVsUniforms.vesselMotion.z);
        } else {
          v_151 = true;
        }
        var v_152 : bool;
        if (!(v_151)) {
          v_152 = (v_150 <= 0.0f);
        } else {
          v_152 = true;
        }
        var v_153 : bool;
        if (!(v_152)) {
          v_153 = (v_150 >= WaterVsUniforms.vesselMotion.w);
        } else {
          v_153 = true;
        }
        if (v_153) {
          v_143 = vec4<f32>();
          break;
        }
        let v_154 = dot(v_147, v_148);
        let v_155 = (sqrt(((v_154 * v_154) + 4.0f)) - (WaterVsUniforms.vesselShape.z * v_150));
        let v_156 = abs(v_155);
        let v_157 = WaterVsUniforms.vesselShape.w;
        if ((v_156 >= v_157)) {
          v_143 = vec4<f32>();
          break;
        }
        let v_158 = (1.0f - ((v_155 * v_155) / (v_157 * v_157)));
        let v_159 = (((cos(((6.28318548202514648438f / WaterVsUniforms.vesselShape.y) * v_155)) * v_158) * v_158) * v_158);
        let v_160 = sin(((3.14159274101257324219f * v_149) / WaterVsUniforms.vesselMotion.z));
        let v_161 = sin(((3.14159274101257324219f * v_150) / WaterVsUniforms.vesselMotion.w));
        v_143 = (vec4<f32>((((v_160 * v_160) * (v_161 * v_161)) * v_159), 0.0f, 0.0f, 0.0f) * WaterVsUniforms.vesselMotion.y);
      }
    }
    let v_162 = (v_142 + v_143.x);
    var v_163 : vec4<f32>;
    switch(0u) {
      default: {
        let v_164 = WaterVsUniforms.stormArea.z;
        var v_165 : bool;
        if (!((v_164 <= 0.0f))) {
          v_165 = (WaterVsUniforms.stormArea.w <= 0.0f);
        } else {
          v_165 = true;
        }
        if (v_165) {
          v_163 = vec4<f32>();
          break;
        }
        let v_166 = (v_60 - WaterVsUniforms.stormArea.xy);
        let v_167 = (dot(v_166, v_166) / (v_164 * v_164));
        if ((v_167 >= 1.0f)) {
          v_163 = vec4<f32>();
          break;
        }
        let v_168 = (1.0f - v_167);
        v_9 = array<vec2<f32>, 4u>(vec2<f32>(-0.27000001072883605957f, -0.31999999284744262695f), vec2<f32>(-0.37999999523162841797f, -0.25999999046325683594f), vec2<f32>(-0.15999999642372131348f, -0.30000001192092895508f), vec2<f32>(-0.46999999880790710449f, -0.18000000715255737305f));
        v_10 = array<f32, 4u>(0.80000001192092895508f, 0.40000000596046447754f, 0.21999999880790710449f, 0.11999999731779098511f);
        v_11 = array<f32, 4u>(0.0f, 1.10000002384185791016f, 2.70000004768371582031f, 4.19999980926513671875f);
        let v_169 = (dot(v_166, vec2<f32>(-0.01300000026822090149f, 0.01700000092387199402f)) - WaterVsUniforms.stormMotion.z);
        var v_170 : vec4<f32>;
        {
          var v_171 : vec4<f32>;
          v_171 = vec4<f32>();
          var v_172 : i32;
          v_172 = 0i;
          loop {
            let v_173 = v_172;
            let v_174 = v_171;
            if ((v_173 < 4i)) {
              continue;
            } else {
              v_170 = v_174;
              break;
            }

            continuing {
              let v_175 = &(v_11[v_173]);
              let v_176 = (v_169 + (*(v_175) * 0.73000001907348632812f));
              let v_177 = (((dot(v_166, v_9[v_173]) + (0.85000002384185791016f * sin(v_176))) + *(v_175)) - WaterVsUniforms.stormPhase[v_173]);
              v_171 = (v_174 + vec4<f32>((((v_168 * v_168) * v_168) * ((WaterVsUniforms.stormArea.w * v_10[v_173]) * (sin(v_177) + (0.11999999731779098511f * sin(((2.0f * v_177) + 0.40000000596046447754f)))))), 0.0f, 0.0f, 0.0f));
              v_172 = (v_173 + 1i);
            }
          }
        }
        v_163 = v_170;
      }
    }
    let v_178 = (v_162 + v_163.x);
    var v_179 : vec4<f32>;
    {
      var v_180 : vec4<f32>;
      v_180 = vec4<f32>();
      var v_181 : i32;
      v_181 = 0i;
      loop {
        var v_182 : vec4<f32>;
        let v_183 = v_181;
        let v_184 = v_180;
        if ((v_183 < 4i)) {
          let v_185 = WaterVsUniforms.radialOrigin[v_183];
          let v_186 = v_185.w;
          if ((v_186 <= 0.0f)) {
            v_182 = v_184;
            continue;
          }
          let v_187 = v_185.z;
          let v_188 = (length((v_60 - v_185.xy)) - v_187);
          if ((abs((v_188 * 0.5f)) >= 1.0f)) {
            v_182 = v_184;
            continue;
          }
          let v_189 = (1.0f - (0.25f * (v_188 * v_188)));
          let v_190 = (1.0f - (v_187 / WaterVsUniforms.radialMotion[v_183].y));
          v_182 = (v_184 + vec4<f32>(((((v_186 * v_190) * v_190) * v_189) * v_189), 0.0f, 0.0f, 0.0f));
          continue;
        } else {
          v_179 = v_184;
          break;
        }

        continuing {
          v_180 = v_182;
          v_181 = (v_183 + 1i);
        }
      }
    }
    let v_191 = (v_178 + v_179.x);
    var v_192 : vec3<f32>;
    if ((v_191 != 0.0f)) {
      var v_193 : vec3<f32>;
      switch(0u) {
        default: {
          let v_194 = WaterVsUniforms.coastRect.z;
          if ((v_194 <= 0.0f)) {
            v_193 = vec3<f32>(1.0f, 0.0f, 0.0f);
            break;
          }
          var v_195 : vec2<f32>;
          if ((v_194 > 0.0f)) {
            let v_196 = clamp(((v_60 - WaterVsUniforms.coastRect.xy) * v_194), vec2<f32>(), vec2<f32>(46.99900054931640625f));
            let v_197 = vec2<u32>(v_196);
            let v_198 = fract(v_196);
            let v_199 = ((v_197.y * 48u) + v_197.x);
            let v_200 = (vec2<f32>(0.0f, f32((((WaterVsUniforms.coastNodes[(v_199 / 8u)][((v_199 / 2u) % 4u)] >> ((16u * (v_199 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
            let v_201 = (v_197 + vec2<u32>(1u, 0u));
            let v_202 = ((v_201.y * 48u) + v_201.x);
            let v_203 = (vec2<f32>(0.0f, f32((((WaterVsUniforms.coastNodes[(v_202 / 8u)][((v_202 / 2u) % 4u)] >> ((16u * (v_202 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
            let v_204 = (v_197 + vec2<u32>(0u, 1u));
            let v_205 = ((v_204.y * 48u) + v_204.x);
            let v_206 = (vec2<f32>(0.0f, f32((((WaterVsUniforms.coastNodes[(v_205 / 8u)][((v_205 / 2u) % 4u)] >> ((16u * (v_205 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
            let v_207 = (v_197 + vec2<u32>(1u));
            let v_208 = ((v_207.y * 48u) + v_207.x);
            let v_209 = (vec2<f32>(0.0f, f32((((WaterVsUniforms.coastNodes[(v_208 / 8u)][((v_208 / 2u) % 4u)] >> ((16u * (v_208 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
            let v_210 = v_198.x;
            let v_211 = vec2<f32>(v_210, v_210);
            let v_212 = v_198.y;
            v_195 = mix(mix(v_200, v_203, v_211), mix(v_206, v_209, v_211), vec2<f32>(v_212, v_212));
          } else {
            v_195 = vec2<f32>(1.0f, 0.0f);
          }
          let v_213 = clamp((4.0f * (1.0f - (v_195.y * 0.20000000298023223877f))), 0.0f, 1.0f);
          v_193 = vec3<f32>(((v_213 * v_213) * (3.0f - (2.0f * v_213))), 0.0f, 0.0f);
        }
      }
      var v_214 : vec3<f32> = v_59;
      v_214.y = (v_59.y + (v_191 * v_193.x));
      v_192 = v_214;
    } else {
      v_192 = v_59;
    }
    let v_215 = v_192;
    var v_216 : vec3<f32>;
    if ((v_13 == 2i)) {
      var v_217 : vec3<f32> = v_215;
      v_217.y = (v_215.y * (1.0f - smoothstep(WaterVsUniforms.wavePatch.z, WaterVsUniforms.wavePatch.w, length((v_215.xz - WaterVsUniforms.wavePatch.xy)))));
      v_216 = v_217;
    } else {
      v_216 = v_215;
    }
    v_16 = v_216;
  } else {
    v_16 = v_5;
  }
  let v_218 = v_16;
  let v_219 = (vec4<f32>(v_218.x, v_218.y, v_218.z, 1.0f) * transpose(WaterVsUniforms.matModel));
  let v_220 = (v_219 * transpose(WaterVsUniforms.viewProjection));
  var v_221 : bool;
  if (v_14) {
    v_221 = (v_13 != 0i);
  } else {
    v_221 = false;
  }
  let v_222 = v_221;
  let v_223 = select(v_8, vec4<f32>(0.17647059261798858643f, 0.30980393290519714355f, 0.40784314274787902832f, 1.0f), vec4<bool>(v_222, v_222, v_222, v_222));
  var v_224 : vec3<f32>;
  if (v_14) {
    v_224 = vec3<f32>(0.0f, 1.0f, 0.0f);
  } else {
    let v_225 = ((vec4<f32>(v_6.x, v_6.y, v_6.z, 0.0f) * transpose(WaterVsUniforms.matNormal))).xyz;
    let v_226 = length(v_225);
    var v_227 : vec3<f32>;
    if ((v_226 > 0.00000099999999747524f)) {
      v_227 = (v_225 / vec3<f32>(v_226, v_226, v_226));
    } else {
      v_227 = vec3<f32>(0.0f, 1.0f, 0.0f);
    }
    v_224 = v_227;
  }
  let v_228 = v_224;
  v = v_220;
  v_1 = v_7;
  v_2 = v_223;
  v_3 = v_219.xyz;
  v_4 = v_228;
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
fn main(@location(0u) v_229 : vec3<f32>, @location(1u) v_230 : vec4<f32>, @location(2u) v_231 : vec2<f32>, @location(3u) v_232 : vec4<f32>) -> tint_symbol_1 {
  main_inner(v_229, v_230, v_231, v_232);
  return tint_symbol_1(v, v_1, v_2, v_3, v_4);
}
