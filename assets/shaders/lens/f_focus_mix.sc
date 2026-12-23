$input v_texcoord0

#include <bgfx_shader.sh>
#include "focus.sh"

SAMPLER2D(s_color, 0);
SAMPLER2D(s_depth, 1);
SAMPLER2D(s_blurred, 2);

void main()
{
    vec2 uv = gl_FragCoord.xy * u_focusSize.xy;
    vec4 soft = vec4_splat(0.0);
    for (int i = 0; i < 4; ++i)
        soft += texture2DLod(s_blurred, uv + u_focusSize.zw * vec2(i == 0 || i == 2 ? -0.5 : 0.5, i < 2 ? -0.5 : 0.5), 0.0);
    soft *= 0.25;
    float blur = abs(blurOf(texture2DLod(s_depth, uv, 0.0).x)) * 2.0;
    float amount = max(smoothstep(0.6, 2.0, blur), soft.a);
    gl_FragColor = vec4(mix(texture2DLod(s_color, uv, 0.0).rgb, soft.rgb, amount), 1.0);
}
