vec3 aces_tonemap(vec3 x)
{
    // https://knarkowicz.wordpress.com/2016/01/06/aces-filmic-tone-mapping-curve/
    float a = 2.51;
    float b = 0.03;
    float c = 2.43;
    float d = 0.59;
    float e = 0.14;
    return clamp((x * (a * x + b)) / (x * (c * x + d) + e), 0.0, 1.0);
}

vec3 linear_to_srgb(vec3 x)
{
    // https://gamedev.stackexchange.com/questions/92015/optimized-linear-to-srgb-glsl
    vec3 lo = x * 12.92;
    vec3 hi = 1.055 * pow(clamp(x, 0.0, 1.0), vec3(1.0 / 2.4)) - 0.055;
    return mix(lo, hi, step(0.0031308, x));
}
