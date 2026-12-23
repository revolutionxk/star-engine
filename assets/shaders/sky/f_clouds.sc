$input v_texcoord0

#include <bgfx_shader.sh>
#include <star/environment.sh>
#include "clouds.sh"

SAMPLER2D(s_depth, 2);

uniform vec4 u_cloudView;

bool isBesideSky(vec2 uv)
{
    float furthest = 0.0;
    for (int y = -1; y <= 1; ++y)
        for (int x = -1; x <= 1; ++x)
            furthest = max(furthest, texture2DLod(s_depth, uv + vec2(x, y) * 2.0 * u_cloudView.xy, 0.0).x);
    return furthest >= 1.0;
}

void main()
{
    vec2 uv = gl_FragCoord.xy * u_cloudView.xy;
    vec3 way = normalize(mul(vec4(viewPlace(uv, 1.0), 0.0), u_worldToView).xyz);
    float depth = texture2DLod(s_depth, uv, 0.0).x;
    float furthest = FURTHEST_CLOUD;
    if (depth < 1.0)
        furthest = u_cloudDrift.w > 0.5 ? linearDepth(depth) * length(viewPlace(uv, 1.0))
                                        : (isBesideSky(uv) ? FURTHEST_CLOUD : 0.0);
    float noise = fract(steadyNoise(gl_FragCoord.xy) + u_cloudView.z);
    gl_FragColor = cloudsAlong(u_eye.xyz, way, irradianceFrom(vec3(0.0, 1.0, 0.0)), furthest, int(u_cloudColor.w), int(u_cloudSunColor.w), noise);
}
