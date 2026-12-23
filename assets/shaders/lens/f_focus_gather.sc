$input v_texcoord0

#include <bgfx_shader.sh>
#include "focus.sh"

SAMPLER2D(s_blurred, 0);
SAMPLER2D(s_spread, 1);

#define MOST_TAPS 96
#define GOLDEN_ANGLE 2.3999632

void main()
{
    vec2 uv = gl_FragCoord.xy * u_focusSize.zw;
    vec4 center = texture2DLod(s_blurred, uv, 0.0);
    float size = abs(center.w);
    float reach = max(size, texture2DLod(s_spread, uv, 0.0).x);
    if (reach < 0.5)
    {
        gl_FragColor = vec4(center.rgb, 0.0);
        return;
    }

    int taps = int(u_focus.w);
    float turn = steadyNoise(gl_FragCoord.xy) * 6.2831853;
    vec3 sum = center.rgb;
    float total = 1.0;
    float covered = 0.0;
    for (int i = 0; i < MOST_TAPS; ++i)
    {
        if (i >= taps)
            break;
        float radius = sqrt((float(i) + 0.5) / float(taps)) * reach;
        float angle = float(i) * GOLDEN_ANGLE + turn;
        vec4 taken = texture2DLod(s_blurred, uv + vec2(cos(angle), sin(angle)) * radius * u_focusSize.zw, 0.0);
        float spread = abs(taken.w);
        if (taken.w > center.w)
            spread = min(spread, size * 2.0);
        float reached = smoothstep(radius - 0.75, radius + 0.75, spread);
        sum += mix(sum / total, taken.rgb, reached);
        total += 1.0;
        if (taken.w < -0.5)
            covered += reached * min(reach * reach / (spread * spread), 4.0);
    }
    gl_FragColor = vec4(sum / total, saturate(covered / float(taps) * 1.5));
}
