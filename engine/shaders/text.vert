#version 450
layout(location = 0) in vec2 in_pos;     // window pixels, origin top-left
layout(location = 1) in vec2 in_uv;
layout(location = 2) in vec4 in_color;
layout(location = 3) in vec4 in_shape;

layout(location = 0) out vec2 v_uv;
layout(location = 1) out vec4 v_color;
layout(location = 2) flat out vec4 v_shape;

layout(set = 1, binding = 0) uniform UBO {
    vec2 screen;   // window size in pixels
} ubo;

void main() {
    vec2 ndc = in_pos / ubo.screen * 2.0 - 1.0;
    gl_Position = vec4(ndc.x, -ndc.y, 0.0, 1.0);   // SDL GPU clip space is y-up
    v_uv = in_uv;
    v_color = in_color;
    v_shape = in_shape;
}
