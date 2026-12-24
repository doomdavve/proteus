diagnostic(off, derivative_uniformity);

@group(2u) @binding(0u) var albedoTex : texture_2d<f32>;

@group(2u) @binding(1u) var albedoSmp : sampler;

@group(2u) @binding(2u) var shadowMap : texture_2d<f32>;

@group(2u) @binding(3u) var shadowSmp : sampler;

@group(2u) @binding(4u) var farShadowMap : texture_2d<f32>;

@group(2u) @binding(5u) var farShadowSmp : sampler;

@group(2u) @binding(6u) var facadeData : texture_2d<f32>;

@group(2u) @binding(7u) var facadeDataSmp : sampler;

@group(2u) @binding(8u) var lightClusters : texture_2d<f32>;

@group(2u) @binding(9u) var lightClustersSmp : sampler;

struct S {
  ambientColor_occ : vec4<f32>,
  directionalColor_intensity : vec4<f32>,
  directionalDirection_shadows : vec4<f32>,
  lightViewProjection : mat4x4<f32>,
  farLightViewProjection : mat4x4<f32>,
  farShadow_atmo_refl : vec4<f32>,
  cameraPosition_fogStart : vec4<f32>,
  fogColor_fogEnd : vec4<f32>,
  fog_emissive_ghost_winLight : vec4<f32>,
  windowLit_minute : vec4<f32>,
  windowDark_mask : vec4<f32>,
  windowMean : vec4<f32>,
  windowAnchor_range_localCnt : vec4<f32>,
  lightClusterLayout : vec4<f32>,
  lightClusterParams : vec4<i32>,
  localLightPositionRadius : array<vec4<f32>, 32u>,
  localLightColorIntensity : array<vec4<f32>, 32u>,
  localLightDirection : array<vec4<f32>, 32u>,
  localLightCone : array<vec4<f32>, 32u>,
}

@group(3u) @binding(0u) var<uniform> CityFrameUniforms : S;

struct S_1 {
  groundPass : i32,
  facadePass : i32,
  windowPass : i32,
  ghostOpacity : f32,
}

@group(3u) @binding(1u) var<uniform> CityDrawUniforms : S_1;

var<private> v : vec4<f32>;

fn main_inner(v_1 : vec4<f32>, v_2 : vec2<f32>, v_3 : vec4<f32>, v_4 : vec3<f32>, v_5 : vec3<f32>, v_6 : f32, v_7 : vec4<f32>, v_8 : i32, v_9 : i32) {
  var bayer : array<i32, 16u>;
  var v_10 : vec4<f32>;
  switch(0u) {
    default: {
      let v_11 = v_4.xz;
      let v_12 = max(abs(dpdx(v_11)), abs(dpdy(v_11)));
      let v_13 = max(abs(dpdx(v_2)), abs(dpdy(v_2)));
      let v_14 = CityDrawUniforms.ghostOpacity;
      if ((v_14 > 0.0f)) {
        bayer = array<i32, 16u>(0i, 8i, 2i, 10i, 12i, 4i, 14i, 6i, 3i, 11i, 1i, 9i, 15i, 7i, 13i, 5i);
        let v_15 = max(CityFrameUniforms.fog_emissive_ghost_winLight.z, 0.00009999999747378752f);
        let v_16 = (vec2<i32>(floor((v_1.xy / vec2<f32>(v_15, v_15)))) & vec2<i32>(3i));
        if ((((f32(bayer[((v_16.y * 4i) + v_16.x)]) + 0.5f) * 0.0625f) >= v_14)) {
          discard;
          return;
        }
        v_10 = vec4<f32>(0.35294118523597717285f, 0.94117647409439086914f, 1.0f, 1.0f);
        break;
      }
      let v_17 = (CityFrameUniforms.farShadow_atmo_refl.w > 0.5f);
      let v_18 = CityFrameUniforms.fog_emissive_ghost_winLight.y;
      let v_19 = ((textureSample(albedoTex, albedoSmp, v_2) * v_7) * v_3);
      var v_20 : vec4<f32>;
      if ((CityDrawUniforms.groundPass != 0i)) {
        var v_21 : vec3<f32>;
        switch(0u) {
          default: {
            let v_22 = v_12.x;
            let v_23 = v_12.y;
            let v_24 = max(v_22, v_23);
            let v_25 = i32((v_2.x + 0.5f));
            let v_26 = (1.0f - smoothstep(1.75f, 7.0f, v_24));
            let v_27 = (v_11 * vec2<f32>(0.14285714924335479736f));
            let v_28 = floor(v_27);
            let v_29 = fract(v_27);
            let v_30 = ((v_29 * v_29) * (vec2<f32>(3.0f) - (v_29 * 2.0f)));
            let v_31 = v_28.x;
            let v_32 = fract((vec3<f32>(v_31, v_28.y, v_31) * vec3<f32>(0.10310000181198120117f, 0.10300000011920928955f, 0.09730000048875808716f)));
            let v_33 = dot(v_32, (v_32.yzx + vec3<f32>(33.3300018310546875f)));
            let v_34 = (v_32 + vec3<f32>(v_33, v_33, v_33));
            let v_35 = fract(((v_34.x + v_34.y) * v_34.z));
            let v_36 = (v_28 + vec2<f32>(1.0f, 0.0f));
            let v_37 = v_36.x;
            let v_38 = fract((vec3<f32>(v_37, v_36.y, v_37) * vec3<f32>(0.10310000181198120117f, 0.10300000011920928955f, 0.09730000048875808716f)));
            let v_39 = dot(v_38, (v_38.yzx + vec3<f32>(33.3300018310546875f)));
            let v_40 = (v_38 + vec3<f32>(v_39, v_39, v_39));
            let v_41 = v_30.x;
            let v_42 = mix(v_35, fract(((v_40.x + v_40.y) * v_40.z)), v_41);
            let v_43 = (v_28 + vec2<f32>(0.0f, 1.0f));
            let v_44 = v_43.x;
            let v_45 = fract((vec3<f32>(v_44, v_43.y, v_44) * vec3<f32>(0.10310000181198120117f, 0.10300000011920928955f, 0.09730000048875808716f)));
            let v_46 = dot(v_45, (v_45.yzx + vec3<f32>(33.3300018310546875f)));
            let v_47 = (v_45 + vec3<f32>(v_46, v_46, v_46));
            let v_48 = fract(((v_47.x + v_47.y) * v_47.z));
            let v_49 = (v_28 + vec2<f32>(1.0f));
            let v_50 = v_49.x;
            let v_51 = fract((vec3<f32>(v_50, v_49.y, v_50) * vec3<f32>(0.10310000181198120117f, 0.10300000011920928955f, 0.09730000048875808716f)));
            let v_52 = dot(v_51, (v_51.yzx + vec3<f32>(33.3300018310546875f)));
            let v_53 = (v_51 + vec3<f32>(v_52, v_52, v_52));
            let v_54 = ((mix(v_42, mix(v_48, fract(((v_53.x + v_53.y) * v_53.z)), v_41), v_30.y) - 0.5f) * v_26);
            if ((v_25 == 1i)) {
              let v_55 = (1.0f - smoothstep(0.03999999910593032837f, 0.15999999642372131348f, v_24));
              let v_56 = (v_11 * vec2<f32>(6.25f));
              let v_57 = floor(v_56);
              let v_58 = fract(v_56);
              let v_59 = ((v_58 * v_58) * (vec2<f32>(3.0f) - (v_58 * 2.0f)));
              let v_60 = v_57.x;
              let v_61 = fract((vec3<f32>(v_60, v_57.y, v_60) * vec3<f32>(0.10310000181198120117f, 0.10300000011920928955f, 0.09730000048875808716f)));
              let v_62 = dot(v_61, (v_61.yzx + vec3<f32>(33.3300018310546875f)));
              let v_63 = (v_61 + vec3<f32>(v_62, v_62, v_62));
              let v_64 = fract(((v_63.x + v_63.y) * v_63.z));
              let v_65 = (v_57 + vec2<f32>(1.0f, 0.0f));
              let v_66 = v_65.x;
              let v_67 = fract((vec3<f32>(v_66, v_65.y, v_66) * vec3<f32>(0.10310000181198120117f, 0.10300000011920928955f, 0.09730000048875808716f)));
              let v_68 = dot(v_67, (v_67.yzx + vec3<f32>(33.3300018310546875f)));
              let v_69 = (v_67 + vec3<f32>(v_68, v_68, v_68));
              let v_70 = v_59.x;
              let v_71 = mix(v_64, fract(((v_69.x + v_69.y) * v_69.z)), v_70);
              let v_72 = (v_57 + vec2<f32>(0.0f, 1.0f));
              let v_73 = v_72.x;
              let v_74 = fract((vec3<f32>(v_73, v_72.y, v_73) * vec3<f32>(0.10310000181198120117f, 0.10300000011920928955f, 0.09730000048875808716f)));
              let v_75 = dot(v_74, (v_74.yzx + vec3<f32>(33.3300018310546875f)));
              let v_76 = (v_74 + vec3<f32>(v_75, v_75, v_75));
              let v_77 = fract(((v_76.x + v_76.y) * v_76.z));
              let v_78 = (v_57 + vec2<f32>(1.0f));
              let v_79 = v_78.x;
              let v_80 = fract((vec3<f32>(v_79, v_78.y, v_79) * vec3<f32>(0.10310000181198120117f, 0.10300000011920928955f, 0.09730000048875808716f)));
              let v_81 = dot(v_80, (v_80.yzx + vec3<f32>(33.3300018310546875f)));
              let v_82 = (v_80 + vec3<f32>(v_81, v_81, v_81));
              let v_83 = ((mix(v_71, mix(v_77, fract(((v_82.x + v_82.y) * v_82.z)), v_70), v_59.y) - 0.5f) * v_55);
              let v_84 = (1.0f - smoothstep(0.42500001192092895508f, 1.70000004768371582031f, v_24));
              let v_85 = ((v_11 + vec2<f32>(19.0f, 41.0f)) * vec2<f32>(0.58823525905609130859f));
              let v_86 = floor(v_85);
              let v_87 = fract(v_85);
              let v_88 = ((v_87 * v_87) * (vec2<f32>(3.0f) - (v_87 * 2.0f)));
              let v_89 = v_86.x;
              let v_90 = fract((vec3<f32>(v_89, v_86.y, v_89) * vec3<f32>(0.10310000181198120117f, 0.10300000011920928955f, 0.09730000048875808716f)));
              let v_91 = dot(v_90, (v_90.yzx + vec3<f32>(33.3300018310546875f)));
              let v_92 = (v_90 + vec3<f32>(v_91, v_91, v_91));
              let v_93 = fract(((v_92.x + v_92.y) * v_92.z));
              let v_94 = (v_86 + vec2<f32>(1.0f, 0.0f));
              let v_95 = v_94.x;
              let v_96 = fract((vec3<f32>(v_95, v_94.y, v_95) * vec3<f32>(0.10310000181198120117f, 0.10300000011920928955f, 0.09730000048875808716f)));
              let v_97 = dot(v_96, (v_96.yzx + vec3<f32>(33.3300018310546875f)));
              let v_98 = (v_96 + vec3<f32>(v_97, v_97, v_97));
              let v_99 = v_88.x;
              let v_100 = mix(v_93, fract(((v_98.x + v_98.y) * v_98.z)), v_99);
              let v_101 = (v_86 + vec2<f32>(0.0f, 1.0f));
              let v_102 = v_101.x;
              let v_103 = fract((vec3<f32>(v_102, v_101.y, v_102) * vec3<f32>(0.10310000181198120117f, 0.10300000011920928955f, 0.09730000048875808716f)));
              let v_104 = dot(v_103, (v_103.yzx + vec3<f32>(33.3300018310546875f)));
              let v_105 = (v_103 + vec3<f32>(v_104, v_104, v_104));
              let v_106 = fract(((v_105.x + v_105.y) * v_105.z));
              let v_107 = (v_86 + vec2<f32>(1.0f));
              let v_108 = v_107.x;
              let v_109 = fract((vec3<f32>(v_108, v_107.y, v_108) * vec3<f32>(0.10310000181198120117f, 0.10300000011920928955f, 0.09730000048875808716f)));
              let v_110 = dot(v_109, (v_109.yzx + vec3<f32>(33.3300018310546875f)));
              let v_111 = (v_109 + vec3<f32>(v_110, v_110, v_110));
              v_21 = (v_3.xyz * (((0.91000002622604370117f + (0.09000000357627868652f * v_54)) + (0.07000000029802322388f * ((mix(v_100, mix(v_106, fract(((v_111.x + v_111.y) * v_111.z)), v_99), v_88.y) - 0.5f) * v_84))) + (0.10000000149011611938f * v_83)));
              break;
            }
            if ((v_25 == 4i)) {
              let v_112 = (1.0f - smoothstep(0.16249999403953552246f, 0.64999997615814208984f, v_24));
              let v_113 = (v_11 * vec2<f32>(1.53846156597137451172f));
              let v_114 = floor(v_113);
              let v_115 = fract(v_113);
              let v_116 = ((v_115 * v_115) * (vec2<f32>(3.0f) - (v_115 * 2.0f)));
              let v_117 = v_114.x;
              let v_118 = fract((vec3<f32>(v_117, v_114.y, v_117) * vec3<f32>(0.10310000181198120117f, 0.10300000011920928955f, 0.09730000048875808716f)));
              let v_119 = dot(v_118, (v_118.yzx + vec3<f32>(33.3300018310546875f)));
              let v_120 = (v_118 + vec3<f32>(v_119, v_119, v_119));
              let v_121 = fract(((v_120.x + v_120.y) * v_120.z));
              let v_122 = (v_114 + vec2<f32>(1.0f, 0.0f));
              let v_123 = v_122.x;
              let v_124 = fract((vec3<f32>(v_123, v_122.y, v_123) * vec3<f32>(0.10310000181198120117f, 0.10300000011920928955f, 0.09730000048875808716f)));
              let v_125 = dot(v_124, (v_124.yzx + vec3<f32>(33.3300018310546875f)));
              let v_126 = (v_124 + vec3<f32>(v_125, v_125, v_125));
              let v_127 = v_116.x;
              let v_128 = mix(v_121, fract(((v_126.x + v_126.y) * v_126.z)), v_127);
              let v_129 = (v_114 + vec2<f32>(0.0f, 1.0f));
              let v_130 = v_129.x;
              let v_131 = fract((vec3<f32>(v_130, v_129.y, v_130) * vec3<f32>(0.10310000181198120117f, 0.10300000011920928955f, 0.09730000048875808716f)));
              let v_132 = dot(v_131, (v_131.yzx + vec3<f32>(33.3300018310546875f)));
              let v_133 = (v_131 + vec3<f32>(v_132, v_132, v_132));
              let v_134 = fract(((v_133.x + v_133.y) * v_133.z));
              let v_135 = (v_114 + vec2<f32>(1.0f));
              let v_136 = v_135.x;
              let v_137 = fract((vec3<f32>(v_136, v_135.y, v_136) * vec3<f32>(0.10310000181198120117f, 0.10300000011920928955f, 0.09730000048875808716f)));
              let v_138 = dot(v_137, (v_137.yzx + vec3<f32>(33.3300018310546875f)));
              let v_139 = (v_137 + vec3<f32>(v_138, v_138, v_138));
              let v_140 = ((mix(v_128, mix(v_134, fract(((v_139.x + v_139.y) * v_139.z)), v_127), v_116.y) - 0.5f) * v_112);
              let v_141 = (1.0f - smoothstep(0.60000002384185791016f, 2.40000009536743164062f, v_24));
              let v_142 = ((v_11 + vec2<f32>(7.0f, 13.0f)) * vec2<f32>(0.4166666567325592041f));
              let v_143 = floor(v_142);
              let v_144 = fract(v_142);
              let v_145 = ((v_144 * v_144) * (vec2<f32>(3.0f) - (v_144 * 2.0f)));
              let v_146 = v_143.x;
              let v_147 = fract((vec3<f32>(v_146, v_143.y, v_146) * vec3<f32>(0.10310000181198120117f, 0.10300000011920928955f, 0.09730000048875808716f)));
              let v_148 = dot(v_147, (v_147.yzx + vec3<f32>(33.3300018310546875f)));
              let v_149 = (v_147 + vec3<f32>(v_148, v_148, v_148));
              let v_150 = fract(((v_149.x + v_149.y) * v_149.z));
              let v_151 = (v_143 + vec2<f32>(1.0f, 0.0f));
              let v_152 = v_151.x;
              let v_153 = fract((vec3<f32>(v_152, v_151.y, v_152) * vec3<f32>(0.10310000181198120117f, 0.10300000011920928955f, 0.09730000048875808716f)));
              let v_154 = dot(v_153, (v_153.yzx + vec3<f32>(33.3300018310546875f)));
              let v_155 = (v_153 + vec3<f32>(v_154, v_154, v_154));
              let v_156 = v_145.x;
              let v_157 = mix(v_150, fract(((v_155.x + v_155.y) * v_155.z)), v_156);
              let v_158 = (v_143 + vec2<f32>(0.0f, 1.0f));
              let v_159 = v_158.x;
              let v_160 = fract((vec3<f32>(v_159, v_158.y, v_159) * vec3<f32>(0.10310000181198120117f, 0.10300000011920928955f, 0.09730000048875808716f)));
              let v_161 = dot(v_160, (v_160.yzx + vec3<f32>(33.3300018310546875f)));
              let v_162 = (v_160 + vec3<f32>(v_161, v_161, v_161));
              let v_163 = fract(((v_162.x + v_162.y) * v_162.z));
              let v_164 = (v_143 + vec2<f32>(1.0f));
              let v_165 = v_164.x;
              let v_166 = fract((vec3<f32>(v_165, v_164.y, v_165) * vec3<f32>(0.10310000181198120117f, 0.10300000011920928955f, 0.09730000048875808716f)));
              let v_167 = dot(v_166, (v_166.yzx + vec3<f32>(33.3300018310546875f)));
              let v_168 = (v_166 + vec3<f32>(v_167, v_167, v_167));
              v_21 = (v_3.xyz * ((0.97000002861022949219f + (0.20000000298023223877f * v_140)) + (0.14000000059604644775f * ((mix(v_157, mix(v_163, fract(((v_168.x + v_168.y) * v_168.z)), v_156), v_145.y) - 0.5f) * v_141))));
              break;
            }
            if ((v_25 == 2i)) {
              let v_169 = (v_4.z * 2.5f);
              let v_170 = floor(v_169);
              let v_171 = ((v_4.x + ((v_170 - (2.0f * floor((v_170 * 0.5f)))) * 0.40000000596046447754f)) * 1.25f);
              let v_172 = (v_171 + 0.01249999925494194031f);
              let v_173 = max((v_22 * 1.25f), 0.00100000004749745131f);
              let v_174 = (v_173 * 0.5f);
              let v_175 = (v_172 + v_174);
              let v_176 = (v_172 - v_174);
              let v_177 = mix(clamp(((((floor(v_175) * 0.02499999850988388062f) + min(fract(v_175), 0.02499999850988388062f)) - ((floor(v_176) * 0.02499999850988388062f) + min(fract(v_176), 0.02499999850988388062f))) / v_173), 0.0f, 1.0f), 0.02499999850988388062f, smoothstep(0.30000001192092895508f, 1.0f, v_173));
              let v_178 = (v_169 + 0.02499999850988388062f);
              let v_179 = max((v_23 * 2.5f), 0.00100000004749745131f);
              let v_180 = (v_179 * 0.5f);
              let v_181 = (v_178 + v_180);
              let v_182 = (v_178 - v_180);
              let v_183 = max(v_177, mix(clamp(((((floor(v_181) * 0.04999999701976776123f) + min(fract(v_181), 0.04999999701976776123f)) - ((floor(v_182) * 0.04999999701976776123f) + min(fract(v_182), 0.04999999701976776123f))) / v_179), 0.0f, 1.0f), 0.04999999701976776123f, smoothstep(0.30000001192092895508f, 1.0f, v_179)));
              let v_184 = floor(v_171);
              let v_185 = fract((vec3<f32>(v_184, v_170, v_184) * vec3<f32>(0.10310000181198120117f, 0.10300000011920928955f, 0.09730000048875808716f)));
              let v_186 = dot(v_185, (v_185.yzx + vec3<f32>(33.3300018310546875f)));
              let v_187 = (v_185 + vec3<f32>(v_186, v_186, v_186));
              v_21 = (v_3.xyz * (((0.97000002861022949219f + (0.07000000029802322388f * v_54)) + (0.07999999821186065674f * ((fract(((v_187.x + v_187.y) * v_187.z)) - 0.5f) * (1.0f - smoothstep(0.07999999821186065674f, 0.30000001192092895508f, v_24))))) - (0.15999999642372131348f * v_183)));
              break;
            }
            let v_188 = ((v_4.x * 0.3333333432674407959f) + 0.00416666688397526741f);
            let v_189 = max((v_22 * 0.3333333432674407959f), 0.00100000004749745131f);
            let v_190 = (v_189 * 0.5f);
            let v_191 = (v_188 + v_190);
            let v_192 = (v_188 - v_190);
            let v_193 = mix(clamp(((((floor(v_191) * 0.00833333376795053482f) + min(fract(v_191), 0.00833333376795053482f)) - ((floor(v_192) * 0.00833333376795053482f) + min(fract(v_192), 0.00833333376795053482f))) / v_189), 0.0f, 1.0f), 0.00833333376795053482f, smoothstep(0.30000001192092895508f, 1.0f, v_189));
            let v_194 = ((v_4.z * 0.3333333432674407959f) + 0.00416666688397526741f);
            let v_195 = max((v_23 * 0.3333333432674407959f), 0.00100000004749745131f);
            let v_196 = (v_195 * 0.5f);
            let v_197 = (v_194 + v_196);
            let v_198 = (v_194 - v_196);
            let v_199 = max(v_193, mix(clamp(((((floor(v_197) * 0.00833333376795053482f) + min(fract(v_197), 0.00833333376795053482f)) - ((floor(v_198) * 0.00833333376795053482f) + min(fract(v_198), 0.00833333376795053482f))) / v_195), 0.0f, 1.0f), 0.00833333376795053482f, smoothstep(0.30000001192092895508f, 1.0f, v_195)));
            let v_200 = (1.0f - smoothstep(0.07500000298023223877f, 0.30000001192092895508f, v_24));
            let v_201 = (v_11 * vec2<f32>(3.33333325386047363281f));
            let v_202 = floor(v_201);
            let v_203 = fract(v_201);
            let v_204 = ((v_203 * v_203) * (vec2<f32>(3.0f) - (v_203 * 2.0f)));
            let v_205 = v_202.x;
            let v_206 = fract((vec3<f32>(v_205, v_202.y, v_205) * vec3<f32>(0.10310000181198120117f, 0.10300000011920928955f, 0.09730000048875808716f)));
            let v_207 = dot(v_206, (v_206.yzx + vec3<f32>(33.3300018310546875f)));
            let v_208 = (v_206 + vec3<f32>(v_207, v_207, v_207));
            let v_209 = fract(((v_208.x + v_208.y) * v_208.z));
            let v_210 = (v_202 + vec2<f32>(1.0f, 0.0f));
            let v_211 = v_210.x;
            let v_212 = fract((vec3<f32>(v_211, v_210.y, v_211) * vec3<f32>(0.10310000181198120117f, 0.10300000011920928955f, 0.09730000048875808716f)));
            let v_213 = dot(v_212, (v_212.yzx + vec3<f32>(33.3300018310546875f)));
            let v_214 = (v_212 + vec3<f32>(v_213, v_213, v_213));
            let v_215 = v_204.x;
            let v_216 = mix(v_209, fract(((v_214.x + v_214.y) * v_214.z)), v_215);
            let v_217 = (v_202 + vec2<f32>(0.0f, 1.0f));
            let v_218 = v_217.x;
            let v_219 = fract((vec3<f32>(v_218, v_217.y, v_218) * vec3<f32>(0.10310000181198120117f, 0.10300000011920928955f, 0.09730000048875808716f)));
            let v_220 = dot(v_219, (v_219.yzx + vec3<f32>(33.3300018310546875f)));
            let v_221 = (v_219 + vec3<f32>(v_220, v_220, v_220));
            let v_222 = fract(((v_221.x + v_221.y) * v_221.z));
            let v_223 = (v_202 + vec2<f32>(1.0f));
            let v_224 = v_223.x;
            let v_225 = fract((vec3<f32>(v_224, v_223.y, v_224) * vec3<f32>(0.10310000181198120117f, 0.10300000011920928955f, 0.09730000048875808716f)));
            let v_226 = dot(v_225, (v_225.yzx + vec3<f32>(33.3300018310546875f)));
            let v_227 = (v_225 + vec3<f32>(v_226, v_226, v_226));
            v_21 = (v_3.xyz * (((0.94999998807907104492f + (0.11999999731779098511f * v_54)) + (0.05000000074505805969f * ((mix(v_216, mix(v_222, fract(((v_227.x + v_227.y) * v_227.z)), v_215), v_204.y) - 0.5f) * v_200))) - (0.11999999731779098511f * v_199)));
          }
        }
        let v_228 = v_21;
        v_20 = (vec4<f32>(v_228.x, v_228.y, v_228.z, v_3.w) * v_7);
      } else {
        v_20 = v_19;
      }
      let v_229 = v_20;
      let v_230 = (CityDrawUniforms.facadePass != 0i);
      var v_231 : vec4<f32>;
      if (v_230) {
        let v_232 = v_13.x;
        let v_233 = v_13.y;
        let v_234 = max(v_232, v_233);
        let v_235 = i32(((v_3.w * 255.0f) + 0.5f));
        let v_236 = (1.0f - smoothstep(1.5f, 6.0f, v_234));
        let v_237 = (v_2 * vec2<f32>(0.16666667163372039795f));
        let v_238 = floor(v_237);
        let v_239 = fract(v_237);
        let v_240 = ((v_239 * v_239) * (vec2<f32>(3.0f) - (v_239 * 2.0f)));
        let v_241 = v_238.x;
        let v_242 = fract((vec3<f32>(v_241, v_238.y, v_241) * vec3<f32>(0.10310000181198120117f, 0.10300000011920928955f, 0.09730000048875808716f)));
        let v_243 = dot(v_242, (v_242.yzx + vec3<f32>(33.3300018310546875f)));
        let v_244 = (v_242 + vec3<f32>(v_243, v_243, v_243));
        let v_245 = fract(((v_244.x + v_244.y) * v_244.z));
        let v_246 = (v_238 + vec2<f32>(1.0f, 0.0f));
        let v_247 = v_246.x;
        let v_248 = fract((vec3<f32>(v_247, v_246.y, v_247) * vec3<f32>(0.10310000181198120117f, 0.10300000011920928955f, 0.09730000048875808716f)));
        let v_249 = dot(v_248, (v_248.yzx + vec3<f32>(33.3300018310546875f)));
        let v_250 = (v_248 + vec3<f32>(v_249, v_249, v_249));
        let v_251 = v_240.x;
        let v_252 = mix(v_245, fract(((v_250.x + v_250.y) * v_250.z)), v_251);
        let v_253 = (v_238 + vec2<f32>(0.0f, 1.0f));
        let v_254 = v_253.x;
        let v_255 = fract((vec3<f32>(v_254, v_253.y, v_254) * vec3<f32>(0.10310000181198120117f, 0.10300000011920928955f, 0.09730000048875808716f)));
        let v_256 = dot(v_255, (v_255.yzx + vec3<f32>(33.3300018310546875f)));
        let v_257 = (v_255 + vec3<f32>(v_256, v_256, v_256));
        let v_258 = fract(((v_257.x + v_257.y) * v_257.z));
        let v_259 = (v_238 + vec2<f32>(1.0f));
        let v_260 = v_259.x;
        let v_261 = fract((vec3<f32>(v_260, v_259.y, v_260) * vec3<f32>(0.10310000181198120117f, 0.10300000011920928955f, 0.09730000048875808716f)));
        let v_262 = dot(v_261, (v_261.yzx + vec3<f32>(33.3300018310546875f)));
        let v_263 = (v_261 + vec3<f32>(v_262, v_262, v_262));
        let v_264 = ((mix(v_252, mix(v_258, fract(((v_263.x + v_263.y) * v_263.z)), v_251), v_240.y) - 0.5f) * v_236);
        let v_265 = v_3.xyz;
        var v_266 : vec3<f32>;
        if ((v_235 == 1i)) {
          let v_267 = (v_2.y * 11.111110687255859375f);
          let v_268 = floor(v_267);
          let v_269 = ((v_2.x + ((v_268 - (2.0f * floor((v_268 * 0.5f)))) * 0.12999999523162841797f)) * 3.84615397453308105469f);
          let v_270 = (v_269 + 0.01730769127607345581f);
          let v_271 = max((v_232 * 3.84615397453308105469f), 0.00100000004749745131f);
          let v_272 = (v_271 * 0.5f);
          let v_273 = (v_270 + v_272);
          let v_274 = (v_270 - v_272);
          let v_275 = mix(clamp(((((floor(v_273) * 0.03461538255214691162f) + min(fract(v_273), 0.03461538255214691162f)) - ((floor(v_274) * 0.03461538255214691162f) + min(fract(v_274), 0.03461538255214691162f))) / v_271), 0.0f, 1.0f), 0.03461538255214691162f, smoothstep(0.30000001192092895508f, 1.0f, v_271));
          let v_276 = (v_267 + 0.04999999701976776123f);
          let v_277 = max((v_233 * 11.111110687255859375f), 0.00100000004749745131f);
          let v_278 = (v_277 * 0.5f);
          let v_279 = (v_276 + v_278);
          let v_280 = (v_276 - v_278);
          let v_281 = max(v_275, mix(clamp(((((floor(v_279) * 0.09999999403953552246f) + min(fract(v_279), 0.09999999403953552246f)) - ((floor(v_280) * 0.09999999403953552246f) + min(fract(v_280), 0.09999999403953552246f))) / v_277), 0.0f, 1.0f), 0.09999999403953552246f, smoothstep(0.30000001192092895508f, 1.0f, v_277)));
          let v_282 = floor(v_269);
          let v_283 = fract((vec3<f32>(v_282, v_268, v_282) * vec3<f32>(0.10310000181198120117f, 0.10300000011920928955f, 0.09730000048875808716f)));
          let v_284 = dot(v_283, (v_283.yzx + vec3<f32>(33.3300018310546875f)));
          let v_285 = (v_283 + vec3<f32>(v_284, v_284, v_284));
          let v_286 = (v_281 * 0.55000001192092895508f);
          v_266 = mix((v_265 * ((0.97000002861022949219f + (0.07999999821186065674f * ((fract(((v_285.x + v_285.y) * v_285.z)) - 0.5f) * (1.0f - smoothstep(0.02500000037252902985f, 0.08500000089406967163f, v_234))))) + (0.07000000029802322388f * v_264))), vec3<f32>(0.60000002384185791016f, 0.56000000238418579102f, 0.47999998927116394043f), vec3<f32>(v_286, v_286, v_286));
        } else {
          var v_287 : vec3<f32>;
          if ((v_235 == 2i)) {
            let v_288 = (1.0f - smoothstep(0.02999999932944774628f, 0.11999999731779098511f, v_234));
            let v_289 = (v_2 * vec2<f32>(8.3333339691162109375f));
            let v_290 = floor(v_289);
            let v_291 = fract(v_289);
            let v_292 = ((v_291 * v_291) * (vec2<f32>(3.0f) - (v_291 * 2.0f)));
            let v_293 = v_290.x;
            let v_294 = fract((vec3<f32>(v_293, v_290.y, v_293) * vec3<f32>(0.10310000181198120117f, 0.10300000011920928955f, 0.09730000048875808716f)));
            let v_295 = dot(v_294, (v_294.yzx + vec3<f32>(33.3300018310546875f)));
            let v_296 = (v_294 + vec3<f32>(v_295, v_295, v_295));
            let v_297 = fract(((v_296.x + v_296.y) * v_296.z));
            let v_298 = (v_290 + vec2<f32>(1.0f, 0.0f));
            let v_299 = v_298.x;
            let v_300 = fract((vec3<f32>(v_299, v_298.y, v_299) * vec3<f32>(0.10310000181198120117f, 0.10300000011920928955f, 0.09730000048875808716f)));
            let v_301 = dot(v_300, (v_300.yzx + vec3<f32>(33.3300018310546875f)));
            let v_302 = (v_300 + vec3<f32>(v_301, v_301, v_301));
            let v_303 = v_292.x;
            let v_304 = mix(v_297, fract(((v_302.x + v_302.y) * v_302.z)), v_303);
            let v_305 = (v_290 + vec2<f32>(0.0f, 1.0f));
            let v_306 = v_305.x;
            let v_307 = fract((vec3<f32>(v_306, v_305.y, v_306) * vec3<f32>(0.10310000181198120117f, 0.10300000011920928955f, 0.09730000048875808716f)));
            let v_308 = dot(v_307, (v_307.yzx + vec3<f32>(33.3300018310546875f)));
            let v_309 = (v_307 + vec3<f32>(v_308, v_308, v_308));
            let v_310 = fract(((v_309.x + v_309.y) * v_309.z));
            let v_311 = (v_290 + vec2<f32>(1.0f));
            let v_312 = v_311.x;
            let v_313 = fract((vec3<f32>(v_312, v_311.y, v_312) * vec3<f32>(0.10310000181198120117f, 0.10300000011920928955f, 0.09730000048875808716f)));
            let v_314 = dot(v_313, (v_313.yzx + vec3<f32>(33.3300018310546875f)));
            let v_315 = (v_313 + vec3<f32>(v_314, v_314, v_314));
            let v_316 = ((mix(v_304, mix(v_310, fract(((v_315.x + v_315.y) * v_315.z)), v_303), v_292.y) - 0.5f) * v_288);
            let v_317 = (((v_2.y - 0.5f) * 0.3125f) + 0.015625f);
            let v_318 = max((v_233 * 0.3125f), 0.00100000004749745131f);
            let v_319 = (v_318 * 0.5f);
            let v_320 = (v_317 + v_319);
            let v_321 = (v_317 - v_319);
            v_287 = (v_265 * (((0.98000001907348632812f + (0.05999999865889549255f * v_264)) + (0.04500000178813934326f * v_316)) - (0.10000000149011611938f * mix(clamp(((((floor(v_320) * 0.03125f) + min(fract(v_320), 0.03125f)) - ((floor(v_321) * 0.03125f) + min(fract(v_321), 0.03125f))) / v_318), 0.0f, 1.0f), 0.03125f, smoothstep(0.30000001192092895508f, 1.0f, v_318)))));
          } else {
            let v_322 = (v_2.x + -0.49099999666213989258f);
            let v_323 = max(v_232, 0.00100000004749745131f);
            let v_324 = (v_323 * 0.5f);
            let v_325 = (v_322 + v_324);
            let v_326 = (v_322 - v_324);
            let v_327 = mix(clamp(((((floor(v_325) * 0.01799999922513961792f) + min(fract(v_325), 0.01799999922513961792f)) - ((floor(v_326) * 0.01799999922513961792f) + min(fract(v_326), 0.01799999922513961792f))) / v_323), 0.0f, 1.0f), 0.01799999922513961792f, smoothstep(0.30000001192092895508f, 1.0f, v_323));
            let v_328 = (((v_2.y - 0.5f) * 0.3125f) + 0.00390625f);
            let v_329 = max((v_233 * 0.3125f), 0.00100000004749745131f);
            let v_330 = (v_329 * 0.5f);
            let v_331 = (v_328 + v_330);
            let v_332 = (v_328 - v_330);
            let v_333 = max(v_327, mix(clamp(((((floor(v_331) * 0.0078125f) + min(fract(v_331), 0.0078125f)) - ((floor(v_332) * 0.0078125f) + min(fract(v_332), 0.0078125f))) / v_329), 0.0f, 1.0f), 0.0078125f, smoothstep(0.30000001192092895508f, 1.0f, v_329)));
            let v_334 = floor(((v_2 - vec2<f32>(0.5f)) * vec2<f32>(1.0f, 0.3125f)));
            let v_335 = v_334.x;
            let v_336 = fract((vec3<f32>(v_335, v_334.y, v_335) * vec3<f32>(0.10310000181198120117f, 0.10300000011920928955f, 0.09730000048875808716f)));
            let v_337 = dot(v_336, (v_336.yzx + vec3<f32>(33.3300018310546875f)));
            let v_338 = (v_336 + vec3<f32>(v_337, v_337, v_337));
            v_287 = (v_265 * (((0.97000002861022949219f + (0.05999999865889549255f * ((fract(((v_338.x + v_338.y) * v_338.z)) - 0.5f) * (1.0f - smoothstep(0.20000000298023223877f, 0.80000001192092895508f, v_234))))) + (0.03999999910593032837f * v_264)) - (0.21999999880790710449f * v_333)));
          }
          v_266 = v_287;
        }
        let v_339 = v_266;
        let v_340 = (max(v_233, 0.00100000004749745131f) * 0.5f);
        let v_341 = (1.0f - smoothstep((1.04999995231628417969f - v_340), (1.04999995231628417969f + v_340), v_2.y));
        let v_342 = mix(v_339, (v_339 * vec3<f32>(0.68999999761581420898f, 0.72000002861022949219f, 0.75999999046325683594f)), vec3<f32>(v_341, v_341, v_341));
        v_231 = (vec4<f32>(v_342.x, v_342.y, v_342.z, 1.0f) * v_7);
      } else {
        v_231 = v_229;
      }
      let v_343 = v_231;
      if ((v_8 != 0i)) {
        var v_344 : bool;
        if (v_17) {
          v_344 = (v_4.y < 0.0f);
        } else {
          v_344 = false;
        }
        if (v_344) {
          discard;
          return;
        }
        var v_345 : vec4<f32>;
        if ((CityDrawUniforms.windowPass != 0i)) {
          let v_346 = i32(((v_3.w * 255.0f) + 0.5f));
          let v_347 = (f32((v_346 >> 2u)) * 0.01587301678955554962f);
          let v_348 = CityFrameUniforms.fog_emissive_ghost_winLight.w;
          var v_349 : bool;
          if ((v_347 > 0.0f)) {
            v_349 = (v_348 > 0.0f);
          } else {
            v_349 = false;
          }
          var v_350 : f32;
          if (v_349) {
            let v_351 = (u32((v_2.x + 0.5f)) | (u32((v_2.y + 0.5f)) << 16u));
            let v_352 = i32(round(CityFrameUniforms.windowLit_minute.w));
            let v_353 = bitcast<u32>((v_346 & 3i));
            var v_354 : bool;
            switch(0u) {
              default: {
                if (((((v_351 ^ (v_351 >> 15u)) * 2654435761u) >> 29u) >= 3u)) {
                  v_354 = false;
                  break;
                }
                if ((v_352 < 0i)) {
                  v_354 = true;
                  break;
                }
                var v_355 : u32;
                var v_356 : u32;
                var v_357 : u32;
                var v_358 : u32;
                var v_359 : u32;
                var v_360 : u32;
                var v_361 : u32;
                if ((v_353 == 1u)) {
                  v_355 = 16u;
                  v_356 = 0u;
                  v_357 = 1u;
                  v_358 = 240u;
                  v_359 = 1080u;
                  v_360 = 120u;
                  v_361 = 420u;
                } else {
                  var v_362 : u32;
                  var v_363 : u32;
                  var v_364 : u32;
                  var v_365 : u32;
                  var v_366 : u32;
                  var v_367 : u32;
                  var v_368 : u32;
                  if ((v_353 == 2u)) {
                    v_362 = 4u;
                    v_363 = 1u;
                    v_364 = 1u;
                    v_365 = 120u;
                    v_366 = 1260u;
                    v_367 = 120u;
                    v_368 = 420u;
                  } else {
                    let v_369 = (v_353 == 3u);
                    let v_370 = select(16u, 4u, v_369);
                    let v_371 = select(2u, 0u, v_369);
                    let v_372 = select(3u, 0u, v_369);
                    let v_373 = select(180u, 120u, v_369);
                    let v_374 = select(1320u, 1140u, v_369);
                    let v_375 = select(240u, 120u, v_369);
                    let v_376 = select(960u, 420u, v_369);
                    v_362 = v_370;
                    v_363 = v_371;
                    v_364 = v_372;
                    v_365 = v_373;
                    v_366 = v_374;
                    v_367 = v_375;
                    v_368 = v_376;
                  }
                  let v_377 = v_368;
                  let v_378 = v_367;
                  let v_379 = v_366;
                  let v_380 = v_365;
                  let v_381 = v_364;
                  let v_382 = v_363;
                  v_355 = v_362;
                  v_356 = v_382;
                  v_357 = v_381;
                  v_358 = v_380;
                  v_359 = v_379;
                  v_360 = v_378;
                  v_361 = v_377;
                }
                let v_383 = v_361;
                let v_384 = v_360;
                let v_385 = v_359;
                let v_386 = v_358;
                let v_387 = v_357;
                let v_388 = v_356;
                let v_389 = v_355;
                let v_390 = (v_351 + 2135587861u);
                let v_391 = ((v_390 ^ (v_390 >> 16u)) * 2246822507u);
                let v_392 = ((v_391 ^ (v_391 >> 13u)) * 3266489909u);
                let v_393 = (v_392 ^ (v_392 >> 16u));
                let v_394 = (v_393 & 15u);
                let v_395 = ((v_393 >> 8u) & 255u);
                let v_396 = (bitcast<u32>(v_352) % 1440u);
                let v_397 = (v_383 + ((v_384 * v_395) / 256u));
                let v_398 = (v_385 + ((v_386 * ((v_393 >> 16u) & 255u)) / 256u));
                if ((v_394 < v_387)) {
                  var v_399 : bool;
                  if ((v_396 < v_397)) {
                    v_399 = (v_396 < 300u);
                  } else {
                    v_399 = true;
                  }
                  v_354 = v_399;
                  break;
                }
                var v_400 : bool;
                if ((v_394 < (v_387 + v_388))) {
                  v_400 = (v_396 >= (300u + ((120u * v_395) / 256u)));
                } else {
                  v_400 = false;
                }
                var v_401 : bool;
                if (v_400) {
                  v_401 = (v_396 < 480u);
                } else {
                  v_401 = false;
                }
                if (v_401) {
                  v_354 = true;
                  break;
                }
                if ((v_394 >= v_389)) {
                  v_354 = false;
                  break;
                }
                var v_402 : bool;
                if ((v_396 >= v_397)) {
                  v_402 = (v_396 < v_398);
                } else {
                  v_402 = false;
                }
                var v_403 : bool;
                if (!(v_402)) {
                  var v_404 : bool;
                  if ((v_398 > 1440u)) {
                    v_404 = (v_396 < (v_398 - 1440u));
                  } else {
                    v_404 = false;
                  }
                  v_403 = v_404;
                } else {
                  v_403 = true;
                }
                v_354 = v_403;
              }
            }
            v_350 = select(v_347, 0.0f, !(v_354));
          } else {
            v_350 = v_347;
          }
          let v_405 = v_350;
          var v_406 : vec4<f32>;
          if ((v_348 > 0.0f)) {
            let v_407 = v_343.xyz;
            v_406 = vec4<f32>(mix(v_407, mix((v_407 * CityFrameUniforms.windowDark_mask.xyz), CityFrameUniforms.windowLit_minute.xyz, vec3<f32>(v_405, v_405, v_405)), vec3<f32>(v_348, v_348, v_348)).xyz, v_343.w);
          } else {
            v_406 = v_343;
          }
          var v_408 : vec4<f32> = v_406;
          v_408.w = 1.0f;
          v_345 = v_408;
        } else {
          v_345 = v_343;
        }
        let v_409 = v_345;
        let v_410 = (v_409.xyz * select(v_18, 1.0f, v_17));
        var v_411 : vec3<f32>;
        switch(0u) {
          default: {
            if ((CityFrameUniforms.farShadow_atmo_refl.z < 0.5f)) {
              v_411 = v_410;
              break;
            }
            let v_412 = length((v_4 - CityFrameUniforms.cameraPosition_fogStart.xyz));
            let v_413 = (smoothstep(CityFrameUniforms.cameraPosition_fogStart.w, CityFrameUniforms.fogColor_fogEnd.w, v_412) * CityFrameUniforms.fog_emissive_ghost_winLight.x);
            v_411 = mix(v_410, CityFrameUniforms.fogColor_fogEnd.xyz, vec3<f32>(v_413, v_413, v_413));
          }
        }
        let v_414 = v_411;
        v_10 = vec4<f32>(v_414.x, v_414.y, v_414.z, v_409.w);
        break;
      }
      let v_415 = normalize(v_5);
      let v_416 = max(0.0f, dot(v_415, normalize(CityFrameUniforms.directionalDirection_shadows.xyz)));
      var v_417 : f32;
      if (v_230) {
        v_417 = (v_6 * (1.0f - smoothstep(0.0f, 4.0f, v_2.y)));
      } else {
        v_417 = v_6;
      }
      let v_418 = v_417;
      let v_419 = (CityFrameUniforms.ambientColor_occ.xyz * (1.0f - (CityFrameUniforms.ambientColor_occ.w * v_418)));
      let v_420 = ((CityFrameUniforms.directionalColor_intensity.xyz * CityFrameUniforms.directionalColor_intensity.w) * v_416);
      var v_421 : f32;
      switch(0u) {
        default: {
          if ((CityFrameUniforms.directionalDirection_shadows.w < 0.5f)) {
            v_421 = 1.0f;
            break;
          }
          let v_422 = max((0.00120000005699694157f * (1.0f - v_416)), 0.00018000000272877514f);
          let v_423 = (v_415 * (CityFrameUniforms.farShadow_atmo_refl.y * sqrt(max((1.0f - (v_416 * v_416)), 0.0f))));
          var v_424 : f32;
          switch(0u) {
            default: {
              let v_425 = (vec4<f32>(v_4.x, v_4.y, v_4.z, 1.0f) * transpose(CityFrameUniforms.lightViewProjection));
              let v_426 = v_425.w;
              let v_427 = (v_425.xyz / vec3<f32>(v_426, v_426, v_426));
              let v_428 = v_427.x;
              let v_429 = ((v_428 * 0.5f) + 0.5f);
              let v_430 = v_427.y;
              let v_431 = (0.5f - (v_430 * 0.5f));
              let v_432 = v_427.z;
              let v_433 = max(abs(v_428), abs(v_430));
              var v_434 : bool;
              if ((v_429 > 0.0f)) {
                v_434 = (v_429 < 1.0f);
              } else {
                v_434 = false;
              }
              var v_435 : bool;
              if (v_434) {
                v_435 = (v_431 > 0.0f);
              } else {
                v_435 = false;
              }
              var v_436 : bool;
              if (v_435) {
                v_436 = (v_431 < 1.0f);
              } else {
                v_436 = false;
              }
              var v_437 : bool;
              if (v_436) {
                v_437 = (v_432 > 0.0f);
              } else {
                v_437 = false;
              }
              var v_438 : bool;
              if (v_437) {
                v_438 = (v_432 < 1.0f);
              } else {
                v_438 = false;
              }
              var v_439 : f32;
              if (v_438) {
                v_439 = select(1.0f, 0.0f, ((v_432 - v_422) > textureSampleLevel(shadowMap, shadowSmp, vec2<f32>(v_429, v_431), 0.0f).x));
              } else {
                v_439 = 1.0f;
              }
              let v_440 = v_439;
              if ((CityFrameUniforms.farShadow_atmo_refl.x < 0.5f)) {
                v_424 = v_440;
                break;
              }
              let v_441 = (1.0f - smoothstep(0.69999998807907104492f, 0.94999998807907104492f, v_433));
              if ((v_441 >= 1.0f)) {
                v_424 = v_440;
                break;
              }
              let v_442 = (v_4 + v_423);
              let v_443 = (vec4<f32>(v_442.x, v_442.y, v_442.z, 1.0f) * transpose(CityFrameUniforms.farLightViewProjection));
              let v_444 = v_443.w;
              let v_445 = (v_443.xyz / vec3<f32>(v_444, v_444, v_444));
              let v_446 = v_445.x;
              let v_447 = ((v_446 * 0.5f) + 0.5f);
              let v_448 = v_445.y;
              let v_449 = (0.5f - (v_448 * 0.5f));
              let v_450 = v_445.z;
              var v_451 : bool;
              if ((v_447 > 0.0f)) {
                v_451 = (v_447 < 1.0f);
              } else {
                v_451 = false;
              }
              var v_452 : bool;
              if (v_451) {
                v_452 = (v_449 > 0.0f);
              } else {
                v_452 = false;
              }
              var v_453 : bool;
              if (v_452) {
                v_453 = (v_449 < 1.0f);
              } else {
                v_453 = false;
              }
              var v_454 : bool;
              if (v_453) {
                v_454 = (v_450 > 0.0f);
              } else {
                v_454 = false;
              }
              var v_455 : bool;
              if (v_454) {
                v_455 = (v_450 < 1.0f);
              } else {
                v_455 = false;
              }
              var v_456 : f32;
              if (v_455) {
                v_456 = mix(select(1.0f, 0.0f, ((v_450 - (v_422 * 0.63636362552642822266f)) > textureSampleLevel(farShadowMap, farShadowSmp, vec2<f32>(v_447, v_449), 0.0f).x)), 1.0f, smoothstep(0.80000001192092895508f, 0.98000001907348632812f, max(abs(v_446), abs(v_448))));
              } else {
                v_456 = 1.0f;
              }
              v_424 = mix(v_456, v_440, v_441);
            }
          }
          v_421 = v_424;
        }
      }
      let v_457 = (v_419 + (v_420 * v_421));
      var v_458 : vec3<f32>;
      switch(0u) {
        default: {
          let v_459 = CityFrameUniforms.lightClusterParams.x;
          if ((v_459 == 0i)) {
            let v_460 = i32(round(CityFrameUniforms.windowAnchor_range_localCnt.w));
            var v_461 : vec3<f32>;
            {
              var v_462 : vec3<f32>;
              v_462 = v_457;
              var v_463 : i32;
              v_463 = 0i;
              loop {
                var v_464 : vec3<f32>;
                let v_465 = v_463;
                let v_466 = v_462;
                var v_467 : bool;
                if ((v_465 < v_460)) {
                  v_467 = (v_465 < 32i);
                } else {
                  v_467 = false;
                }
                if (v_467) {
                  let v_468 = CityFrameUniforms.localLightPositionRadius[v_465];
                  let v_469 = CityFrameUniforms.localLightColorIntensity[v_465];
                  let v_470 = CityFrameUniforms.localLightDirection[v_465];
                  let v_471 = CityFrameUniforms.localLightCone[v_465];
                  var v_472 : vec3<f32>;
                  switch(0u) {
                    default: {
                      let v_473 = (v_468.xyz - v_4);
                      let v_474 = v_468.w;
                      let v_475 = length(v_473);
                      if ((v_475 >= v_474)) {
                        v_472 = vec3<f32>();
                        break;
                      }
                      let v_476 = max(v_475, 0.00100000004749745131f);
                      let v_477 = (v_473 / vec3<f32>(v_476, v_476, v_476));
                      let v_478 = max(0.0f, dot(v_415, v_477));
                      let v_479 = (1.0f - (v_475 / v_474));
                      let v_480 = v_471.y;
                      var v_481 : f32;
                      if ((v_480 >= 0.0f)) {
                        v_481 = smoothstep(v_480, v_471.x, dot(normalize(v_470.xyz), -(v_477)));
                      } else {
                        v_481 = 1.0f;
                      }
                      v_472 = (v_469.xyz * ((((v_469.w * v_478) * v_479) * v_479) * v_481));
                    }
                  }
                  v_464 = (v_466 + v_472);
                  continue;
                } else {
                  v_461 = v_466;
                  break;
                }

                continuing {
                  v_462 = v_464;
                  v_463 = (v_465 + 1i);
                }
              }
            }
            v_458 = v_461;
            break;
          }
          let v_482 = textureDimensions(lightClusters, 0i);
          let v_483 = vec2<f32>(f32(v_482.x), f32(v_482.y));
          if ((v_459 == 2i)) {
            let v_484 = CityFrameUniforms.lightClusterParams.y;
            var v_485 : vec3<f32>;
            {
              var v_486 : vec3<f32>;
              v_486 = v_457;
              var v_487 : i32;
              v_487 = 0i;
              loop {
                var v_488 : vec3<f32>;
                let v_489 = v_487;
                let v_490 = v_486;
                if ((v_489 < v_484)) {
                  let v_491 = (v_489 * 4i);
                  let v_492 = textureSampleLevel(lightClusters, lightClustersSmp, ((vec2<f32>(vec2<i32>((v_491 % 256i), (v_491 / 256i))) + vec2<f32>(0.5f)) / v_483), 0.0f);
                  let v_493 = (v_491 + 1i);
                  let v_494 = textureSampleLevel(lightClusters, lightClustersSmp, ((vec2<f32>(vec2<i32>((v_493 % 256i), (v_493 / 256i))) + vec2<f32>(0.5f)) / v_483), 0.0f);
                  let v_495 = (v_491 + 2i);
                  let v_496 = textureSampleLevel(lightClusters, lightClustersSmp, ((vec2<f32>(vec2<i32>((v_495 % 256i), (v_495 / 256i))) + vec2<f32>(0.5f)) / v_483), 0.0f);
                  let v_497 = (v_491 + 3i);
                  let v_498 = textureSampleLevel(lightClusters, lightClustersSmp, ((vec2<f32>(vec2<i32>((v_497 % 256i), (v_497 / 256i))) + vec2<f32>(0.5f)) / v_483), 0.0f);
                  var v_499 : vec3<f32>;
                  switch(0u) {
                    default: {
                      let v_500 = (v_492.xyz - v_4);
                      let v_501 = v_492.w;
                      let v_502 = length(v_500);
                      if ((v_502 >= v_501)) {
                        v_499 = vec3<f32>();
                        break;
                      }
                      let v_503 = max(v_502, 0.00100000004749745131f);
                      let v_504 = (v_500 / vec3<f32>(v_503, v_503, v_503));
                      let v_505 = max(0.0f, dot(v_415, v_504));
                      let v_506 = (1.0f - (v_502 / v_501));
                      let v_507 = v_498.y;
                      var v_508 : f32;
                      if ((v_507 >= 0.0f)) {
                        v_508 = smoothstep(v_507, v_498.x, dot(normalize(v_496.xyz), -(v_504)));
                      } else {
                        v_508 = 1.0f;
                      }
                      v_499 = (v_494.xyz * ((((v_494.w * v_505) * v_506) * v_506) * v_508));
                    }
                  }
                  v_488 = (v_490 + v_499);
                  continue;
                } else {
                  v_485 = v_490;
                  break;
                }

                continuing {
                  v_486 = v_488;
                  v_487 = (v_489 + 1i);
                }
              }
            }
            v_458 = v_485;
            break;
          }
          let v_509 = CityFrameUniforms.lightClusterLayout.x;
          let v_510 = floor((v_11 / vec2<f32>(v_509, v_509)));
          let v_511 = CityFrameUniforms.lightClusterLayout.y;
          let v_512 = vec2<f32>(v_511, v_511);
          let v_513 = (v_510 - (v_512 * floor((v_510 / v_512))));
          let v_514 = (i32(CityFrameUniforms.lightClusterLayout.z) + ((i32(v_513.y) * i32(v_511)) + i32(v_513.x)));
          let v_515 = textureSampleLevel(lightClusters, lightClustersSmp, ((vec2<f32>(vec2<i32>((v_514 % 256i), (v_514 / 256i))) + vec2<f32>(0.5f)) / v_483), 0.0f);
          var v_516 : vec3<f32>;
          {
            var v_517 : vec3<f32>;
            v_517 = v_457;
            var v_518 : i32;
            v_518 = 0i;
            loop {
              var v_519 : vec3<f32>;
              let v_520 = v_518;
              let v_521 = v_517;
              var v_522 : bool;
              if ((v_520 < i32(v_515.y))) {
                v_522 = (v_520 < 16i);
              } else {
                v_522 = false;
              }
              if (v_522) {
                let v_523 = (i32(v_515.x) + v_520);
                let v_524 = (i32(CityFrameUniforms.lightClusterLayout.w) + (v_523 / 4i));
                let v_525 = textureSampleLevel(lightClusters, lightClustersSmp, ((vec2<f32>(vec2<i32>((v_524 % 256i), (v_524 / 256i))) + vec2<f32>(0.5f)) / v_483), 0.0f);
                let v_526 = (v_523 % 4i);
                var v_527 : f32;
                if ((v_526 == 0i)) {
                  v_527 = v_525.x;
                } else {
                  var v_528 : f32;
                  if ((v_526 == 1i)) {
                    v_528 = v_525.y;
                  } else {
                    var v_529 : f32;
                    if ((v_526 == 2i)) {
                      v_529 = v_525.z;
                    } else {
                      v_529 = v_525.w;
                    }
                    v_528 = v_529;
                  }
                  v_527 = v_528;
                }
                let v_530 = (i32(v_527) * 4i);
                let v_531 = textureSampleLevel(lightClusters, lightClustersSmp, ((vec2<f32>(vec2<i32>((v_530 % 256i), (v_530 / 256i))) + vec2<f32>(0.5f)) / v_483), 0.0f);
                let v_532 = (v_530 + 1i);
                let v_533 = textureSampleLevel(lightClusters, lightClustersSmp, ((vec2<f32>(vec2<i32>((v_532 % 256i), (v_532 / 256i))) + vec2<f32>(0.5f)) / v_483), 0.0f);
                let v_534 = (v_530 + 2i);
                let v_535 = textureSampleLevel(lightClusters, lightClustersSmp, ((vec2<f32>(vec2<i32>((v_534 % 256i), (v_534 / 256i))) + vec2<f32>(0.5f)) / v_483), 0.0f);
                let v_536 = (v_530 + 3i);
                let v_537 = textureSampleLevel(lightClusters, lightClustersSmp, ((vec2<f32>(vec2<i32>((v_536 % 256i), (v_536 / 256i))) + vec2<f32>(0.5f)) / v_483), 0.0f);
                var v_538 : vec3<f32>;
                switch(0u) {
                  default: {
                    let v_539 = (v_531.xyz - v_4);
                    let v_540 = v_531.w;
                    let v_541 = length(v_539);
                    if ((v_541 >= v_540)) {
                      v_538 = vec3<f32>();
                      break;
                    }
                    let v_542 = max(v_541, 0.00100000004749745131f);
                    let v_543 = (v_539 / vec3<f32>(v_542, v_542, v_542));
                    let v_544 = max(0.0f, dot(v_415, v_543));
                    let v_545 = (1.0f - (v_541 / v_540));
                    let v_546 = v_537.y;
                    var v_547 : f32;
                    if ((v_546 >= 0.0f)) {
                      v_547 = smoothstep(v_546, v_537.x, dot(normalize(v_535.xyz), -(v_543)));
                    } else {
                      v_547 = 1.0f;
                    }
                    v_538 = (v_533.xyz * ((((v_533.w * v_544) * v_545) * v_545) * v_547));
                  }
                }
                v_519 = (v_521 + v_538);
                continue;
              } else {
                v_516 = v_521;
                break;
              }

              continuing {
                v_517 = v_519;
                v_518 = (v_520 + 1i);
              }
            }
          }
          v_458 = v_516;
        }
      }
      let v_548 = min((v_343.xyz * clamp(v_458, vec3<f32>(), vec3<f32>(1.25f))), vec3<f32>(1.0f));
      var v_549 : vec3<f32>;
      var v_550 : bool;
      switch(0u) {
        default: {
          let v_551 = (CityFrameUniforms.farShadow_atmo_refl.z < 0.5f);
          if (v_551) {
            v_549 = v_548;
            v_550 = v_551;
            break;
          }
          let v_552 = length((v_4 - CityFrameUniforms.cameraPosition_fogStart.xyz));
          let v_553 = (smoothstep(CityFrameUniforms.cameraPosition_fogStart.w, CityFrameUniforms.fogColor_fogEnd.w, v_552) * CityFrameUniforms.fog_emissive_ghost_winLight.x);
          v_549 = mix(v_548, CityFrameUniforms.fogColor_fogEnd.xyz, vec3<f32>(v_553, v_553, v_553));
          v_550 = v_551;
        }
      }
      let v_554 = v_550;
      let v_555 = v_549;
      var v_556 : vec3<f32>;
      if (v_230) {
        var v_557 : vec3<f32>;
        var v_558 : f32;
        switch(0u) {
          default: {
            let v_559 = max(v_13, vec2<f32>(0.00009999999747378752f));
            var v_560 : bool;
            if (!((CityFrameUniforms.windowDark_mask.w < 0.5f))) {
              v_560 = (v_9 <= 0i);
            } else {
              v_560 = true;
            }
            var v_561 : bool;
            if (!(v_560)) {
              v_561 = (distance(v_11, CityFrameUniforms.windowAnchor_range_localCnt.xy) < CityFrameUniforms.windowAnchor_range_localCnt.z);
            } else {
              v_561 = true;
            }
            if (v_561) {
              v_557 = vec3<f32>();
              v_558 = 0.0f;
              break;
            }
            let v_562 = textureDimensions(facadeData, 0i);
            let v_563 = vec2<f32>(f32(v_562.x), f32(v_562.y));
            let v_564 = (v_9 - 1i);
            let v_565 = vec2<i32>((3i * (v_564 % 256i)), (v_564 / 256i));
            let v_566 = textureSampleLevel(facadeData, facadeDataSmp, ((vec2<f32>(v_565) + vec2<f32>(0.5f)) / v_563), 0.0f);
            let v_567 = textureSampleLevel(facadeData, facadeDataSmp, ((vec2<f32>((v_565 + vec2<i32>(1i, 0i))) + vec2<f32>(0.5f)) / v_563), 0.0f);
            let v_568 = textureSampleLevel(facadeData, facadeDataSmp, ((vec2<f32>((v_565 + vec2<i32>(2i, 0i))) + vec2<f32>(0.5f)) / v_563), 0.0f);
            let v_569 = u32(v_566.w);
            let v_570 = (v_569 >> 16u);
            let v_571 = v_2.x;
            let v_572 = v_567.x;
            var v_573 : bool;
            if (!((v_571 < v_572))) {
              v_573 = (v_2.y < v_567.z);
            } else {
              v_573 = true;
            }
            var v_574 : bool;
            if (!(v_573)) {
              v_574 = (v_571 >= (v_572 + (v_566.z * v_567.y)));
            } else {
              v_574 = true;
            }
            var v_575 : bool;
            if (!(v_574)) {
              v_575 = (v_2.y >= (v_567.z + (f32((v_569 & 65535u)) * v_567.w)));
            } else {
              v_575 = true;
            }
            if (v_575) {
              v_557 = vec3<f32>();
              v_558 = 0.0f;
              break;
            }
            let v_576 = v_567.y;
            let v_577 = floor(((v_571 - v_572) / v_576));
            let v_578 = v_567.w;
            let v_579 = floor(((v_2.y - v_567.z) / v_578));
            var v_580 : vec2<f32>;
            if ((v_579 < 0.5f)) {
              v_580 = v_568.xy;
            } else {
              v_580 = v_568.zw;
            }
            let v_581 = v_580;
            let v_582 = ((v_2 - v_567.xz) - (vec2<f32>(v_577, v_579) * v_567.yw));
            let v_583 = (v_559 * 0.5f);
            let v_584 = max((v_582 - v_583), vec2<f32>());
            let v_585 = clamp(((min((v_582 + v_583), v_581) - v_584) / v_559), vec2<f32>(), vec2<f32>(1.0f));
            let v_586 = v_581.x;
            let v_587 = v_581.y;
            let v_588 = smoothstep(0.40000000596046447754f, 1.0f, max((v_559.x / v_576), (v_559.y / v_578)));
            let v_589 = mix((v_585.x * v_585.y), ((v_586 * v_587) / (v_576 * v_578)), v_588);
            let v_590 = (((u32(v_566.x) | (u32(v_566.y) << 16u)) + (u32(v_577) * 2654435761u)) + (u32(v_579) * 2246822519u));
            let v_591 = ((v_590 ^ (v_590 >> 16u)) * 2246822507u);
            let v_592 = ((v_591 ^ (v_591 >> 13u)) * 3266489909u);
            let v_593 = (v_592 ^ (v_592 >> 16u));
            let v_594 = (v_593 % 7u);
            var v_595 : vec3<f32>;
            if ((v_594 < 3u)) {
              v_595 = vec3<f32>(0.5411764979362487793f, 0.72549021244049072266f, 0.80000001192092895508f);
            } else {
              let v_596 = (v_594 == 3u);
              v_595 = select(vec3<f32>(0.25882354378700256348f, 0.39215686917304992676f, 0.47058823704719543457f), vec3<f32>(0.70980393886566162109f, 0.82745099067687988281f, 0.86666667461395263672f), vec3<bool>(v_596, v_596, v_596));
            }
            let v_597 = v_595;
            let v_598 = i32(round(CityFrameUniforms.windowLit_minute.w));
            var v_599 : bool;
            switch(0u) {
              default: {
                if (((((v_593 ^ (v_593 >> 15u)) * 2654435761u) >> 29u) >= 3u)) {
                  v_599 = false;
                  break;
                }
                if ((v_598 < 0i)) {
                  v_599 = true;
                  break;
                }
                var v_600 : u32;
                var v_601 : u32;
                var v_602 : u32;
                var v_603 : u32;
                var v_604 : u32;
                var v_605 : u32;
                var v_606 : u32;
                if ((v_570 == 1u)) {
                  v_600 = 16u;
                  v_601 = 0u;
                  v_602 = 1u;
                  v_603 = 240u;
                  v_604 = 1080u;
                  v_605 = 120u;
                  v_606 = 420u;
                } else {
                  var v_607 : u32;
                  var v_608 : u32;
                  var v_609 : u32;
                  var v_610 : u32;
                  var v_611 : u32;
                  var v_612 : u32;
                  var v_613 : u32;
                  if ((v_570 == 2u)) {
                    v_607 = 4u;
                    v_608 = 1u;
                    v_609 = 1u;
                    v_610 = 120u;
                    v_611 = 1260u;
                    v_612 = 120u;
                    v_613 = 420u;
                  } else {
                    let v_614 = (v_570 == 3u);
                    let v_615 = select(16u, 4u, v_614);
                    let v_616 = select(2u, 0u, v_614);
                    let v_617 = select(3u, 0u, v_614);
                    let v_618 = select(180u, 120u, v_614);
                    let v_619 = select(1320u, 1140u, v_614);
                    let v_620 = select(240u, 120u, v_614);
                    let v_621 = select(960u, 420u, v_614);
                    v_607 = v_615;
                    v_608 = v_616;
                    v_609 = v_617;
                    v_610 = v_618;
                    v_611 = v_619;
                    v_612 = v_620;
                    v_613 = v_621;
                  }
                  let v_622 = v_613;
                  let v_623 = v_612;
                  let v_624 = v_611;
                  let v_625 = v_610;
                  let v_626 = v_609;
                  let v_627 = v_608;
                  v_600 = v_607;
                  v_601 = v_627;
                  v_602 = v_626;
                  v_603 = v_625;
                  v_604 = v_624;
                  v_605 = v_623;
                  v_606 = v_622;
                }
                let v_628 = v_606;
                let v_629 = v_605;
                let v_630 = v_604;
                let v_631 = v_603;
                let v_632 = v_602;
                let v_633 = v_601;
                let v_634 = v_600;
                let v_635 = (v_593 + 2135587861u);
                let v_636 = ((v_635 ^ (v_635 >> 16u)) * 2246822507u);
                let v_637 = ((v_636 ^ (v_636 >> 13u)) * 3266489909u);
                let v_638 = (v_637 ^ (v_637 >> 16u));
                let v_639 = (v_638 & 15u);
                let v_640 = ((v_638 >> 8u) & 255u);
                let v_641 = (bitcast<u32>(v_598) % 1440u);
                let v_642 = (v_628 + ((v_629 * v_640) / 256u));
                let v_643 = (v_630 + ((v_631 * ((v_638 >> 16u) & 255u)) / 256u));
                if ((v_639 < v_632)) {
                  var v_644 : bool;
                  if ((v_641 < v_642)) {
                    v_644 = (v_641 < 300u);
                  } else {
                    v_644 = true;
                  }
                  v_599 = v_644;
                  break;
                }
                var v_645 : bool;
                if ((v_639 < (v_632 + v_633))) {
                  v_645 = (v_641 >= (300u + ((120u * v_640) / 256u)));
                } else {
                  v_645 = false;
                }
                var v_646 : bool;
                if (v_645) {
                  v_646 = (v_641 < 480u);
                } else {
                  v_646 = false;
                }
                if (v_646) {
                  v_599 = true;
                  break;
                }
                if ((v_639 >= v_634)) {
                  v_599 = false;
                  break;
                }
                var v_647 : bool;
                if ((v_641 >= v_642)) {
                  v_647 = (v_641 < v_643);
                } else {
                  v_647 = false;
                }
                var v_648 : bool;
                if (!(v_647)) {
                  var v_649 : bool;
                  if ((v_643 > 1440u)) {
                    v_649 = (v_641 < (v_643 - 1440u));
                  } else {
                    v_649 = false;
                  }
                  v_648 = v_649;
                } else {
                  v_648 = true;
                }
                v_599 = v_648;
              }
            }
            let v_650 = select(0.0f, 1.0f, v_599);
            var v_651 : f32;
            if ((v_570 == 0u)) {
              v_651 = CityFrameUniforms.windowMean.x;
            } else {
              var v_652 : f32;
              if ((v_570 == 1u)) {
                v_652 = CityFrameUniforms.windowMean.y;
              } else {
                var v_653 : f32;
                if ((v_570 == 2u)) {
                  v_653 = CityFrameUniforms.windowMean.z;
                } else {
                  v_653 = CityFrameUniforms.windowMean.w;
                }
                v_652 = v_653;
              }
              v_651 = v_652;
            }
            let v_654 = v_651;
            let v_655 = vec3<f32>(v_588, v_588, v_588);
            let v_656 = mix(v_597, vec3<f32>(0.4442577064037322998f, 0.59719890356063842773f, 0.66834735870361328125f), v_655);
            let v_657 = mix(v_650, v_654, v_588);
            let v_658 = v_582.y;
            let v_659 = (1.0f - step((v_587 * 0.07999999821186065674f), v_658));
            let v_660 = step((v_587 * 0.86000001430511474609f), v_658);
            let v_661 = step(v_582.x, (v_586 * 0.07999999821186065674f));
            var v_662 : f32;
            var v_663 : vec3<f32>;
            if ((v_659 > 0.0f)) {
              v_662 = 0.0f;
              v_663 = ((v_656 + vec3<f32>(0.90980392694473266602f, 0.89411765336990356445f, 0.85490196943283081055f)) * 0.5f);
            } else {
              var v_664 : f32;
              var v_665 : vec3<f32>;
              if ((v_660 > 0.0f)) {
                v_664 = (v_657 * 0.30196079611778259277f);
                v_665 = (v_656 * 0.40000000596046447754f);
              } else {
                var v_666 : f32;
                var v_667 : vec3<f32>;
                if ((v_661 > 0.0f)) {
                  v_666 = (v_657 * 0.60000002384185791016f);
                  v_667 = (v_656 * 0.69999998807907104492f);
                } else {
                  v_666 = v_657;
                  v_667 = v_656;
                }
                let v_668 = v_667;
                v_664 = v_666;
                v_665 = v_668;
              }
              let v_669 = v_665;
              v_662 = v_664;
              v_663 = v_669;
            }
            let v_670 = v_663;
            let v_671 = v_662;
            let v_672 = mix(v_670, (v_656 * 0.87999999523162841797f), v_655);
            let v_673 = mix(v_671, (v_657 * 0.85000002384185791016f), v_588);
            let v_674 = CityFrameUniforms.fog_emissive_ghost_winLight.w;
            var v_675 : vec3<f32>;
            if ((v_674 > 0.0f)) {
              v_675 = mix(v_672, mix((v_672 * CityFrameUniforms.windowDark_mask.xyz), CityFrameUniforms.windowLit_minute.xyz, vec3<f32>(v_673, v_673, v_673)), vec3<f32>(v_674, v_674, v_674));
            } else {
              v_675 = v_672;
            }
            v_557 = v_675;
            v_558 = v_589;
          }
        }
        let v_676 = v_558;
        let v_677 = v_557;
        var v_678 : vec3<f32>;
        if ((v_676 > 0.0f)) {
          let v_679 = (v_677 * select(v_18, 1.0f, v_17));
          var v_680 : vec3<f32>;
          switch(0u) {
            default: {
              if (v_554) {
                v_680 = v_679;
                break;
              }
              let v_681 = length((v_4 - CityFrameUniforms.cameraPosition_fogStart.xyz));
              let v_682 = (smoothstep(CityFrameUniforms.cameraPosition_fogStart.w, CityFrameUniforms.fogColor_fogEnd.w, v_681) * CityFrameUniforms.fog_emissive_ghost_winLight.x);
              v_680 = mix(v_679, CityFrameUniforms.fogColor_fogEnd.xyz, vec3<f32>(v_682, v_682, v_682));
            }
          }
          v_678 = mix(v_555, v_680, vec3<f32>(v_676, v_676, v_676));
        } else {
          v_678 = v_555;
        }
        v_556 = v_678;
      } else {
        v_556 = v_555;
      }
      let v_683 = v_556;
      var v_684 : bool;
      if (v_17) {
        v_684 = (v_4.y < 0.0f);
      } else {
        v_684 = false;
      }
      if (v_684) {
        discard;
        return;
      }
      v_10 = vec4<f32>(v_683.x, v_683.y, v_683.z, v_343.w);
    }
  }
  v = v_10;
}

@fragment
fn main(@builtin(position) v_685 : vec4<f32>, @location(0u) v_686 : vec2<f32>, @location(1u) v_687 : vec4<f32>, @location(2u) v_688 : vec3<f32>, @location(3u) v_689 : vec3<f32>, @location(4u) v_690 : f32, @location(5u) @interpolate(flat) v_691 : vec4<f32>, @location(6u) @interpolate(flat) v_692 : i32, @location(7u) @interpolate(flat) v_693 : i32) -> @location(0u) vec4<f32> {
  main_inner(v_685, v_686, v_687, v_688, v_689, v_690, v_691, v_692, v_693);
  return v;
}
