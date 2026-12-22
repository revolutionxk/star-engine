$input v_texcoord0

#include <bgfx_shader.sh>
#include <star/view.sh>

SAMPLER2D(s_depth, 0);
SAMPLER2D(s_ao, 1);
SAMPLER2D(s_fullDepth, 2);

uniform vec4 u_aoSize;

void main()
{
    float depth = texelFetch(s_fullDepth, ivec2(gl_FragCoord.xy), 0).x;
    if (depth >= 1.0)
    {
        gl_FragColor = vec4_splat(1.0);
        return;
    }
    float away = linearDepth(depth);
    vec2 at = (gl_FragCoord.xy - 0.5) * 0.5;
    vec2 low = floor(at);
    vec2 part = at - low;
    ivec2 last = ivec2(u_aoSize.xy) - ivec2(1, 1);

    float sum = 0.0;
    float weights = 0.0;
    for (int y = 0; y <= 1; ++y)
        for (int x = 0; x <= 1; ++x)
        {
            ivec2 texel = min(ivec2(low) + ivec2(x, y), last);
            float smoothing = (x == 0 ? 1.0 - part.x : part.x) * (y == 0 ? 1.0 - part.y : part.y);
            float weight = (smoothing + 0.01) / (0.002 + abs(texelFetch(s_depth, texel, 0).x / away - 1.0));
            sum += texelFetch(s_ao, texel, 0).x * weight;
            weights += weight;
        }
    gl_FragColor = vec4_splat(sum / weights);
}
