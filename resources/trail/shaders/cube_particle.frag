#version 330 core
in vec3 v_normal;
in vec4 v_color;
in vec3 v_world_position;
in float v_age;
uniform vec3 u_light_direction;
uniform float u_light_intensity;
uniform vec3 u_camera_position;
uniform float u_material_strength;
out vec4 fragment_color;
void main()
{
    float diffuse = max(dot(normalize(v_normal), normalize(u_light_direction)), 0.0);
    vec3 lit = v_color.rgb * (0.38 + 0.62 * diffuse * u_light_intensity);
    float strength = clamp(u_material_strength, 0.0, 1.0);
    vec3 normal = normalize(v_normal);
    vec3 view_direction = normalize(u_camera_position - v_world_position);
    vec3 half_vector = normalize(normalize(u_light_direction) + view_direction);
    float specular = pow(max(dot(normal, half_vector), 0.0), 30.0) *
                     step(0.001, diffuse);
    float fresnel = pow(1.0 - max(dot(normal, view_direction), 0.0), 3.0);
    float age = clamp(v_age, 0.0, 1.0);
    // Young fragments are silver-cyan; older ones settle into deep digital blue.
    vec3 palette = mix(vec3(0.68, 0.90, 0.98), vec3(0.18, 0.40, 0.64),
                       smoothstep(0.05, 0.95, age));
    vec3 enhanced = v_color.rgb * palette *
                    (0.26 + 0.74 * diffuse * u_light_intensity);
    enhanced += vec3(0.30, 0.86, 0.96) *
                (0.28 * specular + 0.10 * fresnel) * mix(1.0, 0.65, age);
    enhanced *= mix(1.0, 0.86, age);
    lit = mix(lit, enhanced, strength);
    fragment_color = vec4(lit, v_color.a);
}
