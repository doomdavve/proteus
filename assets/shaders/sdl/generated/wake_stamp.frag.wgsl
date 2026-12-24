diagnostic(off, derivative_uniformity);

@group(2u) @binding(0u) var objectWakeData : texture_2d<f32>;

@group(2u) @binding(1u) var objectWakeSmp : sampler;

@group(2u) @binding(2u) var probeField : texture_2d<f32>;

@group(2u) @binding(3u) var probeFieldSmp : sampler;

struct S {
  probeValue : vec4<f32>,
  stampParams : vec4<i32>,
  wakeLives : vec4<f32>,
}

@group(3u) @binding(0u) var<uniform> WakeStampFsUniforms : S;

var<private> v : vec4<f32>;

fn main_inner(v_1 : vec2<f32>, v_2 : i32) {
  var v_3 : vec4<f32>;
  switch(0u) {
    default: {
      let v_4 = WakeStampFsUniforms.stampParams.x;
      if ((v_4 == 1i)) {
        v_3 = WakeStampFsUniforms.probeValue;
        break;
      }
      if ((v_4 == 2i)) {
        let v_5 = textureDimensions(probeField, 0i);
        let v_6 = abs((textureSampleLevel(probeField, probeFieldSmp, (vec2<f32>(0.5f) / vec2<f32>(f32(v_5.x), f32(v_5.y))), 0.0f) - WakeStampFsUniforms.probeValue));
        let v_7 = (max(max(v_6.x, v_6.y), max(v_6.z, v_6.w)) < 0.00100000004749745131f);
        v_3 = select(vec4<f32>(0.0f, 0.0f, 0.0f, 1.0f), vec4<f32>(1.0f), vec4<bool>(v_7, v_7, v_7, v_7));
        break;
      }
      let v_8 = textureDimensions(objectWakeData, 0i);
      let v_9 = vec2<f32>(f32(v_8.x), f32(v_8.y));
      let v_10 = f32(v_2);
      let v_11 = textureSampleLevel(objectWakeData, objectWakeSmp, ((vec2<f32>(v_10, 0.0f) + vec2<f32>(0.5f)) / v_9), 0.0f);
      let v_12 = textureSampleLevel(objectWakeData, objectWakeSmp, ((vec2<f32>(v_10, 1.0f) + vec2<f32>(0.5f)) / v_9), 0.0f);
      var v_13 : bool;
      if ((v_2 >= WakeStampFsUniforms.stampParams.y)) {
        v_13 = (WakeStampFsUniforms.wakeLives.y > 0.0f);
      } else {
        v_13 = false;
      }
      var v_14 : f32;
      if (v_13) {
        v_14 = WakeStampFsUniforms.wakeLives.y;
      } else {
        v_14 = WakeStampFsUniforms.wakeLives.x;
      }
      let v_15 = v_14;
      var v_16 : vec4<f32>;
      switch(0u) {
        default: {
          let v_17 = (v_1 - v_11.xy);
          let v_18 = v_11.zw;
          let v_19 = dot(v_17, v_18);
          let v_20 = v_12.x;
          if ((abs(v_19) >= v_20)) {
            v_16 = vec4<f32>();
            break;
          }
          let v_21 = vec2<f32>(-(v_11.w), v_11.z);
          let v_22 = dot(v_17, v_21);
          let v_23 = sqrt(((v_22 * v_22) + 0.25f));
          let v_24 = v_12.y;
          let v_25 = v_12.w;
          let v_26 = (v_24 - (v_19 * v_25));
          let v_27 = ((v_23 - 0.89999997615814208984f) - (2.40000009536743164062f * v_26));
          var v_28 : bool;
          if (!((v_27 <= -7.0f))) {
            v_28 = (v_27 >= 2.0f);
          } else {
            v_28 = true;
          }
          if (v_28) {
            v_16 = vec4<f32>();
            break;
          }
          let v_29 = (0.25f + (0.25f * step(0.0f, v_27)));
          let v_30 = (v_27 * v_27);
          let v_31 = max(0.0f, (1.0f - ((v_30 * v_29) * v_29)));
          let v_32 = (v_27 + 4.5f);
          let v_33 = max(0.0f, (1.0f - ((v_32 * v_32) * 0.15999999642372131348f)));
          let v_34 = (((v_31 * v_31) * v_31) - (((0.28000000119209289551f * v_33) * v_33) * v_33));
          let v_35 = clamp((v_26 * 1.53846156597137451172f), 0.0f, 1.0f);
          let v_36 = (0.25f * v_15);
          let v_37 = clamp(((v_26 - ((0.75f * v_15) - (v_20 * v_25))) / v_36), 0.0f, 1.0f);
          let v_38 = ((v_35 * v_35) * (3.0f - (2.0f * v_35)));
          let v_39 = (1.0f - ((v_37 * v_37) * (3.0f - (2.0f * v_37))));
          let v_40 = smoothstep(0.0f, 0.30000001192092895508f, v_24);
          let v_41 = ((v_40 * v_38) * v_39);
          let v_42 = (1.57079637050628662109f * (v_19 / v_20));
          let v_43 = cos(v_42);
          let v_44 = (v_43 * v_43);
          let v_45 = ((((v_18 * ((((-3.14159274101257324219f / v_20) * v_43) * sin(v_42)) * v_34)) + (((v_21 * (v_22 / v_23)) + (v_18 * (2.40000009536743164062f * v_25))) * (v_44 * ((((((-6.0f * v_27) * v_29) * v_29) * v_31) * v_31) + (((v_32 * 0.26879999041557312012f) * v_33) * v_33))))) * v_41) - (v_18 * (((v_25 * v_44) * v_34) * (v_40 * (((((6.0f * v_35) * (1.0f - v_35)) * 1.53846156597137451172f) * v_39) - ((((v_38 * 6.0f) * v_37) * (1.0f - v_37)) / v_36))))));
          let v_46 = max(0.0f, (1.0f - (v_30 * 4.93827152252197265625f)));
          let v_47 = ((0.55000001192092895508f + (0.22499999403953552246f * sin(((2.29999995231628417969f * v_19) + (3.0f * v_26))))) + (0.22499999403953552246f * sin(((5.09999990463256835938f * v_19) - (4.19999980926513671875f * v_26)))));
          let v_48 = v_12.z;
          let v_49 = (vec3<f32>(((v_41 * v_44) * v_34), v_45.x, v_45.y) * v_48);
          v_16 = vec4<f32>(v_49.x, v_49.y, v_49.z, ((((((clamp((v_48 * 0.55555558204650878906f), 0.0f, 1.0f) * v_44) * v_41) * v_46) * v_46) * v_46) * v_47));
        }
      }
      let v_50 = v_16;
      var v_51 : vec4<f32>;
      if ((WakeStampFsUniforms.stampParams.z != 0i)) {
        v_51 = max(v_50, vec4<f32>());
      } else {
        v_51 = v_50;
      }
      v_3 = v_51;
    }
  }
  v = v_3;
}

@fragment
fn main(@location(0u) v_52 : vec2<f32>, @location(1u) @interpolate(flat) v_53 : i32) -> @location(0u) vec4<f32> {
  main_inner(v_52, v_53);
  return v;
}
