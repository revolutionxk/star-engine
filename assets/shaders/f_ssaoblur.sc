$input v_texcoord0

#include <bgfx_shader.sh>
#include "depth_packing.sh"

SAMPLER2D(s_ao, 0);

uniform vec4 u_ssaoBlurParams;

void main()
{
    ivec2 last = ivec2(u_ssaoBlurParams.xy) - ivec2(1, 1);
    ivec2 center = ivec2(v_texcoord0 * u_ssaoBlurParams.xy);
    float sharp = u_ssaoBlurParams.z;

    float centerDepth = unpackDepth(texelFetch(s_ao, center, 0).yzw);
    float sum = 0.0;
    float wsum = 0.0;

    for (int x = -2; x <= 2; ++x)
    {
        for (int y = -2; y <= 2; ++y)
        {
            vec4 taken = texelFetch(s_ao, clamp(center + ivec2(x, y), ivec2(0, 0), last), 0);
            float w = exp(-abs(unpackDepth(taken.yzw) - centerDepth) * sharp);
            sum += taken.x * w;
            wsum += w;
        }
    }

    float result = sum / max(wsum, 0.0001);
    gl_FragColor = vec4(result, result, result, 1.0);
}
