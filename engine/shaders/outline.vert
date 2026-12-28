#version 450
layout(location = 0) in vec3 in_pos;
layout(location = 4) in mat4 in_model;   // per instance, locations 4..7
layout(location = 8) in vec3 in_smooth;

layout(set = 1, binding = 0) uniform UBO {
    mat4 vp;
    vec4 cam_pos;
} ubo;

void main() {
    vec4 world = in_model * vec4(in_pos, 1.0);
    vec3 n = normalize(transpose(inverse(mat3(in_model))) * in_smooth);
    float width = clamp(distance(world.xyz, ubo.cam_pos.xyz) * 0.0022, 0.008, 0.05);
    gl_Position = ubo.vp * vec4(world.xyz + n * width, 1.0);
}
