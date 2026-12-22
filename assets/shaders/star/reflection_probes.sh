#ifndef STAR_REFLECTION_PROBES_SH
#define STAR_REFLECTION_PROBES_SH

#include "environment.sh"

#define MAX_REFLECTION_PROBES 8

uniform vec4 u_probeEye[MAX_REFLECTION_PROBES];
uniform vec4 u_probeLow[MAX_REFLECTION_PROBES];
uniform vec4 u_probeHigh[MAX_REFLECTION_PROBES];
uniform vec4 u_probeCount;

vec4 roomSeen(vec3 position, vec3 way, float roughness)
{
    vec3 sum = vec3_splat(0.0);
    float left = 1.0;
    int count = int(u_probeCount.x);
    for (int i = 0; i < count; ++i)
    {
        vec3 below = position - u_probeLow[i].xyz;
        vec3 above = u_probeHigh[i].xyz - position;
        vec3 nearest = min(below, above);
        float share = saturate(1.0 + min(nearest.x, min(nearest.y, nearest.z)) * u_probeLow[i].w) * left;
        if (share <= 0.0)
            continue;

        vec3 safe = way + vec3_splat(1e-5);
        vec3 walls = max(above / safe, -below / safe);
        float far = max(min(walls.x, min(walls.y, walls.z)), 0.0);
        vec3 fitted = position + way * far - u_probeEye[i].xyz;
        sum += stripRadiance(fitted / max(length(fitted), 1e-4), roughness, u_probeEye[i].w) * (u_probeHigh[i].w * share);
        left -= share;
        if (left <= 0.001)
            break;
    }
    return vec4(sum, 1.0 - left);
}

#endif
