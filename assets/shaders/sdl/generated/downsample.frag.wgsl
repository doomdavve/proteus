diagnostic(off, derivative_uniformity);

@group(2u) @binding(0u) var sourceTex : texture_2d<f32>;

@group(2u) @binding(1u) var sourceSmp : sampler;

var<private> v : vec4<f32>;

fn main_inner(v_1 : vec2<f32>) {
  let v_2 = textureDimensions(sourceTex, 0i);
  let v_3 = max(vec2<f32>(f32(v_2.x), f32(v_2.y)), vec2<f32>(4.0f));
  let v_4 = max(floor((v_3 * 0.25f)), vec2<f32>(1.0f));
  let v_5 = (clamp(floor((v_1 * v_4)), vec2<f32>(), (v_4 - vec2<f32>(1.0f))) * 4.0f);
  v = ((((((((((((((((textureSampleLevel(sourceTex, sourceSmp, ((v_5 + vec2<f32>(0.5f)) / v_3), 0.0f) + textureSampleLevel(sourceTex, sourceSmp, ((v_5 + vec2<f32>(1.5f, 0.5f)) / v_3), 0.0f)) + textureSampleLevel(sourceTex, sourceSmp, ((v_5 + vec2<f32>(2.5f, 0.5f)) / v_3), 0.0f)) + textureSampleLevel(sourceTex, sourceSmp, ((v_5 + vec2<f32>(3.5f, 0.5f)) / v_3), 0.0f)) + textureSampleLevel(sourceTex, sourceSmp, ((v_5 + vec2<f32>(0.5f, 1.5f)) / v_3), 0.0f)) + textureSampleLevel(sourceTex, sourceSmp, ((v_5 + vec2<f32>(1.5f)) / v_3), 0.0f)) + textureSampleLevel(sourceTex, sourceSmp, ((v_5 + vec2<f32>(2.5f, 1.5f)) / v_3), 0.0f)) + textureSampleLevel(sourceTex, sourceSmp, ((v_5 + vec2<f32>(3.5f, 1.5f)) / v_3), 0.0f)) + textureSampleLevel(sourceTex, sourceSmp, ((v_5 + vec2<f32>(0.5f, 2.5f)) / v_3), 0.0f)) + textureSampleLevel(sourceTex, sourceSmp, ((v_5 + vec2<f32>(1.5f, 2.5f)) / v_3), 0.0f)) + textureSampleLevel(sourceTex, sourceSmp, ((v_5 + vec2<f32>(2.5f)) / v_3), 0.0f)) + textureSampleLevel(sourceTex, sourceSmp, ((v_5 + vec2<f32>(3.5f, 2.5f)) / v_3), 0.0f)) + textureSampleLevel(sourceTex, sourceSmp, ((v_5 + vec2<f32>(0.5f, 3.5f)) / v_3), 0.0f)) + textureSampleLevel(sourceTex, sourceSmp, ((v_5 + vec2<f32>(1.5f, 3.5f)) / v_3), 0.0f)) + textureSampleLevel(sourceTex, sourceSmp, ((v_5 + vec2<f32>(2.5f, 3.5f)) / v_3), 0.0f)) + textureSampleLevel(sourceTex, sourceSmp, ((v_5 + vec2<f32>(3.5f)) / v_3), 0.0f)) * vec4<f32>(0.0625f));
}

@fragment
fn main(@location(0u) v_6 : vec2<f32>) -> @location(0u) vec4<f32> {
  main_inner(v_6);
  return v;
}
