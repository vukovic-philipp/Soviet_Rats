#version 450
// RenderSettings::blur: eyes that cannot focus. A soft disc around every pixel, seen twice, darker towards the edges.
layout(location = 0) in vec2 v_uv;
layout(location = 0) out vec4 out_color;

layout(set = 2, binding = 0) uniform sampler2D u_scene;

layout(set = 3, binding = 0) uniform Blur {
    vec4 size;      // xy = radius of the disc, zw = half the distance between the two pictures (all in uv)
    vec4 params;    // x = strength 0..1
} blur;

void main() {
    const int TAPS = 28;
    vec3 sum = vec3(0.0);
    for (int i = 0; i < TAPS; i++) {
        float r = sqrt((float(i) + 0.5) / float(TAPS)), a = float(i) * 2.39996;     // golden angle: even everywhere
        vec2 at = v_uv + vec2(cos(a), sin(a)) * r * blur.size.xy;
        sum += texture(u_scene, at + blur.size.zw).rgb + texture(u_scene, at - blur.size.zw).rgb;
    }
    vec2 d = v_uv - 0.5;
    float edge = 1.0 - 0.75 * blur.params.x * smoothstep(0.12, 0.5, dot(d, d));
    out_color = vec4(sum / float(2 * TAPS) * edge, 1.0);
}
