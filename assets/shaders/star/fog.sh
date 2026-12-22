#ifndef STAR_FOG_SH
#define STAR_FOG_SH

#include "view.sh"

#define FOG_WIDTH 160.0
#define FOG_HEIGHT 90.0
#define FOG_SLICES 64.0
#define FOG_START 0.3

uniform vec4 u_fogReach;

SAMPLER3D(s_fog, 11);

float fogSlice(float away)
{
    return saturate(log2(max(away, FOG_START) / FOG_START) * u_fogReach.y);
}

float fogDistance(float slice)
{
    return FOG_START * exp2(slice / u_fogReach.y);
}

vec4 fogAt(vec2 ndc, float away)
{
    if (u_fogReach.x <= 0.0)
        return vec4(0.0, 0.0, 0.0, 1.0);
    return texture3DLod(s_fog, vec3(ndc * 0.5 + 0.5, fogSlice(away) - 0.5 / FOG_SLICES), 0.0);
}

#endif
