diagnostic(off, derivative_uniformity);

@group(2u) @binding(0u) var sceneTex : texture_2d<f32>;

@group(2u) @binding(1u) var sceneSmp : sampler;

struct S {
  tint : vec4<f32>,
}

@group(3u) @binding(0u) var<uniform> PresentFsUniforms : S;

var<private> v : vec4<f32>;

fn main_inner(v_1 : vec2<f32>) {
  v = (textureSample(sceneTex, sceneSmp, v_1) * PresentFsUniforms.tint);
}

@fragment
fn main(@location(0u) v_2 : vec2<f32>) -> @location(0u) vec4<f32> {
  main_inner(v_2);
  return v;
}
