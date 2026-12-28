#version 450
layout(location = 0) in vec3 in_pos;
layout(location = 1) in vec3 in_normal;
layout(location = 2) in vec3 in_color;
layout(location = 3) in vec2 in_uv;
layout(location = 4) in mat4 in_model;   // per instance, locations 4..7
layout(location = 9) in vec4 in_tint;    // per instance

layout(location = 0) out vec3 v_world_pos;
layout(location = 1) out vec3 v_normal;
layout(location = 2) out vec3 v_color;
layout(location = 3) out vec2 v_uv;
layout(location = 4) out vec4 v_tint;

layout(set = 1, binding = 0) uniform UBO {
    mat4 vp;
} ubo;

void main() {
    vec4 world = in_model * vec4(in_pos, 1.0);
    gl_Position = ubo.vp * world;
    v_world_pos = world.xyz;
    v_normal    = transpose(inverse(mat3(in_model))) * in_normal;   // stretch is allowed
    v_color     = in_color;
    v_uv        = in_uv;
    v_tint      = in_tint;
}
