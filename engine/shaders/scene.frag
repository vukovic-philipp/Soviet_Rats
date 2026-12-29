#version 450
layout(location = 0) in vec3 v_world_pos;
layout(location = 1) in vec3 v_normal;
layout(location = 2) in vec3 v_color;
layout(location = 3) in vec2 v_uv;
layout(location = 4) in vec4 v_tint;
layout(location = 0) out vec4 out_color;

layout(set = 2, binding = 0) uniform sampler2D u_tex;
layout(set = 2, binding = 1) uniform sampler2D u_shadow;

struct LightData {
    vec4 pos_type;      // xyz = direction TOWARD the light (type 0) or world position (type 1), w = type
    vec4 color_range;   // rgb = color * intensity, a = range (point lights)
};

layout(set = 3, binding = 0) uniform Frame {   // SDL3 GPU: fragment uniforms are set 3
    mat4 light_vp;
    vec4 ambient;
    vec4 cam_pos;
    vec4 params;        // x = light count, y = shadows on, z = shadow texel size, w = depth bias
    vec4 fog;           // rgb = colour, w = distance where it is thickest (0 = off)
    LightData lights[8];
} frame;

layout(set = 3, binding = 1) uniform Material {
    vec4 base_color;
    vec4 params;        // unused by the toon model
} mat;

float shadow_factor(vec3 world, vec3 N) {
    if (frame.params.y < 0.5) return 1.0;
    vec4 lp = frame.light_vp * vec4(world + N * 0.04, 1.0);   // small normal offset against acne
    vec3 p = lp.xyz / lp.w;
    vec2 uv = vec2(p.x * 0.5 + 0.5, 0.5 - p.y * 0.5);
    if (p.z > 1.0 || uv.x < 0.0 || uv.x > 1.0 || uv.y < 0.0 || uv.y > 1.0) return 1.0;

    float texel = frame.params.z;
    float lit = 0.0;
    for (int x = -1; x <= 1; x++)
        for (int y = -1; y <= 1; y++) {
            float d = texture(u_shadow, uv + vec2(x, y) * texel).r;
            lit += (p.z - frame.params.w > d) ? 0.0 : 1.0;
        }
    return lit / 9.0;
}

void main() {
    vec3 N = normalize(v_normal);
    vec3 albedo = texture(u_tex, v_uv).rgb * v_color * mat.base_color.rgb * v_tint.rgb;
    vec3 light = frame.ambient.rgb;
    bool soft = v_tint.a < 0.0;                    // Renderable::soft: smoke and steam

    int count = int(frame.params.x);
    for (int i = 0; i < count; i++) {
        vec3 L;
        float atten = 1.0;
        if (frame.lights[i].pos_type.w < 0.5) {
            L = normalize(frame.lights[i].pos_type.xyz);
            if (i == 0 && !soft) atten = shadow_factor(v_world_pos, N);   // light 0 is the shadow caster
        } else {
            vec3 d = frame.lights[i].pos_type.xyz - v_world_pos;
            float r = frame.lights[i].color_range.a;
            float f = clamp(1.0 - dot(d, d) / (r * r), 0.0, 1.0);
            atten = f * f;
            L = normalize(d);
        }
        // two hard bands instead of a smooth gradient
        float ndl = dot(N, L) * atten;
        float band = 0.65 * smoothstep(0.02, 0.08, ndl) + 0.35 * smoothstep(0.55, 0.6, ndl);
        if (soft) band = (0.5 + 0.5 * dot(N, L)) * atten;   // light goes through it
        light += frame.lights[i].color_range.rgb * band;
    }
    vec3 color = albedo * light;
    if (frame.fog.w > 0.0)
        color = mix(color, frame.fog.rgb, 0.8 * smoothstep(0.25 * frame.fog.w, frame.fog.w, distance(v_world_pos, frame.cam_pos.xyz)));
    float alpha = v_tint.a;
    if (soft) {
        float facing = max(dot(N, normalize(frame.cam_pos.xyz - v_world_pos)), 0.0);
        alpha = -alpha * facing * facing;          // thin at the rim, so it has no edge
    }
    out_color = vec4(color, alpha);
}
