#ifndef STAR_SURFACE_SH
#define STAR_SURFACE_SH

#include "scene.sh"

#define DIELECTRIC_F0 0.04
#define MIN_ROUGHNESS 0.045

SAMPLER2D(s_albedo, 0);
SAMPLER2D(s_normal, 1);
SAMPLER2D(s_metalRough, 2);

vec3 normalOf(vec3 normal, vec4 tangent, vec2 uv, float scale, float doubleSided, vec3 toEye)
{
    vec3 N = normalize(normal);
    if (doubleSided > 0.5 && dot(N, toEye) < 0.0)
        N = -N;

    vec3 T = tangent.xyz - N * dot(N, tangent.xyz);
    float size = dot(T, T);
    if (scale == 0.0 || size < 1e-10)
        return N;

    T *= inversesqrt(size);
    vec3 B = cross(N, T) * tangent.w;
    vec3 bump = texture2D(s_normal, uv).xyz * 2.0 - 1.0;
    bump.xy *= scale;
    return normalize(T * bump.x + B * bump.y + N * max(bump.z, 1e-3));
}

vec2 metalRoughOf(vec4 factors, vec2 uv)
{
    vec3 taken = texture2D(s_metalRough, uv).xyz;
    return vec2(saturate(factors.x * taken.b), clamp(factors.y * taken.g, MIN_ROUGHNESS, 1.0));
}

#endif
