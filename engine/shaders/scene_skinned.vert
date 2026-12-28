#version 450
// scene.vert for a mesh bent by a skeleton. Keep the two alike.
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

layout(location = 10) in uvec4 in_joints;      // which joints move this vertex
layout(location = 11) in vec4 in_weights;      // and how much
layout(location = 12) in uvec4 in_first;       // per instance: x = its first matrix

layout(std430, set = 0, binding = 0) readonly buffer Joints { mat4 joints[]; };

mat4 skin() {
    return in_weights.x * joints[in_first.x + in_joints.x] + in_weights.y * joints[in_first.x + in_joints.y]
         + in_weights.z * joints[in_first.x + in_joints.z] + in_weights.w * joints[in_first.x + in_joints.w];
}

layout(set = 1, binding = 0) uniform UBO {
    mat4 vp;
} ubo;

void main() {
    mat4 model = in_model * skin();
    vec4 world = model * vec4(in_pos, 1.0);
    gl_Position = ubo.vp * world;
    v_world_pos = world.xyz;
    v_normal    = transpose(inverse(mat3(model))) * in_normal;   // stretch is allowed
    v_color     = in_color;
    v_uv        = in_uv;
    v_tint      = in_tint;
}
