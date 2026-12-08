#version 460 core

in vec2 v_uv;

out vec4 out_color;

uniform sampler2D u_rt;

void main()
{
    out_color = texture(u_rt, vec2(0.5, 0.5));
    out_color = texture(u_rt, v_uv);
    //out_color = vec4(v_uv, 0.0, 1.0);
}
