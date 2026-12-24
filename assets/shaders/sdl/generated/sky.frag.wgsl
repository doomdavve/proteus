diagnostic(off, derivative_uniformity);

@group(2u) @binding(0u) var skyMask : texture_2d<f32>;

@group(2u) @binding(1u) var skySmp : sampler;

struct S {
  skyForward_grad : vec4<f32>,
  skyRight_scaleX : vec4<f32>,
  skyUp_scaleY : vec4<f32>,
  skyEye_cloudOffX : vec4<f32>,
  skyHorizon_cloudOffY : vec4<f32>,
  skyZenith_haloStrength : vec4<f32>,
  sunDirection_haloRadius : vec4<f32>,
  sunHalo_discStrength : vec4<f32>,
  sunDisc_glowStrength : vec4<f32>,
  horizonGlow_moonHaloStr : vec4<f32>,
  cloudUnderside_moonRad : vec4<f32>,
  cloudRim_moonDiscStr : vec4<f32>,
  moonDirection_pad : vec4<f32>,
  moonHalo_pad : vec4<f32>,
  moonDisc_pad : vec4<f32>,
  squallArea : vec4<f32>,
  squallHeight_pad : vec4<f32>,
}

@group(3u) @binding(0u) var<uniform> SkyFsUniforms : S;

var<private> v : vec4<f32>;

fn main_inner(v_1 : vec2<f32>) {
  let v_2 = (((v_1 * 2.0f) - vec2<f32>(1.0f)) * vec2<f32>(SkyFsUniforms.skyRight_scaleX.w, SkyFsUniforms.skyUp_scaleY.w));
  let v_3 = normalize(((SkyFsUniforms.skyForward_grad.xyz + (SkyFsUniforms.skyRight_scaleX.xyz * v_2.x)) - (SkyFsUniforms.skyUp_scaleY.xyz * v_2.y)));
  let v_4 = (((i32(floor((((atan2(v_3.x, v_3.z) * 0.15915493667125701904f) + 0.5f) * 1024.0f))) % 1024i) + 1024i) % 1024i);
  let v_5 = v_3.y;
  let v_6 = i32(clamp(((1.0f - v_5) * 256.0f), 0.0f, 511.0f));
  let v_7 = ((f32(v_6) + 0.5f) * 0.00390625f);
  let v_8 = (1.0f - v_7);
  let v_9 = ((((f32(v_4) + 0.5f) * 0.0009765625f) - 0.5f) * 6.28318548202514648438f);
  let v_10 = max(SkyFsUniforms.skyForward_grad.w, 0.00009999999747378752f);
  let v_11 = SkyFsUniforms.skyHorizon_cloudOffY.xyz;
  let v_12 = SkyFsUniforms.skyZenith_haloStrength.xyz;
  let v_13 = SkyFsUniforms.sunDirection_haloRadius;
  let v_14 = SkyFsUniforms.skyZenith_haloStrength.w;
  let v_15 = SkyFsUniforms.sunDirection_haloRadius.w;
  let v_16 = SkyFsUniforms.sunHalo_discStrength.xyz;
  let v_17 = SkyFsUniforms.sunHalo_discStrength.w;
  let v_18 = SkyFsUniforms.sunDisc_glowStrength.xyz;
  let v_19 = SkyFsUniforms.sunDisc_glowStrength.w;
  let v_20 = SkyFsUniforms.horizonGlow_moonHaloStr.xyz;
  let v_21 = SkyFsUniforms.horizonGlow_moonHaloStr.w;
  let v_22 = SkyFsUniforms.cloudUnderside_moonRad.xyz;
  let v_23 = SkyFsUniforms.cloudUnderside_moonRad.w;
  let v_24 = SkyFsUniforms.cloudRim_moonDiscStr.xyz;
  let v_25 = SkyFsUniforms.cloudRim_moonDiscStr.w;
  let v_26 = clamp((v_8 / v_10), 0.0f, 1.0f);
  let v_27 = ((v_26 * v_26) * (3.0f - (2.0f * v_26)));
  let v_28 = mix(v_11, v_12, vec3<f32>(v_27, v_27, v_27));
  let v_29 = (v_9 - atan2(v_13.x, v_13.z));
  let v_30 = (v_29 - (6.28318548202514648438f * round((v_29 * 0.15915493667125701904f))));
  var v_31 : vec3<f32>;
  if ((v_19 > 0.0f)) {
    let v_32 = clamp((1.0f - (abs(v_30) * 0.58823525905609130859f)), 0.0f, 1.0f);
    let v_33 = clamp((1.0f - (abs((v_8 - max(v_13.y, 0.0f))) * 3.57142853736877441406f)), 0.0f, 1.0f);
    let v_34 = clamp(((((v_19 * v_32) * v_32) * v_33) * v_33), 0.0f, 1.0f);
    let v_35 = ((v_34 * v_34) * (3.0f - (2.0f * v_34)));
    v_31 = mix(v_28, v_20, vec3<f32>(v_35, v_35, v_35));
  } else {
    v_31 = v_28;
  }
  let v_36 = v_31;
  let v_37 = v_13.y;
  let v_38 = sqrt(max((1.0f - (v_37 * v_37)), 0.00000099999999747524f));
  let v_39 = (v_30 * v_38);
  let v_40 = ((v_8 - v_37) / v_38);
  let v_41 = sqrt(((v_39 * v_39) + (v_40 * v_40)));
  var v_42 : bool;
  if ((v_14 > 0.0f)) {
    v_42 = (v_15 > 0.0f);
  } else {
    v_42 = false;
  }
  var v_43 : vec3<f32>;
  if (v_42) {
    let v_44 = clamp((v_14 * (1.0f - clamp((v_41 / v_15), 0.0f, 1.0f))), 0.0f, 1.0f);
    let v_45 = ((v_44 * v_44) * (3.0f - (2.0f * v_44)));
    v_43 = mix(v_36, v_16, vec3<f32>(v_45, v_45, v_45));
  } else {
    v_43 = v_36;
  }
  let v_46 = v_43;
  var v_47 : vec3<f32>;
  if ((v_17 > 0.0f)) {
    let v_48 = clamp((v_17 * clamp(((0.04699999839067459106f - v_41) * 249.9999847412109375f), 0.0f, 1.0f)), 0.0f, 1.0f);
    let v_49 = ((v_48 * v_48) * (3.0f - (2.0f * v_48)));
    v_47 = mix(v_46, v_18, vec3<f32>(v_49, v_49, v_49));
  } else {
    v_47 = v_46;
  }
  let v_50 = v_47;
  var v_51 : bool;
  if (!((v_21 > 0.0f))) {
    v_51 = (v_25 > 0.0f);
  } else {
    v_51 = true;
  }
  var v_52 : vec3<f32>;
  if (v_51) {
    let v_53 = SkyFsUniforms.moonDirection_pad;
    let v_54 = (v_9 - atan2(v_53.x, v_53.z));
    let v_55 = (v_54 - (6.28318548202514648438f * round((v_54 * 0.15915493667125701904f))));
    let v_56 = v_53.y;
    let v_57 = sqrt(max((1.0f - (v_56 * v_56)), 0.00000099999999747524f));
    let v_58 = (v_55 * v_57);
    let v_59 = ((v_8 - v_56) / v_57);
    let v_60 = ((v_58 * v_58) + (v_59 * v_59));
    let v_61 = sqrt(v_60);
    var v_62 : bool;
    if ((v_21 > 0.0f)) {
      v_62 = (v_23 > 0.0f);
    } else {
      v_62 = false;
    }
    var v_63 : vec3<f32>;
    if (v_62) {
      let v_64 = (1.0f - clamp((v_61 / v_23), 0.0f, 1.0f));
      let v_65 = SkyFsUniforms.moonHalo_pad.xyz;
      let v_66 = clamp(((v_21 * v_64) * v_64), 0.0f, 1.0f);
      let v_67 = ((v_66 * v_66) * (3.0f - (2.0f * v_66)));
      v_63 = mix(v_50, v_65, vec3<f32>(v_67, v_67, v_67));
    } else {
      v_63 = v_50;
    }
    let v_68 = v_63;
    var v_69 : vec3<f32>;
    if ((v_25 > 0.0f)) {
      let v_70 = clamp(((0.04199999943375587463f - v_61) * 285.714263916015625f), 0.0f, 1.0f);
      var v_71 : vec3<f32>;
      if ((v_70 > 0.0f)) {
        let v_72 = SkyFsUniforms.moonDisc_pad.xyz;
        let v_73 = (v_58 * 23.8095245361328125f);
        let v_74 = (v_59 * 23.8095245361328125f);
        let v_75 = (0.83999997377395629883f + (0.15999999642372131348f * clamp((((v_58 * 9.047618865966796875f) + (v_59 * 7.61904764175415039062f)) + (sqrt(max((1.0f - min((566.8934326171875f * v_60), 1.0f)), 0.0f)) * 0.87000000476837158203f)), 0.0f, 1.0f)));
        let v_76 = clamp(((0.43999999761581420898f - length(vec2<f32>((v_73 - -0.31999999284744262695f), (v_74 - 0.23999999463558197021f)))) * 3.84615397453308105469f), 0.0f, 1.0f);
        let v_77 = clamp(((0.36000001430511474609f - length(vec2<f32>((v_73 - -0.5f), (v_74 - -0.03999999910593032837f)))) * 4.5454540252685546875f), 0.0f, 1.0f);
        let v_78 = max(((v_76 * v_76) * (3.0f - (2.0f * v_76))), (((v_77 * v_77) * (3.0f - (2.0f * v_77))) * 0.87999999523162841797f));
        let v_79 = clamp(((0.30000001192092895508f - length(vec2<f32>((v_73 - 0.14000000059604644775f), (v_74 - 0.30000001192092895508f)))) * 5.5555553436279296875f), 0.0f, 1.0f);
        let v_80 = max(v_78, (((v_79 * v_79) * (3.0f - (2.0f * v_79))) * 0.77999997138977050781f));
        let v_81 = clamp(((0.34000000357627868652f - length(vec2<f32>((v_73 - 0.37999999523162841797f), (v_74 - 0.05999999865889549255f)))) * 5.0f), 0.0f, 1.0f);
        let v_82 = max(v_80, (((v_81 * v_81) * (3.0f - (2.0f * v_81))) * 0.85000002384185791016f));
        let v_83 = clamp(((0.23999999463558197021f - length(vec2<f32>((v_73 - 0.47999998927116394043f), (v_74 - -0.21999999880790710449f)))) * 7.14285802841186523438f), 0.0f, 1.0f);
        let v_84 = max(v_82, (((v_83 * v_83) * (3.0f - (2.0f * v_83))) * 0.72000002861022949219f));
        let v_85 = clamp(((0.18000000715255737305f - length(vec2<f32>((v_73 - -0.05999999865889549255f), (v_74 - -0.43999999761581420898f)))) * 8.33333301544189453125f), 0.0f, 1.0f);
        let v_86 = ((v_85 * v_85) * (3.0f - (2.0f * v_85)));
        let v_87 = clamp(((0.17000000178813934326f - length(vec2<f32>((v_73 - 0.01999999955296516418f), (v_74 - -0.37999999523162841797f)))) * 8.33333301544189453125f), 0.0f, 1.0f);
        let v_88 = clamp(((0.23999999463558197021f - length(vec2<f32>((v_73 - -0.03999999910593032837f), (v_74 - 0.03999999910593032837f)))) * 6.25f), 0.0f, 1.0f);
        let v_89 = clamp((v_84 - (((v_88 * v_88) * (3.0f - (2.0f * v_88))) * 0.30000001192092895508f)), 0.0f, 1.0f);
        let v_90 = (0.21999999880790710449f * (((v_87 * v_87) * (3.0f - (2.0f * v_87))) * (1.0f - v_86)));
        let v_91 = mix((mix(v_72, (v_72 * vec3<f32>(0.76999998092651367188f, 0.80000001192092895508f, 0.87000000476837158203f)), vec3<f32>(v_89, v_89, v_89)) * (v_75 * (1.0f - (0.09000000357627868652f * v_86)))), vec3<f32>(255.0f), vec3<f32>(v_90, v_90, v_90));
        let v_92 = clamp((v_25 * v_70), 0.0f, 1.0f);
        let v_93 = ((v_92 * v_92) * (3.0f - (2.0f * v_92)));
        v_71 = mix(v_68, v_91, vec3<f32>(v_93, v_93, v_93));
      } else {
        v_71 = v_68;
      }
      v_69 = v_71;
    } else {
      v_69 = v_68;
    }
    v_52 = v_69;
  } else {
    v_52 = v_50;
  }
  let v_94 = v_52;
  var v_95 : vec3<f32>;
  if ((v_8 > 0.07500000298023223877f)) {
    let v_96 = (sqrt(max((1.0f - (v_8 * v_8)), 0.0f)) / v_8);
    let v_97 = (vec2<f32>(sin(v_9), cos(v_9)) * v_96);
    let v_98 = vec2<f32>(SkyFsUniforms.skyEye_cloudOffX.w, SkyFsUniforms.skyHorizon_cloudOffY.w);
    let v_99 = textureDimensions(skyMask, 0i);
    let v_100 = vec2<f32>(f32(v_99.x), f32(v_99.y));
    let v_101 = floor((fract((((v_97 - v_98) + vec2<f32>(16.0f)) * vec2<f32>(0.03125f))) * v_100));
    let v_102 = floor((fract(((((v_97 * 1.03499996662139892578f) - v_98) + vec2<f32>(16.0f)) * vec2<f32>(0.03125f))) * v_100));
    let v_103 = textureSampleLevel(skyMask, skySmp, ((v_101 + vec2<f32>(0.5f)) / v_100), 0.0f);
    let v_104 = (v_103.x > 0.5f);
    var v_105 : vec3<f32>;
    if (select(true, (textureSampleLevel(skyMask, skySmp, ((v_102 + vec2<f32>(0.5f)) / v_100), 0.0f).x > 0.5f), !(v_104))) {
      let v_106 = v_103.z;
      var v_107 : vec3<f32>;
      if ((v_106 > 0.5f)) {
        v_107 = mix(v_24, v_22, vec3<f32>(0.44999998807907104492f));
      } else {
        v_107 = (v_24 * 0.92000001668930053711f);
      }
      let v_108 = v_107;
      var v_109 : bool;
      if (v_104) {
        v_109 = (v_106 > 0.80000001192092895508f);
      } else {
        v_109 = true;
      }
      var v_110 : vec3<f32>;
      if (v_109) {
        v_110 = (v_22 * 1.03499996662139892578f);
      } else {
        v_110 = v_108;
      }
      let v_111 = v_110;
      let v_112 = clamp(((0.92500001192092895508f - v_7) * 10.0f), 0.0f, 1.0f);
      let v_113 = ((v_112 * v_112) * (3.0f - (2.0f * v_112)));
      v_105 = mix(v_94, v_111, vec3<f32>(v_113, v_113, v_113));
    } else {
      v_105 = v_94;
    }
    v_95 = v_105;
  } else {
    v_95 = v_94;
  }
  let v_114 = v_95;
  let v_115 = select(-0.59999996423721313477f, 0.59999996423721313477f, ((v_4 & 1i) == (v_6 & 1i)));
  let v_116 = (floor((clamp((v_114 + vec3<f32>(v_115, v_115, v_115)), vec3<f32>(), vec3<f32>(255.0f)) + vec3<f32>(0.5f))) * vec3<f32>(0.0039215688593685627f));
  var v_117 : vec3<f32>;
  switch(0u) {
    default: {
      let v_118 = SkyFsUniforms.squallArea.w;
      let v_119 = SkyFsUniforms.squallArea.z;
      var v_120 : bool;
      if (!((v_118 <= 0.0f))) {
        v_120 = (v_119 <= 0.0f);
      } else {
        v_120 = true;
      }
      if (v_120) {
        v_117 = v_116;
        break;
      }
      let v_121 = SkyFsUniforms.skyEye_cloudOffX;
      let v_122 = v_3.xz;
      let v_123 = max(length(v_122), 0.00009999999747378752f);
      let v_124 = (v_122 / vec2<f32>(v_123, v_123));
      let v_125 = (v_5 / v_123);
      let v_126 = SkyFsUniforms.squallArea.xy;
      let v_127 = v_121.xz;
      let v_128 = (v_126 - v_127);
      let v_129 = dot(v_128, v_124);
      let v_130 = (dot(v_128, v_128) - (v_129 * v_129));
      let v_131 = (v_119 * v_119);
      if ((v_130 >= v_131)) {
        v_117 = v_116;
        break;
      }
      let v_132 = sqrt((v_131 - v_130));
      let v_133 = max((v_129 - v_132), 0.0f);
      let v_134 = (v_129 + v_132);
      if ((v_134 <= 0.0f)) {
        v_117 = v_116;
        break;
      }
      var v_135 : f32;
      if ((v_125 > 0.0f)) {
        v_135 = ((SkyFsUniforms.squallHeight_pad.x - v_121.y) / v_125);
      } else {
        v_135 = 1000000015047466219876688855040.0f;
      }
      let v_136 = v_135;
      let v_137 = (v_131 * 0.72250002622604370117f);
      var v_138 : f32;
      if ((v_130 < v_137)) {
        let v_139 = sqrt((v_137 - v_130));
        let v_140 = max((v_129 - v_139), 0.0f);
        let v_141 = min((v_129 + v_139), v_136);
        var v_142 : f32;
        if ((v_141 > v_140)) {
          let v_143 = ((v_127 + (v_124 * ((v_140 + v_141) * 0.5f))) - v_126);
          let v_144 = (0.5f + (0.5f * sin(((5.0f * atan2(v_143.y, v_143.x)) + ((4.0f * length(v_143)) / v_119)))));
          v_142 = ((((1.60000002384185791016f * (v_141 - v_140)) / v_119) * clamp(((v_118 - 0.30000001192092895508f) * 2.5f), 0.0f, 1.0f)) * (0.34999999403953552246f + (0.64999997615814208984f * v_144)));
        } else {
          v_142 = 0.0f;
        }
        v_138 = v_142;
      } else {
        v_138 = 0.0f;
      }
      let v_145 = v_138;
      let v_146 = SkyFsUniforms.squallHeight_pad.x;
      let v_147 = (v_146 + ((SkyFsUniforms.squallHeight_pad.y - v_146) * v_118));
      let v_148 = max(v_133, select(v_136, v_134, (v_136 > 100000001504746621987668885504.0f)));
      let v_149 = ((v_134 - v_148) * 0.0625f);
      var v_150 : vec3<f32>;
      if ((v_149 > 0.0f)) {
        var v_151 : vec3<f32>;
        {
          var v_152 : i32;
          v_152 = 0i;
          loop {
            let v_153 = v_152;
            if ((v_153 < 16i)) {
              let v_154 = (v_148 + (v_149 * (f32(v_153) + 0.5f)));
              let v_155 = ((v_127 + (v_124 * v_154)) - v_126);
              let v_156 = (((v_121.y + (v_125 * v_154)) - v_146) / max((v_147 - v_146), 1.0f));
              if ((v_156 > 1.0f)) {
                v_151 = v_116;
                break;
              }
              let v_157 = (length(v_155) / v_119);
              let v_158 = atan2(v_155.y, v_155.x);
              let v_159 = (((1.0f - ((0.5f * v_156) * v_156)) + (0.07000000029802322388f * sin(((5.0f * v_158) + (7.0f * v_156))))) + (0.05000000074505805969f * sin(((13.0f * v_158) + 3.0f))));
              if ((v_157 > v_159)) {
                continue;
              }
              let v_160 = clamp(v_156, 0.0f, 1.0f);
              let v_161 = (clamp(((v_159 - v_157) * 8.0f), 0.0f, 1.0f) * clamp((v_118 * 3.0f), 0.0f, 1.0f));
              v_151 = mix(v_116, ((vec3<f32>(64.0f, 72.0f, 84.0f) + (vec3<f32>(92.0f, 90.0f, 86.0f) * v_160)) * vec3<f32>(0.0039215688593685627f)), vec3<f32>(v_161, v_161, v_161));
              break;
            } else {
              v_151 = v_116;
              break;
            }

            continuing {
              v_152 = (v_153 + 1i);
            }
          }
        }
        v_150 = v_151;
      } else {
        v_150 = v_116;
      }
      let v_162 = v_150;
      let v_163 = min(v_145, 0.85000002384185791016f);
      v_117 = mix(v_162, vec3<f32>(0.38431373238563537598f, 0.42352941632270812988f, 0.47058823704719543457f), vec3<f32>(v_163, v_163, v_163));
    }
  }
  let v_164 = v_117;
  v = vec4<f32>(v_164.x, v_164.y, v_164.z, 1.0f);
}

@fragment
fn main(@location(0u) v_165 : vec2<f32>) -> @location(0u) vec4<f32> {
  main_inner(v_165);
  return v;
}
