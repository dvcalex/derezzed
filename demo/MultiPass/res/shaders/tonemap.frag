#version 460 core

#include "common/tonemap.glsl"

in vec2 v_uv;

out vec4 out_color;

uniform sampler2D u_hdr;
uniform float u_exposure;

void main()
{
    vec3 hdr = texture(u_hdr, v_uv).rgb * u_exposure;
    out_color = vec4(linear_to_srgb(aces_tonemap(hdr)), 1.0);
}
