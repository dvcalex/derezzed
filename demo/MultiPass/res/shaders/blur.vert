// https://github.com/Experience-Monks/glsl-fast-gaussian-blur

#version 460 core

layout(location = 0) in vec3 in_pos;

struct BlurDraw {
    vec2 texel_step;
    vec2 _pad;
};
layout(std430, binding = 0) buffer DrawData {
    BlurDraw draws[];
};

out vec2 v_uv;
flat out vec2 v_texel_step;

void main()
{
    // convert from clip space (-1 <> 1) to uv space (0 <> 1)
    v_uv = in_pos.xy * 0.5 + 0.5;

    // forward fragment shader the texel_step of this draw
    v_texel_step = draws[gl_BaseInstance].texel_step;

    gl_Position = vec4(in_pos.xy, 0.0, 1.0);
}
