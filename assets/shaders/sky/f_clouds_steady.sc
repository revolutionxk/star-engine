$input v_texcoord0

#include <bgfx_shader.sh>
#include "clouds.sh"

SAMPLER2D(s_cloudsNow, 2);
SAMPLER2D(s_cloudsBefore, 0);

uniform vec4 u_cloudView;

void main()
{
    vec2 uv = gl_FragCoord.xy * u_cloudView.xy;
    vec4 now = vec4_splat(0.0);
    vec4 low = vec4_splat(1e6);
    vec4 high = vec4_splat(-1e6);
    for (int y = -1; y <= 1; ++y)
        for (int x = -1; x <= 1; ++x)
        {
            vec4 taken = texture2DLod(s_cloudsNow, uv + vec2(x, y) * u_cloudView.xy, 0.0);
            now += taken * (x == 0 && y == 0 ? 0.25 : (x == 0 || y == 0 ? 0.125 : 0.0625));
            low = min(low, taken);
            high = max(high, taken);
        }

    vec3 way = normalize(mul(vec4(viewPlace(uv, 1.0), 0.0), u_worldToView).xyz);
    vec2 span = cloudSpan(u_eye.xyz, way);
    float away = clamp(max(span.x, 0.0) + 300.0, 300.0, FURTHEST_CLOUD);
    vec4 before = mul(u_viewProjBefore, vec4(u_eye.xyz + way * away, 1.0));
    vec2 old = uvOf(before.xy / before.w);
    bool isSeen = before.w > 0.0 && old.x > 0.0 && old.x < 1.0 && old.y > 0.0 && old.y < 1.0;
    vec4 kept = clamp(texture2DLod(s_cloudsBefore, old, 0.0), low, high);
    gl_FragColor = mix(now, kept, isSeen ? u_cloudView.w : 0.0);
}
