#version 330 core

in vec2 v_uv;
in vec4 v_color;
in float v_life;

uniform float u_disc;   // 0.0 = ribbon, 1.0 = particle
uniform float u_scroll; // UV offset along strip (ribbon flow)
uniform float u_opacity; // Whole-effect opacity, applied without changing input colors.
uniform sampler2D u_texture;

out vec4 fragment_color;

void main()
{
    vec2 uv = v_uv;
    if (u_disc <= 0.5) {
        uv.x += u_scroll; // ribbon flow along U
    }

    vec4 tex = texture(u_texture, uv);

    float alpha = v_color.a * u_opacity * tex.a;
    vec3 rgb = v_color.rgb * tex.rgb;

    if (alpha <= 0.003) {
        discard;
    }
    fragment_color = vec4(rgb, alpha);
}
