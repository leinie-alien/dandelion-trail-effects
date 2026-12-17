#version 330 core

in vec2 v_uv;
in vec4 v_color;
in float v_life;

uniform float u_disc;   // 0.0 = ribbon, 1.0 = particle
uniform float u_scroll; // UV offset along strip (ribbon flow)
uniform float u_opacity; // Whole-effect opacity, applied without changing input colors.
uniform float u_time; // Fixed-step Trail simulation time (seconds).
uniform float u_flow_speed;
uniform int u_style; // 0 = Energy, 1 = Fire.
uniform int u_particle_representation; // 0 = Billboard, 1 = Glow Sprite.
uniform sampler2D u_texture;

out vec4 fragment_color;

float hash21(vec2 p)
{
    return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453);
}

float value_noise(vec2 p)
{
    vec2 cell = floor(p);
    vec2 f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(hash21(cell), hash21(cell + vec2(1.0, 0.0)), f.x),
               mix(hash21(cell + vec2(0.0, 1.0)), hash21(cell + vec2(1.0, 1.0)), f.x), f.y);
}

void main()
{
    vec2 uv = v_uv;
    if (u_disc <= 0.5) {
        uv.x += u_scroll; // ribbon flow along U
    }

    vec4 tex = texture(u_texture, uv);
    float alpha = v_color.a * u_opacity * tex.a;
    vec3 rgb = v_color.rgb * tex.rgb;

    if (u_style == 0) {
        if (u_disc <= 0.5) {
            float center = 1.0 - abs(v_uv.y * 2.0 - 1.0);
            float pulse = 0.5 + 0.5 * sin(u_time * 7.0 - v_uv.x * 12.0);
            rgb *= 0.90 + 0.55 * pow(center, 3.0) + 0.13 * pulse;
            rgb += vec3(0.03, 0.09, 0.12) * pow(center, 5.0) * pulse;
            alpha *= 0.75 + 0.25 * center;
        } else {
            float center = 1.0 - smoothstep(0.0, 1.0, length(v_uv * 2.0 - 1.0));
            rgb = (rgb * 1.15 + vec3(0.03, 0.10, 0.15) * center) * (0.9 + 0.2 * center);
            alpha *= 0.8 + 0.2 * center;
        }
    } else {
        // Noise moves only with fixed-step simulation time; zero Flow Speed freezes the pattern.
        float phase = u_time * u_flow_speed;
        // Fire uses source brightness and texture detail, never their RGB tint.
        float source_intensity = clamp(max(max(v_color.r, v_color.g), v_color.b), 0.0, 1.0);
        float texture_intensity = dot(tex.rgb, vec3(0.2126, 0.7152, 0.0722));
        if (u_disc <= 0.5) {
            float broad = value_noise(vec2(v_uv.x * 5.0 - phase * 3.0,
                                           v_uv.y * 6.0 + phase * 0.7));
            float detail = value_noise(vec2(v_uv.x * 13.0 - phase * 5.0,
                                            v_uv.y * 11.0));
            float transverse = abs(v_uv.y * 2.0 - 1.0 +
                                   (broad - 0.5) * 0.28 + (detail - 0.5) * 0.12);
            float core = 1.0 - smoothstep(0.05, 0.85, transverse);
            float edge = 1.0 - smoothstep(0.55, 1.05, transverse);
            rgb = mix(vec3(0.92, 0.12, 0.02), vec3(1.0, 0.84, 0.19), pow(core, 1.4));
            // Keep texture detail without multiplying the warm core down to a dark strip.
            rgb *= (0.70 + 0.30 * texture_intensity) *
                   (0.85 + 0.15 * source_intensity) * (0.85 + 0.25 * broad);
            alpha *= edge * (0.80 + 0.20 * detail);
        } else {
            float age = clamp(v_life, 0.0, 1.0);
            float spark = value_noise(vec2(v_uv.x * 7.0 + age * 3.0,
                                           v_uv.y * 7.0 - phase * 2.0));
            float radius = length(v_uv * 2.0 - 1.0);
            float edge = 1.0 - smoothstep(0.55, 1.0, radius + (spark - 0.5) * 0.2);
            rgb = mix(vec3(1.0, 0.88, 0.25), vec3(0.95, 0.12, 0.02), age);
            rgb *= texture_intensity * source_intensity * (1.20 - 0.45 * age) * (0.85 + 0.30 * spark);
            alpha *= edge * (0.80 + 0.20 * spark);
        }
    }

    if (u_disc > 0.5 && u_particle_representation == 1) {
        // 光晕在原有白圆纹理的硬边界内衰减为零；出生及生命周期 Alpha 仍由原数据控制。
        float radius = length(v_uv * 2.0 - 1.0);
        float core = 1.0 - smoothstep(0.05, 0.30, radius);
        float inner = 1.0 - smoothstep(0.12, 0.50, radius);
        float halo = 1.0 - smoothstep(0.20, 0.72, radius);
        alpha *= 0.40 * core + 0.40 * inner + 0.20 * halo;

        if (u_style == 0) {
            float intensity = max(max(rgb.r, rgb.g), rgb.b);
            rgb = mix(rgb * vec3(0.55, 0.75, 1.05),
                      rgb * vec3(0.95, 1.12, 1.16), inner);
            rgb = mix(rgb, vec3(0.82, 0.96, 1.0) * intensity, 0.85 * core);
        } else {
            // 仅调整现有 Fire 年龄颜色的径向分布，不重新计算生命周期。
            rgb = mix(rgb * vec3(1.0, 0.52, 0.28),
                      rgb * vec3(1.05, 1.05, 0.85), inner);
            rgb = mix(rgb, rgb * vec3(1.12, 1.25, 0.90), 0.85 * core);
        }
        rgb = clamp(rgb, 0.0, 1.0);
    }

    if (alpha <= 0.003) {
        discard;
    }
    fragment_color = vec4(rgb, alpha);
}
