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
        let v_38 = normalize(WaterFsUniforms.waveParameters[0i].xy);
        var v_39 : vec3<f32>;
        {
          var v_40 : vec3<f32>;
          v_40 = vec3<f32>();
          var v_41 : i32;
          v_41 = 0i;
          loop {
            let v_42 = v_41;
            let v_43 = v_40;
            if ((v_42 < 10i)) {
              continue;
            } else {
              v_39 = v_43;
              break;
            }

            continuing {
              let v_44 = WaterFsUniforms.waveParameters[v_42];
              let v_45 = v_44.xy;
              let v_46 = (dot(v_45, (v_5 + (v_38 * v_35.y))) - v_44.w);
              let v_47 = sin(v_46);
              let v_48 = v_44.z;
              let v_49 = (length(v_45) * v_48);
              let v_50 = (v_45 * ((v_48 * cos(v_46)) * (1.0f + ((2.0f * v_49) * v_47))));
              v_40 = (v_43 + vec3<f32>((v_48 * (v_47 + (v_49 * ((v_47 * v_47) - 0.5f)))), v_50.x, v_50.y));
              v_41 = (v_42 + 1i);
            }
          }
        }
        let v_51 = v_39;
        let v_52 = v_51.yz;
        v_6 = vec3<f32>(v_51.x, (((((v_52 + (vec2<f32>(v_36.y, v_37.y) * dot(v_52, v_38)))).xy * v_35.x) + (vec2<f32>(v_36.x, v_37.x) * v_51.x))).xy);
        break;
      }
      var v_53 : vec3<f32>;
      {
        var v_54 : vec3<f32>;
        v_54 = vec3<f32>();
        var v_55 : i32;
        v_55 = 0i;
        loop {
          var v_56 : vec3<f32>;
          let v_57 = v_55;
          let v_58 = v_54;
          if ((v_57 < 3i)) {
            let v_59 = WaterFsUniforms.waveParameters[v_57];
            var v_60 : f32;
            if ((WaterFsUniforms.flagsA.z != 0i)) {
              v_60 = 1.0f;
            } else {
              v_60 = 1.0f;
            }
            let v_61 = v_60;
            let v_62 = v_59.xy;
            let v_63 = (v_62 * ((v_59.z * cos((dot(v_62, v_5) - v_59.w))) * v_61));
            v_56 = (v_58 + vec3<f32>(0.0f, v_63.x, v_63.y));
            continue;
          } else {
            v_53 = v_58;
            break;
          }

          continuing {
            v_54 = v_56;
            v_55 = (v_57 + 1i);
          }
        }
      }
      v_6 = v_53;
    }
  }
  let v_64 = v_6.yz;
  let v_65 = WaterFsUniforms.cameraPosition_crossingTime.w;
  var v_66 : vec3<f32>;
  switch(0u) {
    default: {
      let v_67 = (v_5 - WaterFsUniforms.wakeOffset_presScale_histGain.xy);
      let v_68 = (24.0f - v_67.x);
      let v_69 = (v_68 * 0.25f);
      let v_70 = (v_65 - v_69);
      let v_71 = WaterFsUniforms.detailPhase_wakeAmp_surfScale.z;
      var v_72 : bool;
      if (!((v_71 == 0.0f))) {
        v_72 = (v_69 <= 0.0f);
      } else {
        v_72 = true;
      }
      var v_73 : bool;
      if (!(v_72)) {
        v_73 = (v_69 >= 12.0f);
      } else {
        v_73 = true;
      }
      var v_74 : bool;
      if (!(v_73)) {
        v_74 = (v_70 <= 0.0f);
      } else {
        v_74 = true;
      }
      var v_75 : bool;
      if (!(v_74)) {
        v_75 = (v_70 >= 12.0f);
      } else {
        v_75 = true;
      }
      if (v_75) {
        v_66 = vec3<f32>();
        break;
      }
      let v_76 = (v_67.y + 8.0f);
      let v_77 = sqrt(((v_76 * v_76) + 0.25f));
      let v_78 = (v_77 - (2.40000009536743164062f * v_70));
      if ((abs(v_78) >= 5.0f)) {
        v_66 = vec3<f32>();
        break;
      }
      let v_79 = (1.0f - ((v_78 * v_78) * 0.03999999910593032837f));
      let v_80 = (1.04719758033752441406f * v_78);
      let v_81 = sin(v_80);
      let v_82 = (((v_81 * v_79) * v_79) * v_79);
      let v_83 = (v_79 * (v_79 * (((1.04719758033752441406f * cos(v_80)) * v_79) - (((v_81 * 6.0f) * v_78) * 0.03999999910593032837f))));
      let v_84 = sin((v_68 * 0.06544984877109527588f));
      let v_85 = sin((v_70 * 0.26179939508438110352f));
      let v_86 = (v_84 * v_84);
      let v_87 = (v_85 * v_85);
      let v_88 = (0.26179939508438110352f * sin((v_68 * 0.13089969754219055176f)));
      let v_89 = (v_86 * v_87);
      let v_90 = (v_89 * v_83);
      v_66 = (vec3<f32>((v_89 * v_82), (((((v_88 * v_87) - (v_86 * (0.26179939508438110352f * sin((v_70 * 0.52359879016876220703f))))) * v_82) + (v_90 * 2.40000009536743164062f)) * -0.25f), ((v_90 * v_76) / v_77)) * v_71);
    }
  }
  let v_91 = v_66;
  var v_92 : vec3<f32>;
  switch(0u) {
    default: {
      if ((WaterFsUniforms.flagsD.x != 0i)) {
        var v_93 : vec3<f32>;
        switch(0u) {
          default: {
            let v_94 = textureDimensions(objectWakeData, 0i);
            let v_95 = vec2<f32>(f32(v_94.x), f32(v_94.y));
            if ((WaterFsUniforms.flagsD.w != 0i)) {
              let v_96 = ((v_5 - WaterFsUniforms.stampRect.xy) * WaterFsUniforms.stampRect.z);
              let v_97 = v_96.x;
              let v_98 = WaterFsUniforms.stampRect.w;
              var v_99 : bool;
              if ((v_97 >= v_98)) {
                v_99 = (v_96.y >= v_98);
              } else {
                v_99 = false;
              }
              var v_100 : bool;
              if (v_99) {
                v_100 = (v_97 <= (1.0f - v_98));
              } else {
                v_100 = false;
              }
              var v_101 : bool;
              if (v_100) {
                v_101 = (v_96.y <= (1.0f - v_98));
              } else {
                v_101 = false;
              }
              if (v_101) {
                v_93 = textureSampleLevel(stampField, stampFieldSmp, v_96, 0.0f).xyz;
                break;
              }
              let v_102 = WaterFsUniforms.flagsE.x;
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
                  if ((v_107 < 256i)) {
                    if ((v_107 >= v_102)) {
                      v_103 = v_108;
                      break;
                    }
                    let v_109 = i32((textureSampleLevel(objectWakeData, objectWakeSmp, ((vec2<f32>(f32(v_107), 2.0f) + vec2<f32>(0.5f)) / v_95), 0.0f).x + 0.5f));
                    let v_110 = f32(v_109);
                    let v_111 = textureSampleLevel(objectWakeData, objectWakeSmp, ((vec2<f32>(v_110, 0.0f) + vec2<f32>(0.5f)) / v_95), 0.0f);
                    let v_112 = textureSampleLevel(objectWakeData, objectWakeSmp, ((vec2<f32>(v_110, 1.0f) + vec2<f32>(0.5f)) / v_95), 0.0f);
                    var v_113 : bool;
                    if ((v_109 >= WaterFsUniforms.flagsD.z)) {
                      v_113 = (WaterFsUniforms.objectLives_reflTexel.y > 0.0f);
                    } else {
                      v_113 = false;
                    }
                    var v_114 : f32;
                    if (v_113) {
                      v_114 = WaterFsUniforms.objectLives_reflTexel.y;
                    } else {
                      v_114 = WaterFsUniforms.objectLives_reflTexel.x;
                    }
                    let v_115 = v_114;
                    var v_116 : vec3<f32>;
                    switch(0u) {
                      default: {
                        let v_117 = (v_5 - v_111.xy);
                        let v_118 = v_111.zw;
                        let v_119 = dot(v_117, v_118);
                        let v_120 = v_112.x;
                        if ((abs(v_119) >= v_120)) {
                          v_116 = vec3<f32>();
                          break;
                        }
                        let v_121 = vec2<f32>(-(v_111.w), v_111.z);
                        let v_122 = dot(v_117, v_121);
                        let v_123 = sqrt(((v_122 * v_122) + 0.25f));
                        let v_124 = v_112.y;
                        let v_125 = v_112.w;
                        let v_126 = (v_124 - (v_119 * v_125));
                        let v_127 = ((v_123 - 0.89999997615814208984f) - (2.40000009536743164062f * v_126));
                        var v_128 : bool;
                        if (!((v_127 <= -7.0f))) {
                          v_128 = (v_127 >= 2.0f);
                        } else {
                          v_128 = true;
                        }
                        if (v_128) {
                          v_116 = vec3<f32>();
                          break;
                        }
                        let v_129 = (0.25f + (0.25f * step(0.0f, v_127)));
                        let v_130 = max(0.0f, (1.0f - (((v_127 * v_127) * v_129) * v_129)));
                        let v_131 = (v_127 + 4.5f);
                        let v_132 = max(0.0f, (1.0f - ((v_131 * v_131) * 0.15999999642372131348f)));
                        let v_133 = (((v_130 * v_130) * v_130) - (((0.28000000119209289551f * v_132) * v_132) * v_132));
                        let v_134 = clamp((v_126 * 1.53846156597137451172f), 0.0f, 1.0f);
                        let v_135 = (0.25f * v_115);
                        let v_136 = clamp(((v_126 - ((0.75f * v_115) - (v_120 * v_125))) / v_135), 0.0f, 1.0f);
                        let v_137 = ((v_134 * v_134) * (3.0f - (2.0f * v_134)));
                        let v_138 = (1.0f - ((v_136 * v_136) * (3.0f - (2.0f * v_136))));
                        let v_139 = smoothstep(0.0f, 0.30000001192092895508f, v_124);
                        let v_140 = ((v_139 * v_137) * v_138);
                        let v_141 = (1.57079637050628662109f * (v_119 / v_120));
                        let v_142 = cos(v_141);
                        let v_143 = (v_142 * v_142);
                        let v_144 = ((((v_118 * ((((-3.14159274101257324219f / v_120) * v_142) * sin(v_141)) * v_133)) + (((v_121 * (v_122 / v_123)) + (v_118 * (2.40000009536743164062f * v_125))) * (v_143 * ((((((-6.0f * v_127) * v_129) * v_129) * v_130) * v_130) + (((v_131 * 0.26879999041557312012f) * v_132) * v_132))))) * v_140) - (v_118 * (((v_125 * v_143) * v_133) * (v_139 * (((((6.0f * v_134) * (1.0f - v_134)) * 1.53846156597137451172f) * v_138) - ((((v_137 * 6.0f) * v_136) * (1.0f - v_136)) / v_135))))));
                        v_116 = (vec3<f32>(((v_140 * v_143) * v_133), v_144.x, v_144.y) * v_112.z);
                      }
                    }
                    v_106 = (v_108 + v_116);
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
              v_93 = v_103;
              break;
            }
            let v_145 = WaterFsUniforms.flagsD.y;
            var v_146 : vec3<f32>;
            {
              var v_147 : vec3<f32>;
              v_147 = vec3<f32>();
              var v_148 : i32;
              v_148 = 0i;
              loop {
                var v_149 : vec3<f32>;
                let v_150 = v_148;
                let v_151 = v_147;
                if ((v_150 < 256i)) {
                  if ((v_150 >= v_145)) {
                    v_146 = v_151;
                    break;
                  }
                  let v_152 = f32(v_150);
                  let v_153 = textureSampleLevel(objectWakeData, objectWakeSmp, ((vec2<f32>(v_152, 0.0f) + vec2<f32>(0.5f)) / v_95), 0.0f);
                  let v_154 = textureSampleLevel(objectWakeData, objectWakeSmp, ((vec2<f32>(v_152, 1.0f) + vec2<f32>(0.5f)) / v_95), 0.0f);
                  var v_155 : bool;
                  if ((v_150 >= WaterFsUniforms.flagsD.z)) {
                    v_155 = (WaterFsUniforms.objectLives_reflTexel.y > 0.0f);
                  } else {
                    v_155 = false;
                  }
                  var v_156 : f32;
                  if (v_155) {
                    v_156 = WaterFsUniforms.objectLives_reflTexel.y;
                  } else {
                    v_156 = WaterFsUniforms.objectLives_reflTexel.x;
                  }
                  let v_157 = v_156;
                  var v_158 : vec3<f32>;
                  switch(0u) {
                    default: {
                      let v_159 = (v_5 - v_153.xy);
                      let v_160 = v_153.zw;
                      let v_161 = dot(v_159, v_160);
                      let v_162 = v_154.x;
                      if ((abs(v_161) >= v_162)) {
                        v_158 = vec3<f32>();
                        break;
                      }
                      let v_163 = vec2<f32>(-(v_153.w), v_153.z);
                      let v_164 = dot(v_159, v_163);
                      let v_165 = sqrt(((v_164 * v_164) + 0.25f));
                      let v_166 = v_154.y;
                      let v_167 = v_154.w;
                      let v_168 = (v_166 - (v_161 * v_167));
                      let v_169 = ((v_165 - 0.89999997615814208984f) - (2.40000009536743164062f * v_168));
                      var v_170 : bool;
                      if (!((v_169 <= -7.0f))) {
                        v_170 = (v_169 >= 2.0f);
                      } else {
                        v_170 = true;
                      }
                      if (v_170) {
                        v_158 = vec3<f32>();
                        break;
                      }
                      let v_171 = (0.25f + (0.25f * step(0.0f, v_169)));
                      let v_172 = max(0.0f, (1.0f - (((v_169 * v_169) * v_171) * v_171)));
                      let v_173 = (v_169 + 4.5f);
                      let v_174 = max(0.0f, (1.0f - ((v_173 * v_173) * 0.15999999642372131348f)));
                      let v_175 = (((v_172 * v_172) * v_172) - (((0.28000000119209289551f * v_174) * v_174) * v_174));
                      let v_176 = clamp((v_168 * 1.53846156597137451172f), 0.0f, 1.0f);
                      let v_177 = (0.25f * v_157);
                      let v_178 = clamp(((v_168 - ((0.75f * v_157) - (v_162 * v_167))) / v_177), 0.0f, 1.0f);
                      let v_179 = ((v_176 * v_176) * (3.0f - (2.0f * v_176)));
                      let v_180 = (1.0f - ((v_178 * v_178) * (3.0f - (2.0f * v_178))));
                      let v_181 = smoothstep(0.0f, 0.30000001192092895508f, v_166);
                      let v_182 = ((v_181 * v_179) * v_180);
                      let v_183 = (1.57079637050628662109f * (v_161 / v_162));
                      let v_184 = cos(v_183);
                      let v_185 = (v_184 * v_184);
                      let v_186 = ((((v_160 * ((((-3.14159274101257324219f / v_162) * v_184) * sin(v_183)) * v_175)) + (((v_163 * (v_164 / v_165)) + (v_160 * (2.40000009536743164062f * v_167))) * (v_185 * ((((((-6.0f * v_169) * v_171) * v_171) * v_172) * v_172) + (((v_173 * 0.26879999041557312012f) * v_174) * v_174))))) * v_182) - (v_160 * (((v_167 * v_185) * v_175) * (v_181 * (((((6.0f * v_176) * (1.0f - v_176)) * 1.53846156597137451172f) * v_180) - ((((v_179 * 6.0f) * v_178) * (1.0f - v_178)) / v_177))))));
                      v_158 = (vec3<f32>(((v_182 * v_185) * v_175), v_186.x, v_186.y) * v_154.z);
                    }
                  }
                  v_149 = (v_151 + v_158);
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
            v_93 = v_146;
          }
        }
        v_92 = v_93;
        break;
      }
      let v_187 = min(WaterFsUniforms.flagsD.y, 64i);
      var v_188 : f32;
      var v_189 : f32;
      var v_190 : vec2<f32>;
      var v_191 : vec2<f32>;
      {
        var v_192 : f32;
        v_192 = 0.0f;
        var v_193 : vec2<f32>;
        v_193 = vec2<f32>();
        var v_194 : vec2<f32>;
        v_194 = vec2<f32>();
        var v_195 : f32;
        v_195 = 0.0f;
        var v_196 : i32;
        v_196 = 0i;
        loop {
          var v_197 : f32;
          var v_198 : vec2<f32>;
          var v_199 : vec2<f32>;
          var v_200 : f32;
          let v_201 = v_196;
          let v_202 = v_195;
          let v_203 = v_194;
          let v_204 = v_193;
          let v_205 = v_192;
          if ((v_201 < v_187)) {
            let v_206 = WaterFsLegacyWakes.playerWakeOrigins[v_201];
            let v_207 = WaterFsLegacyWakes.playerWakeParameters[v_201];
            let v_208 = (v_5 - v_206.xy);
            let v_209 = v_206.zw;
            let v_210 = vec2<f32>(-(v_206.w), v_206.z);
            let v_211 = dot(v_208, v_209);
            let v_212 = v_207.x;
            if ((abs(v_211) >= v_212)) {
              v_197 = v_205;
              v_198 = v_204;
              v_199 = v_203;
              v_200 = v_202;
              continue;
            }
            let v_213 = v_207.w;
            let v_214 = (v_207.y - (v_211 * v_213));
            var v_215 : bool;
            if (!((v_214 <= 0.40000000596046447754f))) {
              v_215 = (v_214 >= 20.0f);
            } else {
              v_215 = true;
            }
            if (v_215) {
              v_197 = v_205;
              v_198 = v_204;
              v_199 = v_203;
              v_200 = v_202;
              continue;
            }
            let v_216 = dot(v_208, v_210);
            let v_217 = sqrt(((v_216 * v_216) + 0.25f));
            let v_218 = ((v_217 - 0.89999997615814208984f) - (1.60000002384185791016f * v_214));
            if ((abs(v_218) >= 4.5f)) {
              v_197 = v_205;
              v_198 = v_204;
              v_199 = v_203;
              v_200 = v_202;
              continue;
            }
            let v_219 = (v_212 * v_212);
            let v_220 = (1.0f - ((v_211 * v_211) / v_219));
            let v_221 = (1.0f - ((v_218 * v_218) * 0.04938271641731262207f));
            let v_222 = ((v_220 * v_220) * v_220);
            let v_223 = ((v_221 * v_221) * v_221);
            let v_224 = (-(v_209) * v_213);
            let v_225 = ((v_210 * (v_216 / v_217)) - (v_224 * 1.60000002384185791016f));
            let v_226 = (v_222 * v_223);
            let v_227 = ((v_209 * (((((-6.0f * v_211) / v_219) * v_220) * v_220) * v_223)) + (v_225 * (v_222 * (((v_218 * -0.29629629850387573242f) * v_221) * v_221))));
            let v_228 = clamp((v_214 - 0.40000000596046447754f), 0.0f, 1.0f);
            let v_229 = clamp(((v_214 - 14.0f) * 0.16666667163372039795f), 0.0f, 1.0f);
            let v_230 = ((v_228 * v_228) * (3.0f - (2.0f * v_228)));
            let v_231 = (1.0f - ((v_229 * v_229) * (3.0f - (2.0f * v_229))));
            let v_232 = (v_230 * v_231);
            let v_233 = (1.04719758033752441406f * (v_218 - (1.39999997615814208984f * v_214)));
            let v_234 = sin(v_233);
            let v_235 = v_207.z;
            let v_236 = ((v_235 * v_232) * v_234);
            let v_237 = (v_203 + ((v_227 * v_236) + ((((v_224 * (((((6.0f * v_228) * (1.0f - v_228)) * v_231) - ((v_230 * v_229) * (1.0f - v_229))) * v_234)) + ((v_225 - (v_224 * 1.39999997615814208984f)) * (v_232 * (1.04719758033752441406f * cos(v_233))))) * v_235) * v_226)));
            v_197 = (v_205 + (v_226 * v_236));
            v_198 = (v_204 + v_227);
            v_199 = v_237;
            v_200 = (v_202 + v_226);
            continue;
          } else {
            v_188 = v_202;
            v_189 = v_205;
            v_190 = v_204;
            v_191 = v_203;
            break;
          }

          continuing {
            let v_238 = v_200;
            let v_239 = v_199;
            let v_240 = v_198;
            v_192 = v_197;
            v_193 = v_240;
            v_194 = v_239;
            v_195 = v_238;
            v_196 = (v_201 + 1i);
          }
        }
      }
      let v_241 = v_191;
      let v_242 = v_190;
      let v_243 = v_189;
      let v_244 = v_188;
      let v_245 = (1.0f + (v_244 * v_244));
      let v_246 = sqrt(v_245);
      let v_247 = (v_241 - (v_242 * ((v_243 * v_244) / v_245)));
      v_92 = (vec3<f32>(v_243, v_247.x, v_247.y) / vec3<f32>(v_246, v_246, v_246));
    }
  }
  let v_248 = (v_91 + v_92);
  var v_249 : vec4<f32>;
  switch(0u) {
    default: {
      let v_250 = WaterFsUniforms.vesselShape.x;
      var v_251 : bool;
      if (!((v_250 < 0.0f))) {
        v_251 = (WaterFsUniforms.vesselMotion.y <= 0.0f);
      } else {
        v_251 = true;
      }
      if (v_251) {
        v_249 = vec4<f32>();
        break;
      }
      let v_252 = WaterFsUniforms.vesselOrigin;
      let v_253 = (v_5 - v_252.xy);
      let v_254 = vec2<f32>(-(WaterFsUniforms.vesselOrigin.w), WaterFsUniforms.vesselOrigin.z);
      let v_255 = v_252.zw;
      let v_256 = dot(v_253, v_255);
      let v_257 = WaterFsUniforms.vesselMotion.x;
      let v_258 = (v_256 / v_257);
      let v_259 = (v_250 - v_258);
      var v_260 : bool;
      if (!((v_258 <= 0.0f))) {
        v_260 = (v_258 >= WaterFsUniforms.vesselMotion.z);
      } else {
        v_260 = true;
      }
      var v_261 : bool;
      if (!(v_260)) {
        v_261 = (v_259 <= 0.0f);
      } else {
        v_261 = true;
      }
      var v_262 : bool;
      if (!(v_261)) {
        v_262 = (v_259 >= WaterFsUniforms.vesselMotion.w);
      } else {
        v_262 = true;
      }
      if (v_262) {
        v_249 = vec4<f32>();
        break;
      }
      let v_263 = dot(v_253, v_254);
      let v_264 = sqrt(((v_263 * v_263) + 4.0f));
      let v_265 = WaterFsUniforms.vesselShape.z;
      let v_266 = (v_264 - (v_265 * v_259));
      let v_267 = abs(v_266);
      let v_268 = WaterFsUniforms.vesselShape.w;
      if ((v_267 >= v_268)) {
        v_249 = vec4<f32>();
        break;
      }
      let v_269 = WaterFsUniforms.vesselShape.y;
      let v_270 = (v_268 * v_268);
      let v_271 = (1.0f - ((v_266 * v_266) / v_270));
      let v_272 = ((6.28318548202514648438f / v_269) * v_266);
      let v_273 = cos(v_272);
      let v_274 = (((v_273 * v_271) * v_271) * v_271);
      let v_275 = (v_271 * (v_271 * ((((-6.28318548202514648438f / v_269) * sin(v_272)) * v_271) - (((v_273 * 6.0f) * v_266) / v_270))));
      let v_276 = WaterFsUniforms.vesselMotion.z;
      let v_277 = sin(((3.14159274101257324219f * v_258) / v_276));
      let v_278 = WaterFsUniforms.vesselMotion.w;
      let v_279 = sin(((3.14159274101257324219f * v_259) / v_278));
      let v_280 = (v_277 * v_277);
      let v_281 = (v_279 * v_279);
      let v_282 = ((3.14159274101257324219f / v_276) * sin(((6.28318548202514648438f * v_258) / v_276)));
      let v_283 = (v_280 * v_281);
      let v_284 = (v_283 * v_275);
      let v_285 = ((v_255 * (((((v_282 * v_281) - (v_280 * ((3.14159274101257324219f / v_278) * sin(((6.28318548202514648438f * v_259) / v_278))))) * v_274) + (v_284 * v_265)) / v_257)) + (v_254 * ((v_284 * v_263) / v_264)));
      v_249 = (vec4<f32>((v_283 * v_274), v_285.x, v_285.y, 0.0f) * WaterFsUniforms.vesselMotion.y);
    }
  }
  let v_286 = (v_248 + v_249.xyz);
  var v_287 : vec4<f32>;
  switch(0u) {
    default: {
      let v_288 = WaterFsUniforms.stormArea.z;
      var v_289 : bool;
      if (!((v_288 <= 0.0f))) {
        v_289 = (WaterFsUniforms.stormArea.w <= 0.0f);
      } else {
        v_289 = true;
      }
      if (v_289) {
        v_287 = vec4<f32>();
        break;
      }
      let v_290 = (v_5 - WaterFsUniforms.stormArea.xy);
      let v_291 = (v_288 * v_288);
      let v_292 = (dot(v_290, v_290) / v_291);
      if ((v_292 >= 1.0f)) {
        v_287 = vec4<f32>();
        break;
      }
      let v_293 = (1.0f - v_292);
      let v_294 = ((v_293 * v_293) * v_293);
      v_2 = array<vec2<f32>, 4u>(vec2<f32>(-0.27000001072883605957f, -0.31999999284744262695f), vec2<f32>(-0.37999999523162841797f, -0.25999999046325683594f), vec2<f32>(-0.15999999642372131348f, -0.30000001192092895508f), vec2<f32>(-0.46999999880790710449f, -0.18000000715255737305f));
      v_3 = array<f32, 4u>(0.80000001192092895508f, 0.40000000596046447754f, 0.21999999880790710449f, 0.11999999731779098511f);
      v_4 = array<f32, 4u>(0.0f, 1.10000002384185791016f, 2.70000004768371582031f, 4.19999980926513671875f);
      let v_295 = (dot(v_290, vec2<f32>(-0.01300000026822090149f, 0.01700000092387199402f)) - WaterFsUniforms.stormMotion.z);
      var v_296 : vec4<f32>;
      {
        var v_297 : vec4<f32>;
        v_297 = vec4<f32>();
        var v_298 : i32;
        v_298 = 0i;
        loop {
          let v_299 = v_298;
          let v_300 = v_297;
          if ((v_299 < 4i)) {
            continue;
          } else {
            v_296 = v_300;
            break;
          }

          continuing {
            let v_301 = &(v_4[v_299]);
            let v_302 = (v_295 + (*(v_301) * 0.73000001907348632812f));
            let v_303 = (0.85000002384185791016f * cos(v_302));
            let v_304 = &(v_2[v_299]);
            let v_305 = (((dot(v_290, *(v_304)) + (0.85000002384185791016f * sin(v_302))) + *(v_301)) - WaterFsUniforms.stormPhase[v_299]);
            let v_306 = (WaterFsUniforms.stormArea.w * v_3[v_299]);
            let v_307 = ((2.0f * v_305) + 0.40000000596046447754f);
            let v_308 = (v_306 * (sin(v_305) + (0.11999999731779098511f * sin(v_307))));
            let v_309 = (v_306 * (cos(v_305) + (0.23999999463558197021f * cos(v_307))));
            let v_310 = ((((v_290 * ((-6.0f * v_293) * v_293)) / vec2<f32>(v_291, v_291)) * v_308) + ((*(v_304) + (vec2<f32>(-0.01300000026822090149f, 0.01700000092387199402f) * v_303)) * (v_294 * v_309)));
            v_297 = (v_300 + vec4<f32>((v_294 * v_308), v_310.x, v_310.y, 0.0f));
            v_298 = (v_299 + 1i);
          }
        }
      }
      v_287 = v_296;
    }
  }
  let v_311 = (v_286 + v_287.xyz);
  var v_312 : vec4<f32>;
  {
    var v_313 : vec4<f32>;
    v_313 = vec4<f32>();
    var v_314 : i32;
    v_314 = 0i;
    loop {
      var v_315 : vec4<f32>;
      let v_316 = v_314;
      let v_317 = v_313;
      if ((v_316 < 4i)) {
        let v_318 = WaterFsUniforms.radialOrigin[v_316];
        let v_319 = v_318.w;
        if ((v_319 <= 0.0f)) {
          v_315 = v_317;
          continue;
        }
        let v_320 = (v_5 - v_318.xy);
        let v_321 = length(v_320);
        let v_322 = v_318.z;
        let v_323 = (v_321 - v_322);
        let v_324 = (v_323 * 0.5f);
        if ((abs(v_324) >= 1.0f)) {
          v_315 = v_317;
          continue;
        }
        let v_325 = (1.0f - (0.25f * (v_323 * v_323)));
        let v_326 = (1.0f - (v_322 / WaterFsUniforms.radialMotion[v_316].y));
        var v_327 : vec2<f32>;
        if ((v_321 > 0.00000999999974737875f)) {
          v_327 = ((v_320 * (((((-2.0f * v_319) * v_326) * v_326) * v_324) * v_325)) / vec2<f32>(v_321, v_321));
        } else {
          v_327 = vec2<f32>();
        }
        let v_328 = v_327;
        v_315 = (v_317 + vec4<f32>(((((v_319 * v_326) * v_326) * v_325) * v_325), v_328.x, v_328.y, 0.0f));
        continue;
      } else {
        v_312 = v_317;
        break;
      }

      continuing {
        v_313 = v_315;
        v_314 = (v_316 + 1i);
      }
    }
  }
  let v_329 = (v_311 + v_312.xyz);
  var v_330 : vec3<f32>;
  switch(0u) {
    default: {
      let v_331 = WaterFsUniforms.coastRect.z;
      if ((v_331 <= 0.0f)) {
        v_330 = vec3<f32>(1.0f, 0.0f, 0.0f);
        break;
      }
      var v_332 : vec2<f32>;
      var v_333 : vec2<f32>;
      var v_334 : vec2<f32>;
      if ((v_331 > 0.0f)) {
        let v_335 = clamp(((v_5 - WaterFsUniforms.coastRect.xy) * v_331), vec2<f32>(), vec2<f32>(46.99900054931640625f));
        let v_336 = vec2<u32>(v_335);
        let v_337 = fract(v_335);
        let v_338 = ((v_336.y * 48u) + v_336.x);
        let v_339 = (vec2<f32>(0.0f, f32((((WaterFsUniforms.coastNodes[(v_338 / 8u)][((v_338 / 2u) % 4u)] >> ((16u * (v_338 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
        let v_340 = (v_336 + vec2<u32>(1u, 0u));
        let v_341 = ((v_340.y * 48u) + v_340.x);
        let v_342 = (vec2<f32>(0.0f, f32((((WaterFsUniforms.coastNodes[(v_341 / 8u)][((v_341 / 2u) % 4u)] >> ((16u * (v_341 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
        let v_343 = (v_336 + vec2<u32>(0u, 1u));
        let v_344 = ((v_343.y * 48u) + v_343.x);
        let v_345 = (vec2<f32>(0.0f, f32((((WaterFsUniforms.coastNodes[(v_344 / 8u)][((v_344 / 2u) % 4u)] >> ((16u * (v_344 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
        let v_346 = (v_336 + vec2<u32>(1u));
        let v_347 = ((v_346.y * 48u) + v_346.x);
        let v_348 = (vec2<f32>(0.0f, f32((((WaterFsUniforms.coastNodes[(v_347 / 8u)][((v_347 / 2u) % 4u)] >> ((16u * (v_347 % 2u)) & 31u)) >> 8u) & 255u))) * vec2<f32>(0.0039215688593685627f, 0.01960784383118152618f));
        let v_349 = v_337.x;
        let v_350 = vec2<f32>(v_349, v_349);
        let v_351 = v_337.y;
        let v_352 = vec2<f32>(v_351, v_351);
        let v_353 = mix(mix(v_339, v_342, v_350), mix(v_345, v_348, v_350), v_352);
        let v_354 = (mix((v_342 - v_339), (v_348 - v_345), v_352) * v_331);
        v_332 = (mix((v_345 - v_339), (v_348 - v_342), v_350) * v_331);
        v_333 = v_354;
        v_334 = v_353;
      } else {
        v_332 = vec2<f32>();
        v_333 = vec2<f32>();
        v_334 = vec2<f32>(1.0f, 0.0f);
      }
      let v_355 = v_334;
      let v_356 = v_333;
      let v_357 = v_332;
      let v_358 = clamp((4.0f * (1.0f - (v_355.y * 0.20000000298023223877f))), 0.0f, 1.0f);
      var v_359 : bool;
      if ((v_358 > 0.0f)) {
        v_359 = (v_358 < 1.0f);
      } else {
        v_359 = false;
      }
      var v_360 : f32;
      if (v_359) {
        v_360 = ((-4.80000019073486328125f * v_358) * (1.0f - v_358));
      } else {
        v_360 = 0.0f;
      }
      let v_361 = v_360;
      v_330 = vec3<f32>(((v_358 * v_358) * (3.0f - (2.0f * v_358))), (v_361 * v_356.y), (v_361 * v_357.y));
    }
  }
  let v_362 = v_330;
  let v_363 = (v_64 + ((v_329.yz * v_362.x) + (v_362.yz * v_329.x)));
  v = vec4<f32>(v_1.y, v_363.x, v_363.y, 1.0f);
}

@fragment
fn main(@location(2u) v_364 : vec3<f32>) -> @location(0u) vec4<f32> {
  main_inner(v_364);
  return v;
}
