#version 450
layout(location = 0) in vec3 in_pos;
layout(location = 4) in mat4 in_model;   // per instance, locations 4..7

layout(set = 1, binding = 0) uniform UBO {
    mat4 vp;   // light view-projection
} ubo;

void main() {
    gl_Position = ubo.vp * in_model * vec4(in_pos, 1.0);
}
