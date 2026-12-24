diagnostic(off, derivative_uniformity);

struct S {
  pos_rect : vec4<f32>,
  uv_rect : vec4<f32>,
  target_inv_size : vec4<f32>,
}

@group(1u) @binding(0u) var<uniform> ConsoleBlurVsUniforms : S;

var<private> v : vec4<f32>;

var<private> v_1 : vec2<f32>;

fn main_inner(v_2 : vec2<f32>) {
  let v_3 = ConsoleBlurVsUniforms.pos_rect;
  let v_4 = (v_3.xy + (v_2 * v_3.zw));
  let v_5 = vec4<f32>((((v_4.x * 2.0f) * ConsoleBlurVsUniforms.target_inv_size.x) - 1.0f), (1.0f - ((v_4.y * 2.0f) * ConsoleBlurVsUniforms.target_inv_size.y)), 0.0f, 1.0f);
  let v_6 = ConsoleBlurVsUniforms.uv_rect;
  v = v_5;
  v_1 = (v_6.xy + (v_2 * v_6.zw));
}

struct tint_symbol_1 {
  @builtin(position)
  tint_symbol : vec4<f32>,
  @location(0u)
  m : vec2<f32>,
}

@vertex
fn main(@location(1u) v_7 : vec2<f32>) -> tint_symbol_1 {
  main_inner(v_7);
  return tint_symbol_1(v, v_1);
}
