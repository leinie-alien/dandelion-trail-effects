#version 330 core
in vec2 v_uv;
in vec4 v_color;
uniform sampler2D u_texture;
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
    fragment_color = vec4(v_color.rgb, alpha);
}
