$input v_color0, v_texcoord0

#include <bgfx_shader.sh>

#define PAIRS 3

SAMPLER2D(s_src, 0);

uniform vec4 u_pictureLimits;
uniform vec4 u_blurWay;
uniform vec4 u_blurTaps[PAIRS + 1];

vec4 seen(vec2 place)
{
    return texture2DLod(s_src, clamp(place, u_pictureLimits.xy, u_pictureLimits.zw), 0.0);
}

void main()
{
    vec4 color = seen(v_texcoord0) * u_blurTaps[0].y;
    for (int i = 1; i <= PAIRS; ++i)
    {
        vec2 away = u_blurWay.xy * u_blurTaps[i].x;
        color += (seen(v_texcoord0 - away) + seen(v_texcoord0 + away)) * u_blurTaps[i].y;
    }
    gl_FragColor = color * v_color0;
}
