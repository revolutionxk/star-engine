#ifndef STAR_IMAGE_SH
#define STAR_IMAGE_SH

#include "view.sh"

SAMPLER2D(s_color, 0);
SAMPLER2D(s_sceneDepth, 1);
SAMPLER2D(s_sceneNormal, 2);

vec2 sceneTexel()
{
    return u_quality.zw;
}

vec3 colorAt(vec2 uv)
{
    return texture2DLod(s_color, uv, 0.0).rgb;
}

float distanceAt(vec2 uv)
{
    return linearDepth(texture2DLod(s_sceneDepth, uv, 0.0).x);
}

bool isSky(vec2 uv)
{
    return texture2DLod(s_sceneDepth, uv, 0.0).x >= 1.0;
}

vec3 normalAt(vec2 uv)
{
    return decodeNormal(texture2DLod(s_sceneNormal, uv, 0.0).xy);
}

vec3 placeAt(vec2 uv)
{
    return u_eye.xyz + mul(vec4(viewPlace(uv, distanceAt(uv)), 0.0), u_worldToView).xyz;
}

#endif
