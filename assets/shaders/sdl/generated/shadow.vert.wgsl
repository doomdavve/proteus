diagnostic(off, derivative_uniformity);

struct S {
  light_view_projection : mat4x4<f32>,
}

@group(1u) @binding(0u) var<uniform> ShadowVsUniforms : S;

var<private> v : vec4<f32>;

fn main_inner(v_1 : vec3<f32>, v_2 : vec4<f32>, v_3 : vec4<f32>, v_4 : vec4<f32>, v_5 : vec4<f32>) {
  v = (((((v_2 * v_1.x) + (v_3 * v_1.y)) + (v_4 * v_1.z)) + v_5) * transpose(ShadowVsUniforms.light_view_projection));
}

@vertex
fn main(@location(0u) v_6 : vec3<f32>, @location(1u) v_7 : vec4<f32>, @location(2u) v_8 : vec4<f32>, @location(3u) v_9 : vec4<f32>, @location(4u) v_10 : vec4<f32>) -> @builtin(position) vec4<f32> {
  main_inner(v_6, v_7, v_8, v_9, v_10);
  return v;
}
