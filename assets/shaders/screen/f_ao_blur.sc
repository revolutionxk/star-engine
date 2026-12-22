$input v_texcoord0

#include <bgfx_shader.sh>

SAMPLER2D(s_depth, 0);
SAMPLER2D(s_ao, 1);

uniform vec4 u_aoSize;

void main()
{
    ivec2 center = ivec2(gl_FragCoord.xy);
    ivec2 last = ivec2(u_aoSize.xy) - ivec2(1, 1);
    float away = texelFetch(s_depth, center, 0).x;
    float sharpness = 24.0 / away;

    float sum = 0.0;
    float weights = 0.0;
    for (int y = -2; y <= 2; ++y)
        for (int x = -2; x <= 2; ++x)
        {
            ivec2 at = clamp(center + ivec2(x, y), ivec2(0, 0), last);
            float weight = exp(-abs(texelFetch(s_depth, at, 0).x - away) * sharpness) *
                           (abs(x) == 2 ? 0.5 : 1.0) * (abs(y) == 2 ? 0.5 : 1.0);
            sum += texelFetch(s_ao, at, 0).x * weight;
            weights += weight;
        }
    gl_FragColor = vec4_splat(sum / weights);
}
