#version 330 core
in vec2 v_uv;
in vec4 v_color;
in float v_life;
uniform sampler2D u_texture;
uniform float u_stardust_blend;
out vec4 fragment_color;
void main()
{
    // 沿用 B2 的按原纹理 alpha 形状外扩方案，保持星角和圆点轮廓。
    float shape = 0.0;
    float weight_sum = 0.0;
    for (int ring = 1; ring <= 3; ++ring) {
        float radius = 0.09 * float(ring) / 3.0;
        float weight = 1.0 / float(ring);
        for (int i = 0; i < 12; ++i) {
            float angle = 6.2831853 * float(i) / 12.0;
            vec2 offset = vec2(cos(angle), sin(angle)) * radius;
            shape += texture(u_texture, v_uv + offset).a * weight;
            weight_sum += weight;
        }
    }
    shape /= weight_sum;
    float core = texture(u_texture, v_uv).a;
    float distance_from_center = length(v_uv - vec2(0.5)) * 2.0;
    float edge = 1.0 - smoothstep(0.72, 1.15, distance_from_center);
    float alpha = mix(shape, core, 0.35) * edge * v_color.a;
    if (alpha <= 0.001) discard;
    float blend = clamp(u_stardust_blend, 0.0, 1.0);
    vec3 color = v_color.rgb;
    if (blend > 0.001) {
        float age = clamp(v_life, 0.0, 1.0);
        float near_core = 1.0 - smoothstep(0.02, 0.58, age);
        vec3 champagne = vec3(1.10, 0.72, 0.28);
        vec3 ice = vec3(0.66, 0.95, 1.00);
        vec3 styled = mix(champagne, ice, 0.72 * near_core);
        color = mix(color, styled, blend);
    }
    fragment_color = vec4(color, alpha);
}
