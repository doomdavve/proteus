@vs vs
in vec2 position;
in vec2 texcoord;
in vec2 scale_offset;
out vec2 uv;
void main() {
    gl_Position = vec4(position.x * scale_offset.x + scale_offset.y, position.y, 0.0, 1.0);
    uv = texcoord;
}
@end

@fs sample_fs
layout(binding=0) uniform texture2D tex;
layout(binding=0) uniform sampler smp;
in vec2 uv;
out vec4 color;
void main() {
    color = texture(sampler2D(tex, smp), uv);
}
@end

@fs resolve_fs
layout(binding=0) uniform texture2D tex;
layout(binding=0) uniform sampler smp;
in vec2 uv;
out vec4 color;
void main() {
    color = vec4(0.5 * texture(sampler2D(tex, smp), uv).rgb, 1.0);
}
@end

@program textured vs sample_fs
@program resolve vs resolve_fs
