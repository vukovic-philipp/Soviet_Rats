#version 450
layout(location = 0) in vec2 v_uv;       // atlas position, or for a box: pixels from its centre
layout(location = 1) in vec4 v_color;
layout(location = 2) flat in vec4 v_shape;   // see TextVertex: box when x > 0, picture when x < -1.5, solid when x < 0, else a glyph
layout(location = 0) out vec4 out_color;

layout(set = 2, binding = 0) uniform sampler2D u_atlas;   // R8 coverage; for a picture its colours

void main() {
    if (v_shape.x < -1.5) {
        out_color = vec4(texture(u_atlas, v_uv).rgb * v_color.rgb, v_color.a);
        return;
    }
    float coverage = texture(u_atlas, v_uv).r;
    if (v_shape.x > 0.0) {
        vec2 d = abs(v_uv) - v_shape.xy + v_shape.z;
        float outside = length(max(d, 0.0)) + min(max(d.x, d.y), 0.0) - v_shape.z;   // pixels to the edge
        coverage = v_shape.w > 0.0 ? 1.0 - smoothstep(-v_shape.w, v_shape.w, outside) : clamp(0.5 - outside, 0.0, 1.0);
    } else if (v_shape.x < 0.0) {
        coverage = 1.0;
    }
    out_color = vec4(v_color.rgb, v_color.a * coverage);
}
