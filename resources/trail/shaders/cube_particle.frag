#version 330 core
in vec3 v_normal;
in vec4 v_color;
uniform vec3 u_light_direction;
uniform float u_light_intensity;
out vec4 fragment_color;
void main()
{
    float diffuse = max(dot(normalize(v_normal), normalize(u_light_direction)), 0.0);
    vec3 lit = v_color.rgb * (0.38 + 0.62 * diffuse * u_light_intensity);
    fragment_color = vec4(lit, v_color.a);
}
