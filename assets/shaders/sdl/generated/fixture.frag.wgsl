diagnostic(off, derivative_uniformity);

@group(2u) @binding(0u) var albedoTex : texture_2d<f32>;

@group(2u) @binding(1u) var albedoSmp : sampler;

struct S {
  col_diffuse : vec4<f32>,
}

@group(3u) @binding(0u) var<uniform> FixtureFsUniforms : S;

var<private> v : vec4<f32>;

fn main_inner(v_1 : vec2<f32>, v_2 : vec4<f32>) {
  v = ((textureSample(albedoTex, albedoSmp, v_1) * FixtureFsUniforms.col_diffuse) * v_2);
}

@fragment
fn main(@location(0u) v_3 : vec2<f32>, @location(1u) v_4 : vec4<f32>) -> @location(0u) vec4<f32> {
  main_inner(v_3, v_4);
  return v;
}
