#version 330 core
in vec2 v_uv;
in vec4 v_color;
in float v_life;
uniform sampler2D u_texture;
uniform float u_stardust_blend;
out vec4 fragment_color;
void main()
{
    vec4 tex = texture(u_texture, v_uv);
    float alpha = tex.a * v_color.a;
    if (alpha <= 0.001) discard;
    vec3 source = tex.rgb * v_color.rgb;
    float blend = clamp(u_stardust_blend, 0.0, 1.0);
    if (blend > 0.001) {
        float age = clamp(v_life, 0.0, 1.0);
        float bright = max(max(source.r, source.g), source.b);
        // Young stardust melts into the cyan-white core; older bits stay pale champagne gold.
        float near_core = 1.0 - smoothstep(0.02, 0.58, age);
        vec3 champagne = vec3(1.22, 0.80, 0.30) * bright * (1.06 + 0.38 * age);
        vec3 ice = vec3(0.82, 0.98, 1.00) * bright * 1.16;
        vec3 styled = mix(champagne, ice, 0.70 * near_core);
        fragment_color = vec4(mix(source, styled, 0.92 * blend), alpha);
    } else {
        fragment_color = vec4(source, alpha);
    }
}
