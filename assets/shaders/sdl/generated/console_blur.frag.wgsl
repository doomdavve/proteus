diagnostic(off, derivative_uniformity);

@group(2u) @binding(0u) var sourceTex : texture_2d<f32>;

@group(2u) @binding(1u) var sourceSmp : sampler;

struct S {
  texel_size : vec4<f32>,
}

@group(3u) @binding(0u) var<uniform> ConsoleBlurFsUniforms : S;

var<private> v : vec4<f32>;

fn main_inner(v_1 : vec2<f32>) {
  let v_2 = ConsoleBlurFsUniforms.texel_size.xy;
  let v_3 = (v_2 * 0.5f);
  let v_4 = (vec2<f32>(1.0f) - v_3);
  let v_5 = clamp((v_1 + ((vec2<f32>(-1.0f) * v_2) * 1.5f)), v_3, v_4);
  let v_6 = (textureSample(sourceTex, sourceSmp, v_5) * 1.0f);
  let v_7 = clamp((v_1 + ((vec2<f32>(0.0f, -1.0f) * v_2) * 1.5f)), v_3, v_4);
  let v_8 = (v_6 + (textureSample(sourceTex, sourceSmp, v_7) * 2.0f));
  let v_9 = clamp((v_1 + ((vec2<f32>(1.0f, -1.0f) * v_2) * 1.5f)), v_3, v_4);
  let v_10 = (v_8 + (textureSample(sourceTex, sourceSmp, v_9) * 1.0f));
  let v_11 = clamp((v_1 + ((vec2<f32>(-1.0f, 0.0f) * v_2) * 1.5f)), v_3, v_4);
  let v_12 = (v_10 + (textureSample(sourceTex, sourceSmp, v_11) * 2.0f));
  let v_13 = clamp(v_1, v_3, v_4);
  let v_14 = (v_12 + (textureSample(sourceTex, sourceSmp, v_13) * 4.0f));
  let v_15 = clamp((v_1 + ((vec2<f32>(1.0f, 0.0f) * v_2) * 1.5f)), v_3, v_4);
  let v_16 = (v_14 + (textureSample(sourceTex, sourceSmp, v_15) * 2.0f));
  let v_17 = clamp((v_1 + ((vec2<f32>(-1.0f, 1.0f) * v_2) * 1.5f)), v_3, v_4);
  let v_18 = (v_16 + (textureSample(sourceTex, sourceSmp, v_17) * 1.0f));
  let v_19 = clamp((v_1 + ((vec2<f32>(0.0f, 1.0f) * v_2) * 1.5f)), v_3, v_4);
  let v_20 = (v_18 + (textureSample(sourceTex, sourceSmp, v_19) * 2.0f));
  let v_21 = clamp((v_1 + (v_2 * 1.5f)), v_3, v_4);
  v = ((v_20 + (textureSample(sourceTex, sourceSmp, v_21) * 1.0f)) * vec4<f32>(0.0625f));
}

@fragment
fn main(@location(0u) v_22 : vec2<f32>) -> @location(0u) vec4<f32> {
  main_inner(v_22);
  return v;
}
