#ifndef STAR_INDIRECT_SH
#define STAR_INDIRECT_SH

#include "view.sh"

#define MAX_VOLUMES 4
#define PROBE_ATLAS_WIDTH 1024.0
#define NORMAL_BIAS 0.2
#define EYE_BIAS 0.15

uniform vec4 u_volumePlace[MAX_VOLUMES];
uniform vec4 u_volumeCounts[MAX_VOLUMES];
uniform vec4 u_volumeLook[MAX_VOLUMES];
uniform vec4 u_volumeStyle;

SAMPLER2D(s_probes, 14);

struct Indirect
{
    vec3 along;
    vec3 mirrored;
    float cover;
};

vec2 probeUv(float index, vec2 folded, float side, float firstRow)
{
    float across = PROBE_ATLAS_WIDTH / (side + 2.0);
    float row = floor(index / across);
    vec2 tile = vec2(index - row * across, row) * (side + 2.0);
    return (tile + 1.0 + folded * side + vec2(0.0, firstRow)) / vec2(PROBE_ATLAS_WIDTH, u_volumeStyle.y);
}

vec4 probeState(float index)
{
    float row = floor(index / PROBE_ATLAS_WIDTH);
    return texelFetch(s_probes, ivec2(int(index - row * PROBE_ATLAS_WIDTH), int(row + u_volumeStyle.w)), 0);
}

Indirect indirectIn(int volume, vec3 position, vec3 normal, vec3 toEye, vec3 mirror)
{
    vec3 origin = u_volumePlace[volume].xyz;
    float spacing = u_volumePlace[volume].w;
    vec3 last = u_volumeCounts[volume].xyz - 1.0;
    vec3 biased = position + (normal * NORMAL_BIAS + toEye * EYE_BIAS) * spacing;
    vec3 cell = (biased - origin) / spacing;
    vec3 outside = max(-cell, cell - last);
    float edge = max(outside.x, max(outside.y, outside.z));

    Indirect result;
    result.along = vec3_splat(0.0);
    result.mirrored = vec3_splat(0.0);
    result.cover = saturate(2.0 - edge) * u_volumeLook[volume].y;
    if (result.cover <= 0.0)
        return result;

    cell = clamp(cell, vec3_splat(0.0), last);
    vec3 low = min(floor(cell), last - 1.0);
    vec3 part = cell - low;
    vec2 foldedNormal = encodeNormal(normal);
    vec2 foldedMirror = encodeNormal(mirror);

    float weights = 0.0;
    for (int corner = 0; corner < 8; ++corner)
    {
        vec3 side = vec3(float(corner & 1), float((corner >> 1) & 1), float((corner >> 2) & 1));
        vec3 at = low + side;
        float index = u_volumeCounts[volume].w + at.x + (at.y + at.z * (last.y + 1.0)) * (last.x + 1.0);
        vec4 state = probeState(index);
        if (state.w < 0.5)
            continue;

        vec3 probe = origin + at * spacing + state.xyz;
        float facing = dot(normalize(probe - position), normal) * 0.5 + 0.5;
        float weight = facing * facing + 0.2;

        vec3 away = biased - probe;
        float range = length(away);
        vec2 seen = texture2DLod(s_probes, probeUv(index, encodeNormal(away / max(range, 1e-5)), 14.0, u_volumeStyle.z), 0.0).xy;
        if (range > seen.x)
        {
            float variance = abs(seen.x * seen.x - seen.y);
            float behind = range - seen.x;
            float chance = variance / (variance + behind * behind);
            weight *= max(chance * chance * chance, 0.05);
        }
        if (weight < 0.2)
            weight *= weight * weight / 0.04;
        vec3 share = max(mix(1.0 - part, part, side), vec3_splat(0.001));
        weight *= share.x * share.y * share.z;

        result.along += texture2DLod(s_probes, probeUv(index, foldedNormal, 6.0, 0.0), 0.0).rgb * weight;
        result.mirrored += texture2DLod(s_probes, probeUv(index, foldedMirror, 6.0, 0.0), 0.0).rgb * weight;
        weights += weight;
    }
    float scale = weights > 0.0 ? u_volumeLook[volume].x / weights : 0.0;
    result.along *= scale;
    result.mirrored *= scale;
    return result;
}

Indirect indirectAt(vec3 position, vec3 normal, vec3 toEye, vec3 mirror)
{
    Indirect result;
    result.along = vec3_splat(0.0);
    result.mirrored = vec3_splat(0.0);
    result.cover = 0.0;
    int volumes = int(u_volumeStyle.x);
    for (int i = 0; i < volumes; ++i)
    {
        result = indirectIn(i, position, normal, toEye, mirror);
        if (result.cover > 0.0)
            break;
    }
    return result;
}

#endif
