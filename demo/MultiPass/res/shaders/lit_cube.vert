#version 460 core

layout(location = 0) in vec3 in_pos;
layout(location = 1) in vec3 in_normal;
layout(location = 2) in vec2 in_uv;

struct PerDraw {
    mat4 model;
};
layout(std430, binding = 0) buffer DrawData {
    PerDraw draws[];
};

uniform mat4 u_view;
uniform mat4 u_proj;
uniform float u_column_spacing;

out vec2 v_uv;
out vec3 v_normal;
out vec3 v_world_pos;

void main()
{
    v_uv = in_uv;

    mat4 model = draws[gl_BaseInstance].model;
    vec4 world_pos = model * vec4(in_pos, 1.0);

    world_pos.x += gl_InstanceID * u_column_spacing;

    v_world_pos = world_pos.xyz;
    v_normal = mat3(model) * in_normal;

    gl_Position = u_proj * u_view * world_pos;
}
