diagnostic(off, derivative_uniformity);

@group(2u) @binding(0u) var terrainHeights : texture_2d<f32>;

@group(2u) @binding(11u) var terrainSmp : sampler;

@group(2u) @binding(1u) var reflectionTexture : texture_2d<f32>;

@group(2u) @binding(12u) var reflectionSmp : sampler;

@group(2u) @binding(2u) var shadowMap : texture_2d<f32>;

@group(2u) @binding(13u) var shadowSmp : sampler;

@group(2u) @binding(3u) var farShadowMap : texture_2d<f32>;

@group(2u) @binding(14u) var farShadowSmp : sampler;

@group(2u) @binding(4u) var waterAtlas : texture_2d<f32>;

@group(2u) @binding(15u) var waterAtlasSmp : sampler;

@group(2u) @binding(5u) var objectWakeData : texture_2d<f32>;

@group(2u) @binding(6u) var objectWakeSmp : sampler;

@group(2u) @binding(7u) var stampField : texture_2d<f32>;

@group(2u) @binding(16u) var stampFieldSmp : sampler;

@group(2u) @binding(7u) var historyField : texture_2d<f32>;

@group(2u) @binding(17u) var historyFieldSmp : sampler;

@group(2u) @binding(8u) var sceneDepth : texture_2d<f32>;

@group(2u) @binding(18u) var sceneDepthSmp : sampler;

@group(2u) @binding(9u) var lightClusters : texture_2d<f32>;

@group(2u) @binding(19u) var lightClustersSmp : sampler;

@group(2u) @binding(10u) var nordicTile : texture_2d<f32>;

@group(2u) @binding(20u) var nordicTileSmp : sampler;

struct S {
  reflectionViewProjection : mat4x4<f32>,
  lightViewProjection : mat4x4<f32>,
  farLightViewProjection : mat4x4<f32>,
  objectColor : vec4<f32>,
  cameraPosition_crossingTime : vec4<f32>,
  sunDirection_waterShadowFloor : vec4<f32>,
  waterLight_glintSheen : vec4<f32>,
  glintColor_glintSparkle : vec4<f32>,
  highlightTint_windowLight : vec4<f32>,
  detailPhase_wakeAmp_surfScale : vec4<f32>,
  reflectionRipplePhase : vec4<f32>,
  wakeOffset_presScale_histGain : vec4<f32>,
  wavePatch : vec4<f32>,
  objectLives_reflTexel : vec4<f32>,
  stampRect : vec4<f32>,
  historyRect : vec4<f32>,
  historyDecode : vec4<f32>,
  sceneDepthParams : vec4<f32>,
  atlasRect : vec4<f32>,
  shoreFoam_gustOffset : vec4<f32>,
  squallWater : vec4<f32>,
  lightClusterLayout : vec4<f32>,
  nordicPhase : vec4<f32>,
  nordicOptions : vec4<f32>,
  flagsA : vec4<i32>,
  flagsB : vec4<i32>,
  flagsC : vec4<i32>,
  flagsD : vec4<i32>,
  flagsE : vec4<i32>,
  waveParameters : array<vec4<f32>, 10u>,
  radialOrigin : array<vec4<f32>, 4u>,
  radialMotion : array<vec4<f32>, 4u>,
  stormArea : vec4<f32>,
  stormPhase : vec4<f32>,
  stormMotion : vec4<f32>,
  vesselOrigin : vec4<f32>,
  vesselMotion : vec4<f32>,
  vesselShape : vec4<f32>,
  gustWaves : array<vec4<f32>, 4u>,
  glitterWaves : array<vec4<f32>, 5u>,
  terrainRect : vec4<f32>,
  coastRect : vec4<f32>,
  coastNodes : array<vec4<u32>, 288u>,
}

@group(3u) @binding(0u) var<uniform> WaterFsUniforms : S;

struct S_1 {
  playerWakeOrigins : array<vec4<f32>, 64u>,
  playerWakeParameters : array<vec4<f32>, 64u>,
}

@group(3u) @binding(1u) var<uniform> WaterFsLegacyWakes : S_1;

var<private> v : vec4<f32>;

fn main_inner(v_1 : vec3<f32>) {
  var v_2 : array<vec2<f32>, 4u>;
  var v_3 : array<f32, 4u>;
  var v_4 : array<f32, 4u>;
  let v_5 = v_1.xz;
  var v_6 : vec3<f32>;
  switch(0u) {
    default: {
      if ((WaterFsUniforms.flagsA.x == 2i)) {
        let v_7 = WaterFsUniforms.coastRect.z;
        var v_8 : vec2<f32>;
        var v_9 : vec2<f32>;
        var v_10 : vec2<f32>;
        if ((v_7 > 0.0f)) {
          let v_11 = clamp(((v_5 - WaterFsUniforms.coastRect.xy) * v_7), vec2<f32>(), vec2<f32>(46.99900054931640625f));
          let v_12 = vec2<u32>(v_11);
          let v_13 = fract(v_11);
          let v_14 = ((v_12.y * 48u) + v_12.x);
          let v_15 = (WaterFsUniforms.coastNodes[(v_14 / 8u)][((v_14 / 2u) % 4u)] >> ((16u * (v_14 % 2u)) & 31u));
          let v_16 = (vec2<f32>(f32((v_15 & 255u)), f32(((v_15 >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
          let v_17 = (v_12 + vec2<u32>(1u, 0u));
          let v_18 = ((v_17.y * 48u) + v_17.x);
          let v_19 = (WaterFsUniforms.coastNodes[(v_18 / 8u)][((v_18 / 2u) % 4u)] >> ((16u * (v_18 % 2u)) & 31u));
          let v_20 = (vec2<f32>(f32((v_19 & 255u)), f32(((v_19 >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
          let v_21 = (v_12 + vec2<u32>(0u, 1u));
          let v_22 = ((v_21.y * 48u) + v_21.x);
          let v_23 = (WaterFsUniforms.coastNodes[(v_22 / 8u)][((v_22 / 2u) % 4u)] >> ((16u * (v_22 % 2u)) & 31u));
          let v_24 = (vec2<f32>(f32((v_23 & 255u)), f32(((v_23 >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
          let v_25 = (v_12 + vec2<u32>(1u));
          let v_26 = ((v_25.y * 48u) + v_25.x);
          let v_27 = (WaterFsUniforms.coastNodes[(v_26 / 8u)][((v_26 / 2u) % 4u)] >> ((16u * (v_26 % 2u)) & 31u));
          let v_28 = (vec2<f32>(f32((v_27 & 255u)), f32(((v_27 >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
          let v_29 = v_13.x;
          let v_30 = vec2<f32>(v_29, v_29);
          let v_31 = v_13.y;
          let v_32 = vec2<f32>(v_31, v_31);
          let v_33 = mix(mix(v_16, v_20, v_30), mix(v_24, v_28, v_30), v_32);
          let v_34 = (mix((v_20 - v_16), (v_28 - v_24), v_32) * v_7);
          v_8 = (mix((v_24 - v_16), (v_28 - v_20), v_30) * v_7);
          v_9 = v_34;
          v_10 = v_33;
        } else {
          v_8 = vec2<f32>();
          v_9 = vec2<f32>();
          v_10 = vec2<f32>(1.0f, 0.0f);
        }
        let v_35 = v_10;
        let v_36 = v_9;
        let v_37 = v_8;
        let v_38 = WaterFsUniforms.waveParameters[0i];
        let v_39 = normalize(v_38.xy);
        let v_40 = v_35.y;
        let v_41 = (v_5 + (v_39 * v_40));
        var v_42 : vec3<f32>;
        {
          var v_43 : vec3<f32>;
          v_43 = vec3<f32>();
          var v_44 : i32;
          v_44 = 0i;
          loop {
            let v_45 = v_44;
            let v_46 = v_43;
            if ((v_45 < 10i)) {
              continue;
            } else {
              v_42 = v_46;
              break;
            }

            continuing {
              let v_47 = WaterFsUniforms.waveParameters[v_45];
              let v_48 = v_47.xy;
              let v_49 = (dot(v_48, v_41) - v_47.w);
              let v_50 = sin(v_49);
              let v_51 = v_47.z;
              let v_52 = (length(v_48) * v_51);
              let v_53 = (v_48 * ((v_51 * cos(v_49)) * (1.0f + ((2.0f * v_52) * v_50))));
              v_43 = (v_46 + vec3<f32>((v_51 * (v_50 + (v_52 * ((v_50 * v_50) - 0.5f)))), v_53.x, v_53.y));
              v_44 = (v_45 + 1i);
            }
          }
        }
        let v_54 = v_42;
        let v_55 = vec2<f32>(v_36.y, v_37.y);
        let v_56 = v_54.yz;
        let v_57 = v_35.x;
        let v_58 = vec2<f32>(v_36.x, v_37.x);
        let v_59 = ((((v_56 + (v_55 * dot(v_56, v_39)))).xy * v_57) + (v_58 * v_54.x));
        let v_60 = clamp(((v_57 - 0.20000000298023223877f) * 2.08333325386047363281f), 0.0f, 1.0f);
        let v_61 = ((v_60 * v_60) * (3.0f - (2.0f * v_60)));
        var v_62 : bool;
        if ((v_60 > 0.0f)) {
          v_62 = (v_60 < 1.0f);
        } else {
          v_62 = false;
        }
        var v_63 : f32;
        if (v_62) {
          v_63 = (((6.0f * v_60) * (1.0f - v_60)) * 2.08333325386047363281f);
        } else {
          v_63 = 0.0f;
        }
        let v_64 = v_63;
        let v_65 = clamp((v_40 * 0.40000000596046447754f), 0.0f, 1.0f);
        let v_66 = ((v_65 * v_65) * (3.0f - (2.0f * v_65)));
        var v_67 : bool;
        if ((v_65 > 0.0f)) {
          v_67 = (v_65 < 1.0f);
        } else {
          v_67 = false;
        }
        var v_68 : f32;
        if (v_67) {
          v_68 = (((6.0f * v_65) * (1.0f - v_65)) * 0.40000000596046447754f);
        } else {
          v_68 = 0.0f;
        }
        let v_69 = v_68;
        let v_70 = (v_61 * v_66);
        var v_71 : vec3<f32>;
        if ((v_70 > 0.0f)) {
          let v_72 = vec2<f32>((-1.0f * v_38.x), (-1.0f * v_38.y));
          let v_73 = (v_38.z * 0.18000000715255737305f);
          let v_74 = ((dot(v_72, v_41) - v_38.w) + 1.10000002384185791016f);
          let v_75 = (v_73 * sin(v_74));
          let v_76 = (v_72 * (v_73 * cos(v_74)));
          let v_77 = WaterFsUniforms.waveParameters[3i];
          let v_78 = v_77.x;
          let v_79 = v_77.y;
          let v_80 = vec2<f32>(((-0.92718398571014404297f * v_78) - (0.37460699677467346191f * v_79)), ((0.37460699677467346191f * v_78) + (-0.92718398571014404297f * v_79)));
          let v_81 = (v_77.z * 0.28000000119209289551f);
          let v_82 = ((dot(v_80, v_41) - v_77.w) + 2.5f);
          let v_83 = (v_81 * sin(v_82));
          let v_84 = (v_80 * (v_81 * cos(v_82)));
          let v_85 = WaterFsUniforms.waveParameters[5i];
          let v_86 = v_85.x;
          let v_87 = v_85.y;
          let v_88 = vec2<f32>(((-0.90630799531936645508f * v_86) - (-0.42261800169944763184f * v_87)), ((-0.42261800169944763184f * v_86) + (-0.90630799531936645508f * v_87)));
          let v_89 = (v_85.z * 0.37999999523162841797f);
          let v_90 = ((dot(v_88, v_41) - v_85.w) + 4.0f);
          let v_91 = (v_89 * sin(v_90));
          let v_92 = (v_88 * (v_89 * cos(v_90)));
          let v_93 = WaterFsUniforms.waveParameters[7i];
          let v_94 = v_93.x;
          let v_95 = v_93.y;
          let v_96 = vec2<f32>(((-0.97029602527618408203f * v_94) - (0.24192200601100921631f * v_95)), ((0.24192200601100921631f * v_94) + (-0.97029602527618408203f * v_95)));
          let v_97 = (v_93.z * 0.55000001192092895508f);
          let v_98 = ((dot(v_96, v_41) - v_93.w) + 0.69999998807907104492f);
          let v_99 = (v_97 * sin(v_98));
          let v_100 = (v_96 * (v_97 * cos(v_98)));
          let v_101 = (((vec3<f32>(v_75, v_76.x, v_76.y) + vec3<f32>(v_83, v_84.x, v_84.y)) + vec3<f32>(v_91, v_92.x, v_92.y)) + vec3<f32>(v_99, v_100.x, v_100.y));
          let v_102 = v_101.yz;
          v_71 = vec3<f32>(v_54.x, ((v_59.xy + ((((v_102 + (v_55 * dot(v_102, v_39)))).xy * v_70) + (((v_58 * (v_64 * v_66)) + (v_55 * (v_61 * v_69))) * v_101.x)))).xy);
        } else {
          v_71 = vec3<f32>(v_54.x, v_59.xy);
        }
        v_6 = v_71;
        break;
      }
      var v_103 : vec3<f32>;
      {
        var v_104 : vec3<f32>;
        v_104 = vec3<f32>();
        var v_105 : i32;
        v_105 = 0i;
        loop {
          var v_106 : vec3<f32>;
          let v_107 = v_105;
          let v_108 = v_104;
          if ((v_107 < 3i)) {
            let v_109 = WaterFsUniforms.waveParameters[v_107];
            var v_110 : f32;
            if ((WaterFsUniforms.flagsA.z != 0i)) {
              v_110 = 1.0f;
            } else {
              v_110 = 1.0f;
            }
            let v_111 = v_110;
            let v_112 = v_109.xy;
            let v_113 = (v_112 * ((v_109.z * cos((dot(v_112, v_5) - v_109.w))) * v_111));
            v_106 = (v_108 + vec3<f32>(0.0f, v_113.x, v_113.y));
            continue;
          } else {
            v_103 = v_108;
            break;
          }

          continuing {
            v_104 = v_106;
            v_105 = (v_107 + 1i);
          }
        }
      }
      v_6 = v_103;
    }
  }
  let v_114 = v_6.yz;
  let v_115 = WaterFsUniforms.cameraPosition_crossingTime.w;
  var v_116 : vec3<f32>;
  switch(0u) {
    default: {
      let v_117 = (v_5 - WaterFsUniforms.wakeOffset_presScale_histGain.xy);
      let v_118 = (24.0f - v_117.x);
      let v_119 = (v_118 * 0.25f);
      let v_120 = (v_115 - v_119);
      let v_121 = WaterFsUniforms.detailPhase_wakeAmp_surfScale.z;
      var v_122 : bool;
      if (!((v_121 == 0.0f))) {
        v_122 = (v_119 <= 0.0f);
      } else {
        v_122 = true;
      }
      var v_123 : bool;
      if (!(v_122)) {
        v_123 = (v_119 >= 12.0f);
      } else {
        v_123 = true;
      }
      var v_124 : bool;
      if (!(v_123)) {
        v_124 = (v_120 <= 0.0f);
      } else {
        v_124 = true;
      }
      var v_125 : bool;
      if (!(v_124)) {
        v_125 = (v_120 >= 12.0f);
      } else {
        v_125 = true;
      }
      if (v_125) {
        v_116 = vec3<f32>();
        break;
      }
      let v_126 = (v_117.y + 8.0f);
      let v_127 = sqrt(((v_126 * v_126) + 0.25f));
      let v_128 = (v_127 - (2.40000009536743164062f * v_120));
      if ((abs(v_128) >= 5.0f)) {
        v_116 = vec3<f32>();
        break;
      }
      let v_129 = (1.0f - ((v_128 * v_128) * 0.03999999910593032837f));
      let v_130 = (1.04719758033752441406f * v_128);
      let v_131 = sin(v_130);
      let v_132 = (((v_131 * v_129) * v_129) * v_129);
      let v_133 = (v_129 * (v_129 * (((1.04719758033752441406f * cos(v_130)) * v_129) - (((v_131 * 6.0f) * v_128) * 0.03999999910593032837f))));
      let v_134 = sin((v_118 * 0.06544984877109527588f));
      let v_135 = sin((v_120 * 0.26179939508438110352f));
      let v_136 = (v_134 * v_134);
      let v_137 = (v_135 * v_135);
      let v_138 = (0.26179939508438110352f * sin((v_118 * 0.13089969754219055176f)));
      let v_139 = (v_136 * v_137);
      let v_140 = (v_139 * v_133);
      v_116 = (vec3<f32>((v_139 * v_132), (((((v_138 * v_137) - (v_136 * (0.26179939508438110352f * sin((v_120 * 0.52359879016876220703f))))) * v_132) + (v_140 * 2.40000009536743164062f)) * -0.25f), ((v_140 * v_126) / v_127)) * v_121);
    }
  }
  let v_141 = v_116;
  var v_142 : vec3<f32>;
  switch(0u) {
    default: {
      if ((WaterFsUniforms.flagsD.x != 0i)) {
        var v_143 : vec3<f32>;
        switch(0u) {
          default: {
            let v_144 = textureDimensions(objectWakeData, 0i);
            let v_145 = vec2<f32>(f32(v_144.x), f32(v_144.y));
            if ((WaterFsUniforms.flagsD.w != 0i)) {
              let v_146 = ((v_5 - WaterFsUniforms.stampRect.xy) * WaterFsUniforms.stampRect.z);
              let v_147 = v_146.x;
              let v_148 = WaterFsUniforms.stampRect.w;
              var v_149 : bool;
              if ((v_147 >= v_148)) {
                v_149 = (v_146.y >= v_148);
              } else {
                v_149 = false;
              }
              var v_150 : bool;
              if (v_149) {
                v_150 = (v_147 <= (1.0f - v_148));
              } else {
                v_150 = false;
              }
              var v_151 : bool;
              if (v_150) {
                v_151 = (v_146.y <= (1.0f - v_148));
              } else {
                v_151 = false;
              }
              if (v_151) {
                v_143 = textureSampleLevel(stampField, stampFieldSmp, v_146, 0.0f).xyz;
                break;
              }
              let v_152 = WaterFsUniforms.flagsE.x;
              var v_153 : vec3<f32>;
              {
                var v_154 : vec3<f32>;
                v_154 = vec3<f32>();
                var v_155 : i32;
                v_155 = 0i;
                loop {
                  var v_156 : vec3<f32>;
                  let v_157 = v_155;
                  let v_158 = v_154;
                  if ((v_157 < 256i)) {
                    if ((v_157 >= v_152)) {
                      v_153 = v_158;
                      break;
                    }
                    let v_159 = i32((textureSampleLevel(objectWakeData, objectWakeSmp, ((vec2<f32>(f32(v_157), 2.0f) + vec2<f32>(0.5f)) / v_145), 0.0f).x + 0.5f));
                    let v_160 = f32(v_159);
                    let v_161 = textureSampleLevel(objectWakeData, objectWakeSmp, ((vec2<f32>(v_160, 0.0f) + vec2<f32>(0.5f)) / v_145), 0.0f);
                    let v_162 = textureSampleLevel(objectWakeData, objectWakeSmp, ((vec2<f32>(v_160, 1.0f) + vec2<f32>(0.5f)) / v_145), 0.0f);
                    var v_163 : bool;
                    if ((v_159 >= WaterFsUniforms.flagsD.z)) {
                      v_163 = (WaterFsUniforms.objectLives_reflTexel.y > 0.0f);
                    } else {
                      v_163 = false;
                    }
                    var v_164 : f32;
                    if (v_163) {
                      v_164 = WaterFsUniforms.objectLives_reflTexel.y;
                    } else {
                      v_164 = WaterFsUniforms.objectLives_reflTexel.x;
                    }
                    let v_165 = v_164;
                    var v_166 : vec3<f32>;
                    switch(0u) {
                      default: {
                        let v_167 = (v_5 - v_161.xy);
                        let v_168 = v_161.zw;
                        let v_169 = dot(v_167, v_168);
                        let v_170 = v_162.x;
                        if ((abs(v_169) >= v_170)) {
                          v_166 = vec3<f32>();
                          break;
                        }
                        let v_171 = vec2<f32>(-(v_161.w), v_161.z);
                        let v_172 = dot(v_167, v_171);
                        let v_173 = sqrt(((v_172 * v_172) + 0.25f));
                        let v_174 = v_162.y;
                        let v_175 = v_162.w;
                        let v_176 = (v_174 - (v_169 * v_175));
                        let v_177 = ((v_173 - 0.89999997615814208984f) - (2.40000009536743164062f * v_176));
                        var v_178 : bool;
                        if (!((v_177 <= -7.0f))) {
                          v_178 = (v_177 >= 2.0f);
                        } else {
                          v_178 = true;
                        }
                        if (v_178) {
                          v_166 = vec3<f32>();
                          break;
                        }
                        let v_179 = (0.25f + (0.25f * step(0.0f, v_177)));
                        let v_180 = max(0.0f, (1.0f - (((v_177 * v_177) * v_179) * v_179)));
                        let v_181 = (v_177 + 4.5f);
                        let v_182 = max(0.0f, (1.0f - ((v_181 * v_181) * 0.15999999642372131348f)));
                        let v_183 = (((v_180 * v_180) * v_180) - (((0.28000000119209289551f * v_182) * v_182) * v_182));
                        let v_184 = clamp((v_176 * 1.53846156597137451172f), 0.0f, 1.0f);
                        let v_185 = (0.25f * v_165);
                        let v_186 = clamp(((v_176 - ((0.75f * v_165) - (v_170 * v_175))) / v_185), 0.0f, 1.0f);
                        let v_187 = ((v_184 * v_184) * (3.0f - (2.0f * v_184)));
                        let v_188 = (1.0f - ((v_186 * v_186) * (3.0f - (2.0f * v_186))));
                        let v_189 = smoothstep(0.0f, 0.30000001192092895508f, v_174);
                        let v_190 = ((v_189 * v_187) * v_188);
                        let v_191 = (1.57079637050628662109f * (v_169 / v_170));
                        let v_192 = cos(v_191);
                        let v_193 = (v_192 * v_192);
                        let v_194 = ((((v_168 * ((((-3.14159274101257324219f / v_170) * v_192) * sin(v_191)) * v_183)) + (((v_171 * (v_172 / v_173)) + (v_168 * (2.40000009536743164062f * v_175))) * (v_193 * ((((((-6.0f * v_177) * v_179) * v_179) * v_180) * v_180) + (((v_181 * 0.26879999041557312012f) * v_182) * v_182))))) * v_190) - (v_168 * (((v_175 * v_193) * v_183) * (v_189 * (((((6.0f * v_184) * (1.0f - v_184)) * 1.53846156597137451172f) * v_188) - ((((v_187 * 6.0f) * v_186) * (1.0f - v_186)) / v_185))))));
                        v_166 = (vec3<f32>(((v_190 * v_193) * v_183), v_194.x, v_194.y) * v_162.z);
                      }
                    }
                    v_156 = (v_158 + v_166);
                    continue;
                  } else {
                    v_153 = v_158;
                    break;
                  }

                  continuing {
                    v_154 = v_156;
                    v_155 = (v_157 + 1i);
                  }
                }
              }
              v_143 = v_153;
              break;
            }
            let v_195 = WaterFsUniforms.flagsD.y;
            var v_196 : vec3<f32>;
            {
              var v_197 : vec3<f32>;
              v_197 = vec3<f32>();
              var v_198 : i32;
              v_198 = 0i;
              loop {
                var v_199 : vec3<f32>;
                let v_200 = v_198;
                let v_201 = v_197;
                if ((v_200 < 256i)) {
                  if ((v_200 >= v_195)) {
                    v_196 = v_201;
                    break;
                  }
                  let v_202 = f32(v_200);
                  let v_203 = textureSampleLevel(objectWakeData, objectWakeSmp, ((vec2<f32>(v_202, 0.0f) + vec2<f32>(0.5f)) / v_145), 0.0f);
                  let v_204 = textureSampleLevel(objectWakeData, objectWakeSmp, ((vec2<f32>(v_202, 1.0f) + vec2<f32>(0.5f)) / v_145), 0.0f);
                  var v_205 : bool;
                  if ((v_200 >= WaterFsUniforms.flagsD.z)) {
                    v_205 = (WaterFsUniforms.objectLives_reflTexel.y > 0.0f);
                  } else {
                    v_205 = false;
                  }
                  var v_206 : f32;
                  if (v_205) {
                    v_206 = WaterFsUniforms.objectLives_reflTexel.y;
                  } else {
                    v_206 = WaterFsUniforms.objectLives_reflTexel.x;
                  }
                  let v_207 = v_206;
                  var v_208 : vec3<f32>;
                  switch(0u) {
                    default: {
                      let v_209 = (v_5 - v_203.xy);
                      let v_210 = v_203.zw;
                      let v_211 = dot(v_209, v_210);
                      let v_212 = v_204.x;
                      if ((abs(v_211) >= v_212)) {
                        v_208 = vec3<f32>();
                        break;
                      }
                      let v_213 = vec2<f32>(-(v_203.w), v_203.z);
                      let v_214 = dot(v_209, v_213);
                      let v_215 = sqrt(((v_214 * v_214) + 0.25f));
                      let v_216 = v_204.y;
                      let v_217 = v_204.w;
                      let v_218 = (v_216 - (v_211 * v_217));
                      let v_219 = ((v_215 - 0.89999997615814208984f) - (2.40000009536743164062f * v_218));
                      var v_220 : bool;
                      if (!((v_219 <= -7.0f))) {
                        v_220 = (v_219 >= 2.0f);
                      } else {
                        v_220 = true;
                      }
                      if (v_220) {
                        v_208 = vec3<f32>();
                        break;
                      }
                      let v_221 = (0.25f + (0.25f * step(0.0f, v_219)));
                      let v_222 = max(0.0f, (1.0f - (((v_219 * v_219) * v_221) * v_221)));
                      let v_223 = (v_219 + 4.5f);
                      let v_224 = max(0.0f, (1.0f - ((v_223 * v_223) * 0.15999999642372131348f)));
                      let v_225 = (((v_222 * v_222) * v_222) - (((0.28000000119209289551f * v_224) * v_224) * v_224));
                      let v_226 = clamp((v_218 * 1.53846156597137451172f), 0.0f, 1.0f);
                      let v_227 = (0.25f * v_207);
                      let v_228 = clamp(((v_218 - ((0.75f * v_207) - (v_212 * v_217))) / v_227), 0.0f, 1.0f);
                      let v_229 = ((v_226 * v_226) * (3.0f - (2.0f * v_226)));
                      let v_230 = (1.0f - ((v_228 * v_228) * (3.0f - (2.0f * v_228))));
                      let v_231 = smoothstep(0.0f, 0.30000001192092895508f, v_216);
                      let v_232 = ((v_231 * v_229) * v_230);
                      let v_233 = (1.57079637050628662109f * (v_211 / v_212));
                      let v_234 = cos(v_233);
                      let v_235 = (v_234 * v_234);
                      let v_236 = ((((v_210 * ((((-3.14159274101257324219f / v_212) * v_234) * sin(v_233)) * v_225)) + (((v_213 * (v_214 / v_215)) + (v_210 * (2.40000009536743164062f * v_217))) * (v_235 * ((((((-6.0f * v_219) * v_221) * v_221) * v_222) * v_222) + (((v_223 * 0.26879999041557312012f) * v_224) * v_224))))) * v_232) - (v_210 * (((v_217 * v_235) * v_225) * (v_231 * (((((6.0f * v_226) * (1.0f - v_226)) * 1.53846156597137451172f) * v_230) - ((((v_229 * 6.0f) * v_228) * (1.0f - v_228)) / v_227))))));
                      v_208 = (vec3<f32>(((v_232 * v_235) * v_225), v_236.x, v_236.y) * v_204.z);
                    }
                  }
                  v_199 = (v_201 + v_208);
                  continue;
                } else {
                  v_196 = v_201;
                  break;
                }

                continuing {
                  v_197 = v_199;
                  v_198 = (v_200 + 1i);
                }
              }
            }
            v_143 = v_196;
          }
        }
        v_142 = v_143;
        break;
      }
      let v_237 = min(WaterFsUniforms.flagsD.y, 64i);
      var v_238 : f32;
      var v_239 : f32;
      var v_240 : vec2<f32>;
      var v_241 : vec2<f32>;
      {
        var v_242 : f32;
        v_242 = 0.0f;
        var v_243 : vec2<f32>;
        v_243 = vec2<f32>();
        var v_244 : vec2<f32>;
        v_244 = vec2<f32>();
        var v_245 : f32;
        v_245 = 0.0f;
        var v_246 : i32;
        v_246 = 0i;
        loop {
          var v_247 : f32;
          var v_248 : vec2<f32>;
          var v_249 : vec2<f32>;
          var v_250 : f32;
          let v_251 = v_246;
          let v_252 = v_245;
          let v_253 = v_244;
          let v_254 = v_243;
          let v_255 = v_242;
          if ((v_251 < v_237)) {
            let v_256 = WaterFsLegacyWakes.playerWakeOrigins[v_251];
            let v_257 = WaterFsLegacyWakes.playerWakeParameters[v_251];
            let v_258 = (v_5 - v_256.xy);
            let v_259 = v_256.zw;
            let v_260 = vec2<f32>(-(v_256.w), v_256.z);
            let v_261 = dot(v_258, v_259);
            let v_262 = v_257.x;
            if ((abs(v_261) >= v_262)) {
              v_247 = v_255;
              v_248 = v_254;
              v_249 = v_253;
              v_250 = v_252;
              continue;
            }
            let v_263 = v_257.w;
            let v_264 = (v_257.y - (v_261 * v_263));
            var v_265 : bool;
            if (!((v_264 <= 0.40000000596046447754f))) {
              v_265 = (v_264 >= 20.0f);
            } else {
              v_265 = true;
            }
            if (v_265) {
              v_247 = v_255;
              v_248 = v_254;
              v_249 = v_253;
              v_250 = v_252;
              continue;
            }
            let v_266 = dot(v_258, v_260);
            let v_267 = sqrt(((v_266 * v_266) + 0.25f));
            let v_268 = ((v_267 - 0.89999997615814208984f) - (1.60000002384185791016f * v_264));
            if ((abs(v_268) >= 4.5f)) {
              v_247 = v_255;
              v_248 = v_254;
              v_249 = v_253;
              v_250 = v_252;
              continue;
            }
            let v_269 = (v_262 * v_262);
            let v_270 = (1.0f - ((v_261 * v_261) / v_269));
            let v_271 = (1.0f - ((v_268 * v_268) * 0.04938271641731262207f));
            let v_272 = ((v_270 * v_270) * v_270);
            let v_273 = ((v_271 * v_271) * v_271);
            let v_274 = (-(v_259) * v_263);
            let v_275 = ((v_260 * (v_266 / v_267)) - (v_274 * 1.60000002384185791016f));
            let v_276 = (v_272 * v_273);
            let v_277 = ((v_259 * (((((-6.0f * v_261) / v_269) * v_270) * v_270) * v_273)) + (v_275 * (v_272 * (((v_268 * -0.29629629850387573242f) * v_271) * v_271))));
            let v_278 = clamp((v_264 - 0.40000000596046447754f), 0.0f, 1.0f);
            let v_279 = clamp(((v_264 - 14.0f) * 0.16666667163372039795f), 0.0f, 1.0f);
            let v_280 = ((v_278 * v_278) * (3.0f - (2.0f * v_278)));
            let v_281 = (1.0f - ((v_279 * v_279) * (3.0f - (2.0f * v_279))));
            let v_282 = (v_280 * v_281);
            let v_283 = (1.04719758033752441406f * (v_268 - (1.39999997615814208984f * v_264)));
            let v_284 = sin(v_283);
            let v_285 = v_257.z;
            let v_286 = ((v_285 * v_282) * v_284);
            let v_287 = (v_253 + ((v_277 * v_286) + ((((v_274 * (((((6.0f * v_278) * (1.0f - v_278)) * v_281) - ((v_280 * v_279) * (1.0f - v_279))) * v_284)) + ((v_275 - (v_274 * 1.39999997615814208984f)) * (v_282 * (1.04719758033752441406f * cos(v_283))))) * v_285) * v_276)));
            v_247 = (v_255 + (v_276 * v_286));
            v_248 = (v_254 + v_277);
            v_249 = v_287;
            v_250 = (v_252 + v_276);
            continue;
          } else {
            v_238 = v_252;
            v_239 = v_255;
            v_240 = v_254;
            v_241 = v_253;
            break;
          }

          continuing {
            let v_288 = v_250;
            let v_289 = v_249;
            let v_290 = v_248;
            v_242 = v_247;
            v_243 = v_290;
            v_244 = v_289;
            v_245 = v_288;
            v_246 = (v_251 + 1i);
          }
        }
      }
      let v_291 = v_241;
      let v_292 = v_240;
      let v_293 = v_239;
      let v_294 = v_238;
      let v_295 = (1.0f + (v_294 * v_294));
      let v_296 = sqrt(v_295);
      let v_297 = (v_291 - (v_292 * ((v_293 * v_294) / v_295)));
      v_142 = (vec3<f32>(v_293, v_297.x, v_297.y) / vec3<f32>(v_296, v_296, v_296));
    }
  }
  let v_298 = (v_141 + v_142);
  var v_299 : vec4<f32>;
  switch(0u) {
    default: {
      let v_300 = WaterFsUniforms.vesselShape.x;
      var v_301 : bool;
      if (!((v_300 < 0.0f))) {
        v_301 = (WaterFsUniforms.vesselMotion.y <= 0.0f);
      } else {
        v_301 = true;
      }
      if (v_301) {
        v_299 = vec4<f32>();
        break;
      }
      let v_302 = WaterFsUniforms.vesselOrigin;
      let v_303 = (v_5 - v_302.xy);
      let v_304 = vec2<f32>(-(WaterFsUniforms.vesselOrigin.w), WaterFsUniforms.vesselOrigin.z);
      let v_305 = v_302.zw;
      let v_306 = dot(v_303, v_305);
      let v_307 = WaterFsUniforms.vesselMotion.x;
      let v_308 = (v_306 / v_307);
      let v_309 = (v_300 - v_308);
      var v_310 : bool;
      if (!((v_308 <= 0.0f))) {
        v_310 = (v_308 >= WaterFsUniforms.vesselMotion.z);
      } else {
        v_310 = true;
      }
      var v_311 : bool;
      if (!(v_310)) {
        v_311 = (v_309 <= 0.0f);
      } else {
        v_311 = true;
      }
      var v_312 : bool;
      if (!(v_311)) {
        v_312 = (v_309 >= WaterFsUniforms.vesselMotion.w);
      } else {
        v_312 = true;
      }
      if (v_312) {
        v_299 = vec4<f32>();
        break;
      }
      let v_313 = dot(v_303, v_304);
      let v_314 = sqrt(((v_313 * v_313) + 4.0f));
      let v_315 = WaterFsUniforms.vesselShape.z;
      let v_316 = (v_314 - (v_315 * v_309));
      let v_317 = abs(v_316);
      let v_318 = WaterFsUniforms.vesselShape.w;
      if ((v_317 >= v_318)) {
        v_299 = vec4<f32>();
        break;
      }
      let v_319 = WaterFsUniforms.vesselShape.y;
      let v_320 = (v_318 * v_318);
      let v_321 = (1.0f - ((v_316 * v_316) / v_320));
      let v_322 = ((6.28318548202514648438f / v_319) * v_316);
      let v_323 = cos(v_322);
      let v_324 = (((v_323 * v_321) * v_321) * v_321);
      let v_325 = (v_321 * (v_321 * ((((-6.28318548202514648438f / v_319) * sin(v_322)) * v_321) - (((v_323 * 6.0f) * v_316) / v_320))));
      let v_326 = WaterFsUniforms.vesselMotion.z;
      let v_327 = sin(((3.14159274101257324219f * v_308) / v_326));
      let v_328 = WaterFsUniforms.vesselMotion.w;
      let v_329 = sin(((3.14159274101257324219f * v_309) / v_328));
      let v_330 = (v_327 * v_327);
      let v_331 = (v_329 * v_329);
      let v_332 = ((3.14159274101257324219f / v_326) * sin(((6.28318548202514648438f * v_308) / v_326)));
      let v_333 = (v_330 * v_331);
      let v_334 = (v_333 * v_325);
      let v_335 = ((v_305 * (((((v_332 * v_331) - (v_330 * ((3.14159274101257324219f / v_328) * sin(((6.28318548202514648438f * v_309) / v_328))))) * v_324) + (v_334 * v_315)) / v_307)) + (v_304 * ((v_334 * v_313) / v_314)));
      v_299 = (vec4<f32>((v_333 * v_324), v_335.x, v_335.y, 0.0f) * WaterFsUniforms.vesselMotion.y);
    }
  }
  let v_336 = (v_298 + v_299.xyz);
  var v_337 : vec4<f32>;
  switch(0u) {
    default: {
      let v_338 = WaterFsUniforms.stormArea.z;
      var v_339 : bool;
      if (!((v_338 <= 0.0f))) {
        v_339 = (WaterFsUniforms.stormArea.w <= 0.0f);
      } else {
        v_339 = true;
      }
      if (v_339) {
        v_337 = vec4<f32>();
        break;
      }
      let v_340 = (v_5 - WaterFsUniforms.stormArea.xy);
      let v_341 = (v_338 * v_338);
      let v_342 = (dot(v_340, v_340) / v_341);
      if ((v_342 >= 1.0f)) {
        v_337 = vec4<f32>();
        break;
      }
      let v_343 = (1.0f - v_342);
      let v_344 = ((v_343 * v_343) * v_343);
      v_2 = array<vec2<f32>, 4u>(vec2<f32>(-0.27000001072883605957f, -0.31999999284744262695f), vec2<f32>(-0.37999999523162841797f, -0.25999999046325683594f), vec2<f32>(-0.15999999642372131348f, -0.30000001192092895508f), vec2<f32>(-0.46999999880790710449f, -0.18000000715255737305f));
      v_3 = array<f32, 4u>(0.80000001192092895508f, 0.40000000596046447754f, 0.21999999880790710449f, 0.11999999731779098511f);
      v_4 = array<f32, 4u>(0.0f, 1.10000002384185791016f, 2.70000004768371582031f, 4.19999980926513671875f);
      let v_345 = (dot(v_340, vec2<f32>(-0.01300000026822090149f, 0.01700000092387199402f)) - WaterFsUniforms.stormMotion.z);
      var v_346 : vec4<f32>;
      {
        var v_347 : vec4<f32>;
        v_347 = vec4<f32>();
        var v_348 : i32;
        v_348 = 0i;
        loop {
          let v_349 = v_348;
          let v_350 = v_347;
          if ((v_349 < 4i)) {
            continue;
          } else {
            v_346 = v_350;
            break;
          }

          continuing {
            let v_351 = &(v_4[v_349]);
            let v_352 = (v_345 + (*(v_351) * 0.73000001907348632812f));
            let v_353 = (0.85000002384185791016f * cos(v_352));
            let v_354 = &(v_2[v_349]);
            let v_355 = (((dot(v_340, *(v_354)) + (0.85000002384185791016f * sin(v_352))) + *(v_351)) - WaterFsUniforms.stormPhase[v_349]);
            let v_356 = (WaterFsUniforms.stormArea.w * v_3[v_349]);
            let v_357 = ((2.0f * v_355) + 0.40000000596046447754f);
            let v_358 = (v_356 * (sin(v_355) + (0.11999999731779098511f * sin(v_357))));
            let v_359 = (v_356 * (cos(v_355) + (0.23999999463558197021f * cos(v_357))));
            let v_360 = ((((v_340 * ((-6.0f * v_343) * v_343)) / vec2<f32>(v_341, v_341)) * v_358) + ((*(v_354) + (vec2<f32>(-0.01300000026822090149f, 0.01700000092387199402f) * v_353)) * (v_344 * v_359)));
            v_347 = (v_350 + vec4<f32>((v_344 * v_358), v_360.x, v_360.y, 0.0f));
            v_348 = (v_349 + 1i);
          }
        }
      }
      v_337 = v_346;
    }
  }
  let v_361 = (v_336 + v_337.xyz);
  var v_362 : vec4<f32>;
  {
    var v_363 : vec4<f32>;
    v_363 = vec4<f32>();
    var v_364 : i32;
    v_364 = 0i;
    loop {
      var v_365 : vec4<f32>;
      let v_366 = v_364;
      let v_367 = v_363;
      if ((v_366 < 4i)) {
        let v_368 = WaterFsUniforms.radialOrigin[v_366];
        let v_369 = v_368.w;
        if ((v_369 <= 0.0f)) {
          v_365 = v_367;
          continue;
        }
        let v_370 = (v_5 - v_368.xy);
        let v_371 = length(v_370);
        let v_372 = v_368.z;
        let v_373 = (v_371 - v_372);
        let v_374 = (v_373 * 0.5f);
        if ((abs(v_374) >= 1.0f)) {
          v_365 = v_367;
          continue;
        }
        let v_375 = (1.0f - (0.25f * (v_373 * v_373)));
        let v_376 = (1.0f - (v_372 / WaterFsUniforms.radialMotion[v_366].y));
        var v_377 : vec2<f32>;
        if ((v_371 > 0.00000999999974737875f)) {
          v_377 = ((v_370 * (((((-2.0f * v_369) * v_376) * v_376) * v_374) * v_375)) / vec2<f32>(v_371, v_371));
        } else {
          v_377 = vec2<f32>();
        }
        let v_378 = v_377;
        v_365 = (v_367 + vec4<f32>(((((v_369 * v_376) * v_376) * v_375) * v_375), v_378.x, v_378.y, 0.0f));
        continue;
      } else {
        v_362 = v_367;
        break;
      }

      continuing {
        v_363 = v_365;
        v_364 = (v_366 + 1i);
      }
    }
  }
  let v_379 = (v_361 + v_362.xyz);
  var v_380 : vec3<f32>;
  switch(0u) {
    default: {
      let v_381 = WaterFsUniforms.coastRect.z;
      if ((v_381 <= 0.0f)) {
        v_380 = vec3<f32>(1.0f, 0.0f, 0.0f);
        break;
      }
      var v_382 : vec2<f32>;
      var v_383 : vec2<f32>;
      var v_384 : vec2<f32>;
      if ((v_381 > 0.0f)) {
        let v_385 = clamp(((v_5 - WaterFsUniforms.coastRect.xy) * v_381), vec2<f32>(), vec2<f32>(46.99900054931640625f));
        let v_386 = vec2<u32>(v_385);
        let v_387 = fract(v_385);
        let v_388 = ((v_386.y * 48u) + v_386.x);
        let v_389 = (vec2<f32>(0.0f, f32((((WaterFsUniforms.coastNodes[(v_388 / 8u)][((v_388 / 2u) % 4u)] >> ((16u * (v_388 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
        let v_390 = (v_386 + vec2<u32>(1u, 0u));
        let v_391 = ((v_390.y * 48u) + v_390.x);
        let v_392 = (vec2<f32>(0.0f, f32((((WaterFsUniforms.coastNodes[(v_391 / 8u)][((v_391 / 2u) % 4u)] >> ((16u * (v_391 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
        let v_393 = (v_386 + vec2<u32>(0u, 1u));
        let v_394 = ((v_393.y * 48u) + v_393.x);
        let v_395 = (vec2<f32>(0.0f, f32((((WaterFsUniforms.coastNodes[(v_394 / 8u)][((v_394 / 2u) % 4u)] >> ((16u * (v_394 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
        let v_396 = (v_386 + vec2<u32>(1u));
        let v_397 = ((v_396.y * 48u) + v_396.x);
        let v_398 = (vec2<f32>(0.0f, f32((((WaterFsUniforms.coastNodes[(v_397 / 8u)][((v_397 / 2u) % 4u)] >> ((16u * (v_397 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
        let v_399 = v_387.x;
        let v_400 = vec2<f32>(v_399, v_399);
        let v_401 = v_387.y;
        let v_402 = vec2<f32>(v_401, v_401);
        let v_403 = mix(mix(v_389, v_392, v_400), mix(v_395, v_398, v_400), v_402);
        let v_404 = (mix((v_392 - v_389), (v_398 - v_395), v_402) * v_381);
        v_382 = (mix((v_395 - v_389), (v_398 - v_392), v_400) * v_381);
        v_383 = v_404;
        v_384 = v_403;
      } else {
        v_382 = vec2<f32>();
        v_383 = vec2<f32>();
        v_384 = vec2<f32>(1.0f, 0.0f);
      }
      let v_405 = v_384;
      let v_406 = v_383;
      let v_407 = v_382;
      let v_408 = clamp((4.0f * (1.0f - (v_405.y * 0.20000000298023223877f))), 0.0f, 1.0f);
      var v_409 : bool;
      if ((v_408 > 0.0f)) {
        v_409 = (v_408 < 1.0f);
      } else {
        v_409 = false;
      }
      var v_410 : f32;
      if (v_409) {
        v_410 = ((-4.80000019073486328125f * v_408) * (1.0f - v_408));
      } else {
        v_410 = 0.0f;
      }
      let v_411 = v_410;
      v_380 = vec3<f32>(((v_408 * v_408) * (3.0f - (2.0f * v_408))), (v_411 * v_406.y), (v_411 * v_407.y));
    }
  }
  let v_412 = v_380;
  let v_413 = (v_114 + ((v_379.yz * v_412.x) + (v_412.yz * v_379.x)));
  v = vec4<f32>(v_1.y, v_413.x, v_413.y, 1.0f);
}

@fragment
fn main(@location(2u) v_414 : vec3<f32>) -> @location(0u) vec4<f32> {
  main_inner(v_414);
  return v;
}
