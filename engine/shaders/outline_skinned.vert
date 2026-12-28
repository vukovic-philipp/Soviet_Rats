#version 450
// outline.vert for a mesh bent by a skeleton. Keep the two alike.
layout(location = 0) in vec3 in_pos;
layout(location = 4) in mat4 in_model;   // per instance, locations 4..7
layout(location = 8) in vec3 in_smooth;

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
    vec4 cam_pos;
} ubo;

void main() {
    mat4 model = in_model * skin();
    vec4 world = model * vec4(in_pos, 1.0);
    vec3 n = normalize(transpose(inverse(mat3(model))) * in_smooth);
    float width = clamp(distance(world.xyz, ubo.cam_pos.xyz) * 0.0022, 0.008, 0.05);
    gl_Position = ubo.vp * vec4(world.xyz + n * width, 1.0);
}
