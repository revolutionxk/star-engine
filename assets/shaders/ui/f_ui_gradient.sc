$input v_color0, v_texcoord0

#include <bgfx_shader.sh>

#define MAX_STOPS 16
#define LINEAR 0.5
#define RADIAL 1.5

uniform vec4 u_gradient;
uniform vec4 u_gradientShape;
uniform vec4 u_gradientColors[MAX_STOPS];
uniform vec4 u_gradientStops[MAX_STOPS];

void main()
{
    vec2 away = v_texcoord0 - u_gradientShape.xy;
    vec2 axis = u_gradientShape.zw;

    float t = 0.0;
    if (u_gradient.x < LINEAR)
        t = dot(axis, away) / max(dot(axis, axis), 1e-6);
    else if (u_gradient.x < RADIAL)
        t = length(axis * away);
    else
        t = 0.5 + atan2(-dot(vec2(axis.x, axis.y), away), dot(vec2(-axis.y, axis.x), away)) * 0.15915494;

    int count = int(u_gradient.y);
    if (u_gradient.z > 0.5)
    {
        float first = u_gradientStops[0].x;
        float span = max(u_gradient.w - first, 1e-6);
        t = first + mod(t - first, span);
    }

    vec4 color = u_gradientColors[0];
    for (int i = 1; i < MAX_STOPS; ++i)
    {
        if (i >= count)
            break;
        color = mix(color, u_gradientColors[i], smoothstep(u_gradientStops[i - 1].x, u_gradientStops[i].x, t));
    }
    gl_FragColor = v_color0 * color;
}
