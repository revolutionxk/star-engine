$input v_texcoord0

#include <bgfx_shader.sh>
#include "focus.sh"

SAMPLER2D(s_blurred, 0);

#define TAPS 8

void main()
{
    vec2 uv = gl_FragCoord.xy * u_focusSize.xy;
    vec2 reach = u_focus.z * u_focusSize.zw;
    float nearest = 0.0;
    for (int y = 0; y < TAPS; ++y)
        for (int x = 0; x < TAPS; ++x)
        {
            vec2 away = (vec2(x, y) + 0.5) / float(TAPS) * 2.0 - 1.0;
            float blur = -texture2DLod(s_blurred, uv + away * (reach + u_focusSize.xy * 0.5), 0.0).w;
            nearest = max(nearest, blur * step(length(away * reach / u_focusSize.zw) - 8.0, blur));
        }
    gl_FragColor = vec4(nearest, 0.0, 0.0, 1.0);
}
