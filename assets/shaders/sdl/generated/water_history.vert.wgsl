diagnostic(off, derivative_uniformity);

struct S {
  mvp : mat4x4<f32>,
}

@group(1u) @binding(0u) var<uniform> WaterHistoryVsUniforms : S;

var<private> v : vec4<f32>;

fn main_inner(v_1 : vec3<f32>) {
  v = (vec4<f32>(v_1.x, v_1.y, v_1.z, 1.0f) * transpose(WaterHistoryVsUniforms.mvp));
}

@vertex
fn main(@location(0u) v_2 : vec3<f32>) -> @builtin(position) vec4<f32> {
  main_inner(v_2);
  return v;
}
