#version 330 core

in vec2 v_uv;
in vec4 v_color;
in float v_life;

uniform float u_disc;   // 0.0 = ribbon, 1.0 = particle
uniform float u_scroll; // UV offset along strip (ribbon flow)
uniform float u_opacity; // Whole-effect opacity, applied without changing input colors.
uniform float u_time; // Fixed-step Trail simulation time (seconds).
uniform float u_flow_speed;
uniform int u_style; // 0 = Energy, 1 = Fire, 2 = Natural, 3 = Silk, 4 = Star & Glow emitter glow.
uniform int u_particle_representation; // 0 = Billboard, 1 = Glow Sprite.
uniform float u_smoke_detail; // 0 = original soft disc, 1 = layered smoke.
uniform float u_stardust_blend; // Hybrid-only pale energy center.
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
            // 缓慢脉动只轻微改变亮度，连续高亮中心由横向轮廓决定。
            float pulse = 0.5 + 0.5 * sin(u_time * 3.0 - v_uv.x * 1.2);
            rgb *= 0.94 + 0.48 * pow(center, 2.0) + 0.06 * pulse;
            rgb += vec3(0.10, 0.18, 0.22) * pow(center, 5.0);
            float stardust = clamp(u_stardust_blend, 0.0, 1.0);
            if (stardust > 0.001) {
                // Stardust Hybrid: cyan-blue rim fading into a pale cyan-white energy core.
                float core = smoothstep(0.08, 0.96, center);
                float lum = max(max(rgb.r, rgb.g), rgb.b);
                vec3 rim_blue = mix(rgb, vec3(0.06, 0.36, 0.90) * (0.78 + 0.30 * lum), 0.62);
                vec3 hot_core = mix(rgb, vec3(0.90, 1.03, 1.04) * (0.80 + 0.26 * lum), 0.90);
                rgb = mix(rgb, mix(rim_blue, hot_core, pow(core, 1.6)), stardust);
            }
            alpha *= 0.70 + 0.30 * center;
        } else {
            float center = 1.0 - smoothstep(0.0, 1.0, length(v_uv * 2.0 - 1.0));
            rgb = (rgb * 1.15 + vec3(0.03, 0.10, 0.15) * center) * (0.9 + 0.2 * center);
            alpha *= 0.8 + 0.2 * center;
        }
    } else if (u_style == 1) {
        // Noise moves only with fixed-step simulation time; zero Flow Speed freezes the pattern.
        float phase = u_time * u_flow_speed;
        // Fire uses source brightness and texture detail, never their RGB tint.
        float source_intensity = clamp(max(max(v_color.r, v_color.g), v_color.b), 0.0, 1.0);
        float texture_intensity = dot(tex.rgb, vec3(0.2126, 0.7152, 0.0722));
        if (u_disc <= 0.5) {
            // 两个尺度的连续噪声分别控制火舌形状与局部闪动，不复用条带纹理的周期波。
            float broad = value_noise(vec2(v_uv.x * 2.4 - phase * 2.0,
                                           v_uv.y * 3.5 + phase * 0.45));
            float detail = value_noise(vec2(v_uv.x * 6.2 - phase * 3.6,
                                            v_uv.y * 8.0 + phase * 0.8));
            float transverse = abs(v_uv.y * 2.0 - 1.0 +
                                   (broad - 0.5) * 0.52 + (detail - 0.5) * 0.18);
            float core = 1.0 - smoothstep(0.06, 0.63, transverse);
            float edge = 1.0 - smoothstep(0.52, 1.02, transverse);
            vec3 body = mix(vec3(0.58, 0.055, 0.012), vec3(1.0, 0.38, 0.045), edge);
            rgb = mix(body, vec3(1.0, 0.94, 0.55), pow(core, 2.0));
            rgb *= (0.86 + 0.14 * texture_intensity) *
                   (0.88 + 0.12 * source_intensity) * (0.76 + 0.48 * broad);
            alpha *= edge * (0.76 + 0.24 * detail);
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
    } else if (u_style == 3) {
        if (u_disc <= 0.5) {
            // Silk Ribbon：柔和半透明丝带表面；只保留轻微宽度方向明暗，不强化中心发光、噪声或火焰。
            float across = clamp(abs(v_uv.y * 2.0 - 1.0), 0.0, 1.0);
            float body = 1.0 - smoothstep(0.30, 1.0, across);
            vec3 soft_texture = mix(tex.rgb, vec3(1.0), 0.65);
            rgb = v_color.rgb * soft_texture * (0.92 + 0.10 * body);
            alpha *= 0.90 + 0.10 * body;
        }
    }

    if (u_style == 2 && u_disc > 0.5) {
        // B1 白色圆形粒子的软边 Alpha：只缩小边缘贡献，保留数据层的年龄淡出。
        float radius = length(v_uv * 2.0 - 1.0);
        alpha *= 1.0 - smoothstep(0.12, 0.95, radius);
        float detail = clamp(u_smoke_detail, 0.0, 1.0);
        float age = clamp(v_life, 0.0, 1.0);
        vec2 drift = vec2(u_time * 0.065, -u_time * 0.045);
        float broad = value_noise(v_uv * 3.1 + drift + vec2(age * 6.2, age * 2.7));
        float medium = value_noise(v_uv * 6.4 - drift * 0.7 + vec2(7.3 + age * 4.8, 2.1));
        vec2 rolled_uv = v_uv + detail * 0.14 * vec2(broad - 0.5, medium - 0.5);
        float fine = value_noise(rolled_uv * 11.0 + drift * 1.4 + vec2(2.4, 9.1));
        float warped_radius = length(rolled_uv * 2.0 - 1.0);
        float edge_variation = (broad - 0.5) * 0.55 + (medium - 0.5) * 0.30;
        float smoke_edge = 1.0 - smoothstep(0.22, 0.92, warped_radius - edge_variation);
        float basic_edge = 1.0 - smoothstep(0.12, 0.95, radius);
        float density = smoothstep(0.27, 0.73, 0.52 * broad + 0.36 * medium + 0.12 * fine);
        alpha *= mix(1.0, smoke_edge / max(basic_edge, 0.02) * (0.13 + 0.78 * density) *
                     mix(0.62, 0.47, age), detail);
        rgb *= mix(vec3(1.0), vec3(0.65 + 0.27 * broad + 0.11 * fine) *
                   mix(1.0, 0.82, age), detail);
    }

    if (u_disc > 0.5 && u_particle_representation == 1) {
        // 光晕在原有白圆纹理的硬边界内衰减为零；出生及生命周期 Alpha 仍由原数据控制。
        float radius = length(v_uv * 2.0 - 1.0);
        float core = 1.0 - smoothstep(0.05, 0.30, radius);
        float inner = 1.0 - smoothstep(0.12, 0.50, radius);
        float halo = 1.0 - smoothstep(0.20, 0.72, radius);
        alpha *= 0.40 * core + 0.40 * inner + 0.20 * halo;

        if (u_style == 4) {
            // Star & Glow 发射体：暖白核心向外平滑过渡为浅金色，不显示星形或球体轮廓。
            float gold = smoothstep(0.04, 0.58, radius);
            float intensity = max(max(rgb.r, rgb.g), rgb.b);
            rgb = mix(vec3(1.0, 0.975, 0.92), vec3(1.0, 0.84, 0.52), gold) * intensity;
        } else if (u_style == 0) {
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
