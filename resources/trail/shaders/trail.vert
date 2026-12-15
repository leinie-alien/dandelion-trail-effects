#version 330 core

layout (location = 0) in vec3 a_position;
layout (location = 1) in vec2 a_uv;
layout (location = 2) in vec4 a_color;
layout (location = 3) in float a_life;

uniform mat4 view_projection;

out vec2 v_uv;
out vec4 v_color;
out float v_life;

void main()
{
    gl_Position = view_projection * vec4(a_position, 1.0);
    v_uv = a_uv;
    v_color = a_color;
    v_life = a_life;
}
