#version 330 core
layout(location = 0) in vec3 a_position;
layout(location = 1) in vec3 a_normal;
layout(location = 2) in vec4 i_model_0;
layout(location = 3) in vec4 i_model_1;
layout(location = 4) in vec4 i_model_2;
layout(location = 5) in vec4 i_model_3;
layout(location = 6) in vec4 i_color;
layout(location = 7) in float i_age;
uniform mat4 view_projection;
out vec3 v_normal;
out vec4 v_color;
out vec3 v_world_position;
out float v_age;
void main()
{
    mat4 model = mat4(i_model_0, i_model_1, i_model_2, i_model_3);
    v_normal = mat3(model) * a_normal;
    v_color = i_color;
    v_world_position = vec3(model * vec4(a_position, 1.0));
    v_age = i_age;
    gl_Position = view_projection * model * vec4(a_position, 1.0);
}
