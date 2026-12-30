diagnostic(off, derivative_uniformity);

struct S {
  field : vec4<f32>,
}

@group(3u) @binding(0u) var<uniform> WakeCrowdFsUniforms : S;

var<private> v : vec4<f32>;

fn main_inner(v_1 : vec2<f32>, v_2 : vec4<f32>, v_3 : vec4<f32>, v_4 : vec2<f32>) {
  let v_5 = (min(v_4, (vec2<f32>(1.0f) - v_4)) * WakeCrowdFsUniforms.field.z);
  let v_6 = WakeCrowdFsUniforms.field.w;
  var v_7 : vec4<f32>;
  switch(0u) {
    default: {
      let v_8 = (v_1 - v_2.xy);
      let v_9 = v_2.zw;
      let v_10 = dot(v_8, v_9);
      let v_11 = v_3.x;
      if ((abs(v_10) >= v_11)) {
        v_7 = vec4<f32>();
        break;
      }
      let v_12 = vec2<f32>(-(v_2.w), v_2.z);
      let v_13 = dot(v_8, v_12);
      let v_14 = sqrt(((v_13 * v_13) + 0.25f));
      let v_15 = v_3.y;
      let v_16 = v_3.w;
      let v_17 = (v_15 - (v_10 * v_16));
      let v_18 = ((v_14 - 0.89999997615814208984f) - (2.40000009536743164062f * v_17));
      var v_19 : bool;
      if (!((v_18 <= -7.0f))) {
        v_19 = (v_18 >= 2.0f);
      } else {
        v_19 = true;
      }
      if (v_19) {
        v_7 = vec4<f32>();
        break;
      }
      let v_20 = (0.25f + (0.25f * step(0.0f, v_18)));
      let v_21 = (v_18 * v_18);
      let v_22 = max(0.0f, (1.0f - ((v_21 * v_20) * v_20)));
      let v_23 = (v_18 + 4.5f);
      let v_24 = max(0.0f, (1.0f - ((v_23 * v_23) * 0.15999999642372131348f)));
      let v_25 = (((v_22 * v_22) * v_22) - (((0.28000000119209289551f * v_24) * v_24) * v_24));
      let v_26 = clamp((v_17 * 1.53846156597137451172f), 0.0f, 1.0f);
      let v_27 = (0.25f * v_6);
      let v_28 = clamp(((v_17 - ((0.75f * v_6) - (v_11 * v_16))) / v_27), 0.0f, 1.0f);
      let v_29 = ((v_26 * v_26) * (3.0f - (2.0f * v_26)));
      let v_30 = (1.0f - ((v_28 * v_28) * (3.0f - (2.0f * v_28))));
      let v_31 = smoothstep(0.0f, 0.30000001192092895508f, v_15);
      let v_32 = ((v_31 * v_29) * v_30);
      let v_33 = (1.57079637050628662109f * (v_10 / v_11));
      let v_34 = cos(v_33);
      let v_35 = (v_34 * v_34);
      let v_36 = ((((v_9 * ((((-3.14159274101257324219f / v_11) * v_34) * sin(v_33)) * v_25)) + (((v_12 * (v_13 / v_14)) + (v_9 * (2.40000009536743164062f * v_16))) * (v_35 * ((((((-6.0f * v_18) * v_20) * v_20) * v_22) * v_22) + (((v_23 * 0.26879999041557312012f) * v_24) * v_24))))) * v_32) - (v_9 * (((v_16 * v_35) * v_25) * (v_31 * (((((6.0f * v_26) * (1.0f - v_26)) * 1.53846156597137451172f) * v_30) - ((((v_29 * 6.0f) * v_28) * (1.0f - v_28)) / v_27))))));
      let v_37 = max(0.0f, (1.0f - (v_21 * 4.93827152252197265625f)));
      let v_38 = ((0.55000001192092895508f + (0.22499999403953552246f * sin(((2.29999995231628417969f * v_10) + (3.0f * v_17))))) + (0.22499999403953552246f * sin(((5.09999990463256835938f * v_10) - (4.19999980926513671875f * v_17)))));
      let v_39 = v_3.z;
      let v_40 = (vec3<f32>(((v_32 * v_35) * v_25), v_36.x, v_36.y) * v_39);
      v_7 = vec4<f32>(v_40.x, v_40.y, v_40.z, ((((((clamp((v_39 * 0.55555558204650878906f), 0.0f, 1.0f) * v_35) * v_32) * v_37) * v_37) * v_37) * v_38));
    }
  }
  v = (v_7 * smoothstep(0.0f, 24.0f, min(v_5.x, v_5.y)));
}

@fragment
fn main(@location(0u) v_41 : vec2<f32>, @location(1u) @interpolate(flat) v_42 : vec4<f32>, @location(2u) @interpolate(flat) v_43 : vec4<f32>, @location(3u) v_44 : vec2<f32>) -> @location(0u) vec4<f32> {
  main_inner(v_41, v_42, v_43, v_44);
  return v;
}
