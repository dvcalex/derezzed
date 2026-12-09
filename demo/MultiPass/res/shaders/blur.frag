// https://github.com/Experience-Monks/glsl-fast-gaussian-blur

#version 460 core

in vec2 v_uv;
flat in vec2 v_texel_step; // direction for sample offset * texel size

out vec4 out_color;

uniform sampler2D u_rt;

void main()
{
    vec2 off1 = vec2(1.3846153846) * v_texel_step;
    vec2 off2 = vec2(3.2307692308) * v_texel_step;

    vec4 result = texture(u_rt, v_uv) * 0.2270270270;
    result += texture(u_rt, v_uv + off1) * 0.3162162162;
    result += texture(u_rt, v_uv - off1) * 0.3162162162;
    result += texture(u_rt, v_uv + off2) * 0.0702702703;
    result += texture(u_rt, v_uv - off2) * 0.0702702703;

    out_color = result;
}
