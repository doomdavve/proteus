diagnostic(off, derivative_uniformity);

struct S {
  mvp : mat4x4<f32>,
}

@group(1u) @binding(0u) var<uniform> WakeStampVsUniforms : S;

var<private> v : vec4<f32>;

var<private> v_1 : vec2<f32>;

var<private> v_2 : i32;

fn main_inner(v_3 : vec2<f32>, v_4 : vec2<f32>, v_5 : f32) {
  v = (vec4<f32>(v_3.x, v_3.y, 0.0f, 1.0f) * transpose(WakeStampVsUniforms.mvp));
  v_1 = v_4;
  v_2 = i32((v_5 + 0.5f));
}

struct tint_symbol_1 {
  @builtin(position)
  tint_symbol : vec4<f32>,
  @location(0u)
  m : vec2<f32>,
  @location(1u) @interpolate(flat)
  m_1 : i32,
}

@vertex
fn main(@location(0u) v_6 : vec2<f32>, @location(1u) v_7 : vec2<f32>, @location(2u) v_8 : f32) -> tint_symbol_1 {
  main_inner(v_6, v_7, v_8);
  return tint_symbol_1(v, v_1, v_2);
}
