$input v_texcoord0

#include <bgfx_shader.sh>
#include "focus.sh"

SAMPLER2D(s_color, 0);
SAMPLER2D(s_depth, 1);

void main()
{
    vec2 uv = gl_FragCoord.xy * u_focusSize.zw;
    vec2 quarter = u_focusSize.zw * 0.25;
    vec3 sum = vec3_splat(0.0);
    float weights = 0.0;
    float nearest = 0.0;
    float furthest = 0.0;
    for (int i = 0; i < 4; ++i)
    {
        vec2 place = uv + quarter * vec2(i == 0 || i == 2 ? -1.0 : 1.0, i < 2 ? -1.0 : 1.0);
        vec3 color = texture2DLod(s_color, place, 0.0).rgb;
        float blur = blurOf(texture2DLod(s_depth, place, 0.0).x);
        float weight = (abs(blur) + 0.1) / (1.0 + max(color.r, max(color.g, color.b)));
        sum += color * weight;
        weights += weight;
        nearest = min(nearest, blur);
        furthest = max(furthest, blur);
    }
    gl_FragColor = vec4(sum / weights, -nearest > furthest ? nearest : furthest);
}
