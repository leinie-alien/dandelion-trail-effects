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
    vec3 silver_blue = v_color.rgb * vec3(0.77, 0.85, 0.94);
    vec3 enhanced = silver_blue * (0.38 + 0.62 * diffuse * u_light_intensity);
    enhanced += vec3(0.54, 0.67, 0.78) * (0.34 * specular + 0.12 * fresnel);
    enhanced *= mix(1.0, 0.79, clamp(v_age, 0.0, 1.0));
    lit = mix(lit, enhanced, strength);
    fragment_color = vec4(lit, v_color.a);
}
