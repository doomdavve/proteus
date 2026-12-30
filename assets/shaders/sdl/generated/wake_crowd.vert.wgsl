diagnostic(off, derivative_uniformity);

struct WakePiece {
  place : vec4<f32>,
  shape : vec4<f32>,
}

struct S {
  tint_symbol : array<WakePiece>,
}

@group(0u) @binding(0u) var<storage, read> pieces : S;

struct S_1 {
  field : vec4<f32>,
}

@group(1u) @binding(0u) var<uniform> WakeCrowdVsUniforms : S_1;

var<private> v : vec4<f32>;

var<private> v_1 : vec2<f32>;

var<private> v_2 : vec4<f32>;

var<private> v_3 : vec4<f32>;

var<private> v_4 : vec2<f32>;

fn main_inner(v_5 : u32, v_6 : u32) {
  var CORNERS : array<vec2<f32>, 6u>;
  CORNERS = array<vec2<f32>, 6u>(vec2<f32>(-1.0f, 0.0f), vec2<f32>(-1.0f, 1.0f), vec2<f32>(1.0f), vec2<f32>(-1.0f, 0.0f), vec2<f32>(1.0f), vec2<f32>(1.0f, 0.0f));
  let v_7 = pieces.tint_symbol[v_6].place;
  let v_8 = pieces.tint_symbol[v_6].shape;
  let v_9 = v_8.x;
  let v_10 = (v_9 * v_8.w);
  let v_11 = v_8.y;
  let v_12 = max((v_11 - v_10), 0.0f);
  let v_13 = min((v_11 + v_10), (WakeCrowdVsUniforms.field.w - v_10));
  let v_14 = ((2.40000009536743164062f * v_12) - 6.09999990463256835938f);
  var v_15 : f32;
  if ((v_14 > 0.5f)) {
    v_15 = sqrt(((v_14 * v_14) - 0.25f));
  } else {
    v_15 = 0.0f;
  }
  let v_16 = v_15;
  let v_17 = CORNERS[(v_5 % 6u)];
  let v_18 = (mix(v_16, ((2.40000009536743164062f * v_13) + 2.90000009536743164062f), v_17.y) * select(-1.0f, 1.0f, (v_5 < 6u)));
  var v_19 : f32;
  if ((v_12 < v_13)) {
    v_19 = (v_17.x * v_9);
  } else {
    v_19 = 0.0f;
  }
  let v_20 = ((v_7.xy + (v_7.zw * v_19)) + (vec2<f32>(-(v_7.w), v_7.z) * v_18));
  let v_21 = (v_20 - WakeCrowdVsUniforms.field.xy);
  let v_22 = WakeCrowdVsUniforms.field.z;
  let v_23 = (v_21 / vec2<f32>(v_22, v_22));
  v = vec4<f32>(((2.0f * v_23.x) - 1.0f), (1.0f - (2.0f * v_23.y)), 0.5f, 1.0f);
  v_1 = v_20;
  v_2 = v_7;
  v_3 = v_8;
  v_4 = v_23;
}

struct tint_symbol_2 {
  @builtin(position)
  tint_symbol_1 : vec4<f32>,
  @location(0u)
  m : vec2<f32>,
  @location(1u) @interpolate(flat)
  m_1 : vec4<f32>,
  @location(2u) @interpolate(flat)
  m_2 : vec4<f32>,
  @location(3u)
  m_3 : vec2<f32>,
}

@vertex
fn main(@builtin(vertex_index) v_24 : u32, @builtin(instance_index) v_25 : u32) -> tint_symbol_2 {
  main_inner(v_24, v_25);
  return tint_symbol_2(v, v_1, v_2, v_3, v_4);
}
