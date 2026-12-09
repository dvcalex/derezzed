#version 460 core

in vec2 v_uv;

out vec4 out_color;

uniform sampler2D u_rt;
uniform sampler2D u_depth;
uniform float u_near;
uniform float u_far;

void main()
{
    float depth = texture(u_depth, v_uv).r; // 0 <> 1 but its non-linear
    float linear_depth = u_near * u_far / (u_far - depth * (u_far - u_near));
    float normalized_depth = clamp(linear_depth / u_far, 0.0, 1.0);
    out_color = vec4(vec3(normalized_depth), 1.0);
}
