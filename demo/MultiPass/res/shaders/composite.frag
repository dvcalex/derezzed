#version 460 core

in vec2 v_uv;

out vec4 out_color;

uniform sampler2D u_scene; // original scene color
uniform sampler2D u_blur; // fully blurred scene
uniform sampler2D u_coc; // circle of confusion where 0 = in focus and 1 = max blur

void main()
{
    vec3 sharp = texture(u_scene, v_uv).rgb;
    vec3 blurred = texture(u_blur, v_uv).rgb;
    float coc = texture(u_coc, v_uv).r;

    out_color = vec4(mix(sharp, blurred, coc), 1.0);
}
