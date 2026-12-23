$input v_texcoord0

#include <bgfx_shader.sh>
#include <star/view.sh>
#include <star/decals.sh>

SAMPLER2D(s_depth, 0);
SAMPLER2D(s_geometry, 1);
SAMPLER2D(s_traced, 2);

void main()
{
    ivec2 pixel = ivec2(gl_FragCoord.xy);
    vec4 center = texelFetch(s_traced, pixel, 0);
    vec4 geometry = texelFetch(s_geometry, pixel, 0);
    if (u_decals.x > 0.5)
        geometry = covered(geometry, decalsAt(gl_FragCoord.xy * u_screen.zw));
    float depth = texelFetch(s_depth, pixel, 0).x;
    if (geometry.w < 0.5 || geometry.z < 0.08 || geometry.z >= 0.6 || depth >= 1.0)
    {
        gl_FragColor = center;
        return;
    }

    float away = linearDepth(depth);
    vec3 normal = decodeNormal(geometry.xy);
    float radius = mix(1.0, 14.0, saturate(geometry.z * 1.8));
    float turn = interleavedNoise(gl_FragCoord.xy + 5.0) * 6.2831853;

    float shine = 1.0 / (1.0 + dot(center.rgb, vec3_splat(0.333)));
    vec3 color = center.rgb * center.a * shine;
    float sure = center.a;
    float bright = center.a * shine;
    float weights = 1.0;
    for (int i = 0; i < 12; ++i)
    {
        float angle = float(i) * 2.39996323 + turn;
        vec2 uv = (gl_FragCoord.xy + vec2(cos(angle), sin(angle)) * radius * sqrt((float(i) + 0.5) / 12.0)) * u_screen.zw;
        vec4 taken = texture2DLod(s_traced, uv, 0.0);
        float other = linearDepth(texture2DLod(s_depth, uv, 0.0).x);
        vec3 otherNormal = decodeNormal(texture2DLod(s_geometry, uv, 0.0).xy);
        float weight = exp(-abs(other - away) / away * 40.0) * pow(saturate(dot(normal, otherNormal)), 32.0);
        shine = 1.0 / (1.0 + dot(taken.rgb, vec3_splat(0.333)));
        color += taken.rgb * (taken.a * shine * weight);
        bright += taken.a * shine * weight;
        sure += taken.a * weight;
        weights += weight;
    }
    gl_FragColor = vec4(color / max(bright, 1e-4), sure / weights);
}
