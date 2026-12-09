#version 460 core

in vec2 v_uv;

out vec4 out_color;

uniform sampler2D u_depth;
uniform float u_near;
uniform float u_far;
uniform float u_focus; // linear distance to the "sharp" plane

void main()
{
    // raw depth (0 <> 1) changes non-linearly, so we linearize it
    float depth = texture(u_depth, v_uv).r;
    float linear_depth = u_near * u_far / (u_far - depth * (u_far - u_near));

    // circle of confusion (CoC), where 0 = sharp (fully focused) and 1 = max blurriness
    float coc = clamp(abs(linear_depth - u_focus) / u_focus, 0.0, 1.0);
    out_color = vec4(vec3(coc), 1.0);
}
