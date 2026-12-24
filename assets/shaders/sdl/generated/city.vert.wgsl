diagnostic(off, derivative_uniformity);

struct S {
  view_projection : mat4x4<f32>,
  facade_pass : i32,
  pad0 : i32,
  pad1 : i32,
  pad2 : i32,
}

@group(1u) @binding(0u) var<uniform> CityVsUniforms : S;

var<private> v : vec4<f32>;

var<private> v_1 : vec2<f32>;

var<private> v_2 : vec4<f32>;

var<private> v_3 : vec3<f32>;

var<private> v_4 : vec3<f32>;

var<private> v_5 : f32;

var<private> v_6 : vec4<f32>;

var<private> v_7 : i32;

var<private> v_8 : i32;

fn main_inner(v_9 : vec3<f32>, v_10 : vec4<f32>, v_11 : vec2<f32>, v_12 : vec4<f32>, v_13 : vec4<f32>, v_14 : vec4<f32>, v_15 : vec4<f32>, v_16 : vec4<f32>, v_17 : vec3<f32>, v_18 : vec3<f32>, v_19 : vec3<f32>, v_20 : vec4<f32>, v_21 : f32) {
  let v_22 = ((((v_13 * v_9.x) + (v_14 * v_9.y)) + (v_15 * v_9.z)) + v_16);
  let v_23 = v_10.xyz;
  var v_24 : vec3<f32>;
  var v_25 : i32;
  if ((CityVsUniforms.facade_pass != 0i)) {
    var v_26 : vec3<f32> = v_23;
    v_26.y = 0.0f;
    v_24 = v_26;
    v_25 = i32((v_10.y + 0.5f));
  } else {
    v_24 = v_23;
    v_25 = 0i;
  }
  let v_27 = v_25;
  let v_28 = v_24;
  let v_29 = (((v_17 * v_28.x) + (v_18 * v_28.y)) + (v_19 * v_28.z));
  let v_30 = length(v_29);
  let v_31 = (v_22 * transpose(CityVsUniforms.view_projection));
  var v_32 : vec3<f32>;
  if ((v_30 > 0.00000099999999747524f)) {
    v_32 = (v_29 / vec3<f32>(v_30, v_30, v_30));
  } else {
    v_32 = vec3<f32>(0.0f, 1.0f, 0.0f);
  }
  let v_33 = v_32;
  let v_34 = clamp(((v_10.w - 1.0f) * 0.0039215688593685627f), 0.0f, 1.0f);
  let v_35 = select(0i, 1i, (v_21 > 0.5f));
  v = v_31;
  v_1 = v_11;
  v_2 = v_12;
  v_3 = v_22.xyz;
  v_4 = v_33;
  v_5 = v_34;
  v_6 = v_20;
  v_7 = v_35;
  v_8 = v_27;
}

struct tint_symbol_1 {
  @builtin(position)
  tint_symbol : vec4<f32>,
  @location(0u)
  m : vec2<f32>,
  @location(1u)
  m_1 : vec4<f32>,
  @location(2u)
  m_2 : vec3<f32>,
  @location(3u)
  m_3 : vec3<f32>,
  @location(4u)
  m_4 : f32,
  @location(5u) @interpolate(flat)
  m_5 : vec4<f32>,
  @location(6u) @interpolate(flat)
  m_6 : i32,
  @location(7u) @interpolate(flat)
  m_7 : i32,
}

@vertex
fn main(@location(0u) v_36 : vec3<f32>, @location(1u) v_37 : vec4<f32>, @location(2u) v_38 : vec2<f32>, @location(3u) v_39 : vec4<f32>, @location(4u) v_40 : vec4<f32>, @location(5u) v_41 : vec4<f32>, @location(6u) v_42 : vec4<f32>, @location(7u) v_43 : vec4<f32>, @location(8u) v_44 : vec3<f32>, @location(9u) v_45 : vec3<f32>, @location(10u) v_46 : vec3<f32>, @location(11u) v_47 : vec4<f32>, @location(12u) v_48 : f32) -> tint_symbol_1 {
  main_inner(v_36, v_37, v_38, v_39, v_40, v_41, v_42, v_43, v_44, v_45, v_46, v_47, v_48);
  return tint_symbol_1(v, v_1, v_2, v_3, v_4, v_5, v_6, v_7, v_8);
}
