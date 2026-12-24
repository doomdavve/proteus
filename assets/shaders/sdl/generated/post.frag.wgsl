diagnostic(off, derivative_uniformity);

@group(2u) @binding(0u) var sourceTex : texture_2d<f32>;

@group(2u) @binding(1u) var sourceSmp : sampler;

@group(2u) @binding(2u) var bloomTex : texture_2d<f32>;

@group(2u) @binding(3u) var bloomSmp : sampler;

struct S {
  source_texel : vec4<f32>,
  bloom_params : vec4<f32>,
  grade_params : vec4<f32>,
  grade_lift : vec4<f32>,
  grade_gain : vec4<f32>,
  post_mode : vec4<i32>,
}

@group(3u) @binding(0u) var<uniform> PostFsUniforms : S;

var<private> v : vec4<f32>;

fn main_inner(v_1 : vec2<f32>) {
  var v_2 : vec4<f32>;
  switch(0u) {
    default: {
      let v_3 = PostFsUniforms.post_mode.x;
      if ((v_3 == 0i)) {
        let v_4 = PostFsUniforms.source_texel;
        let v_5 = textureSample(sourceTex, sourceSmp, v_1);
        let v_6 = max(PostFsUniforms.bloom_params.y, 0.00009999999747378752f);
        let v_7 = max(v_5.x, max(v_5.y, v_5.z));
        let v_8 = PostFsUniforms.bloom_params.x;
        let v_9 = max((v_7 - v_8), 0.0f);
        var v_10 : f32;
        if ((v_9 < v_6)) {
          v_10 = ((v_9 * v_9) / (2.0f * v_6));
        } else {
          v_10 = (v_9 - (0.5f * v_6));
        }
        let v_11 = (v_5.xyz * v_10);
        let v_12 = max(v_7, 0.00009999999747378752f);
        let v_13 = v_4.x;
        let v_14 = -(v_13);
        let v_15 = v_4.y;
        let v_16 = -(v_15);
        let v_17 = textureSample(sourceTex, sourceSmp, (v_1 + vec2<f32>(v_14, v_16)));
        let v_18 = max(v_17.x, max(v_17.y, v_17.z));
        let v_19 = max((v_18 - v_8), 0.0f);
        var v_20 : f32;
        if ((v_19 < v_6)) {
          v_20 = ((v_19 * v_19) / (2.0f * v_6));
        } else {
          v_20 = (v_19 - (0.5f * v_6));
        }
        let v_21 = (v_17.xyz * v_20);
        let v_22 = max(v_18, 0.00009999999747378752f);
        let v_23 = textureSample(sourceTex, sourceSmp, (v_1 + vec2<f32>(v_13, v_16)));
        let v_24 = max(v_23.x, max(v_23.y, v_23.z));
        let v_25 = max((v_24 - v_8), 0.0f);
        var v_26 : f32;
        if ((v_25 < v_6)) {
          v_26 = ((v_25 * v_25) / (2.0f * v_6));
        } else {
          v_26 = (v_25 - (0.5f * v_6));
        }
        let v_27 = (v_23.xyz * v_26);
        let v_28 = max(v_24, 0.00009999999747378752f);
        let v_29 = textureSample(sourceTex, sourceSmp, (v_1 + vec2<f32>(v_14, v_15)));
        let v_30 = max(v_29.x, max(v_29.y, v_29.z));
        let v_31 = max((v_30 - v_8), 0.0f);
        var v_32 : f32;
        if ((v_31 < v_6)) {
          v_32 = ((v_31 * v_31) / (2.0f * v_6));
        } else {
          v_32 = (v_31 - (0.5f * v_6));
        }
        let v_33 = (v_29.xyz * v_32);
        let v_34 = max(v_30, 0.00009999999747378752f);
        let v_35 = textureSample(sourceTex, sourceSmp, (v_1 + vec2<f32>(v_13, v_15)));
        let v_36 = max(v_35.x, max(v_35.y, v_35.z));
        let v_37 = max((v_36 - v_8), 0.0f);
        var v_38 : f32;
        if ((v_37 < v_6)) {
          v_38 = ((v_37 * v_37) / (2.0f * v_6));
        } else {
          v_38 = (v_37 - (0.5f * v_6));
        }
        let v_39 = (v_35.xyz * v_38);
        let v_40 = max(v_36, 0.00009999999747378752f);
        let v_41 = (((((((v_11 / vec3<f32>(v_12, v_12, v_12)) * 4.0f) + (v_21 / vec3<f32>(v_22, v_22, v_22))) + (v_27 / vec3<f32>(v_28, v_28, v_28))) + (v_33 / vec3<f32>(v_34, v_34, v_34))) + (v_39 / vec3<f32>(v_40, v_40, v_40))) * vec3<f32>(0.125f));
        v_2 = vec4<f32>(v_41.x, v_41.y, v_41.z, 1.0f);
        break;
      }
      if ((v_3 == 1i)) {
        let v_42 = PostFsUniforms.source_texel;
        let v_43 = v_42.x;
        let v_44 = -(v_43);
        let v_45 = v_42.y;
        let v_46 = -(v_45);
        let v_47 = ((((((textureSample(sourceTex, sourceSmp, v_1).xyz * 4.0f) + textureSample(sourceTex, sourceSmp, (v_1 + vec2<f32>(v_44, v_46))).xyz) + textureSample(sourceTex, sourceSmp, (v_1 + vec2<f32>(v_43, v_46))).xyz) + textureSample(sourceTex, sourceSmp, (v_1 + vec2<f32>(v_44, v_45))).xyz) + textureSample(sourceTex, sourceSmp, (v_1 + vec2<f32>(v_43, v_45))).xyz) * vec3<f32>(0.125f));
        v_2 = vec4<f32>(v_47.x, v_47.y, v_47.z, 1.0f);
        break;
      }
      if ((v_3 == 2i)) {
        let v_48 = PostFsUniforms.source_texel;
        let v_49 = v_48.x;
        let v_50 = v_48.y;
        let v_51 = -(v_49);
        let v_52 = -(v_50);
        let v_53 = ((((((((textureSample(sourceTex, sourceSmp, (v_1 + vec2<f32>((-2.0f * v_49), 0.0f))).xyz + textureSample(sourceTex, sourceSmp, (v_1 + vec2<f32>((2.0f * v_49), 0.0f))).xyz) + textureSample(sourceTex, sourceSmp, (v_1 + vec2<f32>(0.0f, (-2.0f * v_50)))).xyz) + textureSample(sourceTex, sourceSmp, (v_1 + vec2<f32>(0.0f, (2.0f * v_50)))).xyz) + (textureSample(sourceTex, sourceSmp, (v_1 + vec2<f32>(v_51, v_52))).xyz * 2.0f)) + (textureSample(sourceTex, sourceSmp, (v_1 + vec2<f32>(v_49, v_52))).xyz * 2.0f)) + (textureSample(sourceTex, sourceSmp, (v_1 + vec2<f32>(v_51, v_50))).xyz * 2.0f)) + (textureSample(sourceTex, sourceSmp, (v_1 + vec2<f32>(v_49, v_50))).xyz * 2.0f)) * vec3<f32>(0.08333333581686019897f));
        v_2 = vec4<f32>(v_53.x, v_53.y, v_53.z, 1.0f);
        break;
      }
      let v_54 = textureSample(sourceTex, sourceSmp, v_1);
      let v_55 = max(1.0f, max(v_54.x, max(v_54.y, v_54.z)));
      let v_56 = (((v_54.xyz / vec3<f32>(v_55, v_55, v_55)) + (textureSample(bloomTex, bloomSmp, v_1).xyz * PostFsUniforms.bloom_params.z)) * PostFsUniforms.grade_params.x);
      let v_57 = ((v_56 * PostFsUniforms.grade_gain.xyz) + (PostFsUniforms.grade_lift.xyz * max((vec3<f32>(1.0f) - v_56), vec3<f32>())));
      let v_58 = dot(v_57, vec3<f32>(0.29899999499320983887f, 0.58700001239776611328f, 0.11400000005960464478f));
      let v_59 = PostFsUniforms.grade_params.z;
      let v_60 = clamp((((mix(vec3<f32>(v_58, v_58, v_58), v_57, vec3<f32>(v_59, v_59, v_59)) - vec3<f32>(0.5f)) * PostFsUniforms.grade_params.y) + vec3<f32>(0.5f)), vec3<f32>(), vec3<f32>(1.0f));
      v_2 = vec4<f32>(v_60.x, v_60.y, v_60.z, 1.0f);
    }
  }
  v = v_2;
}

@fragment
fn main(@location(0u) v_61 : vec2<f32>) -> @location(0u) vec4<f32> {
  main_inner(v_61);
  return v;
}
