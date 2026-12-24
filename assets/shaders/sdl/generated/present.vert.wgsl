diagnostic(off, derivative_uniformity);

struct S {
  uv_transform : vec4<f32>,
}

@group(1u) @binding(0u) var<uniform> PresentVsUniforms : S;

var<private> v : vec4<f32>;

var<private> v_1 : vec2<f32>;

fn main_inner(v_2 : vec2<f32>, v_3 : vec2<f32>) {
  let v_4 = vec2<f32>(((v_3.x * PresentVsUniforms.uv_transform.x) + PresentVsUniforms.uv_transform.y), ((v_3.y * PresentVsUniforms.uv_transform.z) + PresentVsUniforms.uv_transform.w));
  v = vec4<f32>(v_2.x, v_2.y, 0.0f, 1.0f);
  v_1 = v_4;
}

struct tint_symbol_1 {
  @builtin(position)
  tint_symbol : vec4<f32>,
  @location(0u)
  m : vec2<f32>,
}

@vertex
fn main(@location(0u) v_5 : vec2<f32>, @location(1u) v_6 : vec2<f32>) -> tint_symbol_1 {
  main_inner(v_5, v_6);
  return tint_symbol_1(v, v_1);
}
