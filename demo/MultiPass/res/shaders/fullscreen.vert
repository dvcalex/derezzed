#version 460 core

layout(location = 0) in vec3 in_pos;

out vec2 v_uv;

void main()
{
    // convert from clip space (-1 <> 1) to uv space (0 <> 1)
    v_uv = in_pos.xy * 0.5 + 0.5;

    gl_Position = vec4(in_pos.xy, 0.0, 1.0);
}
