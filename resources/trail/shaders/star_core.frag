#version 330 core
in vec2 v_uv;
in vec4 v_color;
uniform sampler2D u_texture;
out vec4 fragment_color;
void main()
{
    vec4 tex = texture(u_texture, v_uv);
    float alpha = tex.a * v_color.a;
    if (alpha <= 0.001) discard;
    fragment_color = vec4(tex.rgb * v_color.rgb, alpha);
}
