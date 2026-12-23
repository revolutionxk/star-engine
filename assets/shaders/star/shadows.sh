#ifndef STAR_SHADOWS_SH
#define STAR_SHADOWS_SH

#define MAX_CASCADES 4
#define GOLDEN_ANGLE 2.39996323

#include "view.sh"
#include "brdf.sh"

uniform mat4 u_cascades[MAX_CASCADES];
uniform vec4 u_cascadeTiles[MAX_CASCADES];
uniform vec4 u_cascadeSpans[MAX_CASCADES];
uniform vec4 u_shadowStyle;

SAMPLER2DSHADOW(s_shadows, 5);
SAMPLER2D(s_shadowDepth, 6);

vec2 vogelDisk(int index, float count, float turn)
{
    float angle = float(index) * GOLDEN_ANGLE + turn;
    return sqrt((float(index) + 0.5) / count) * vec2(cos(angle), sin(angle));
}

float litThrough(vec3 place, vec4 tile, vec2 radius, vec3 tilt, float turn, int count)
{
    float lit = 0.0;
    for (int i = 0; i < count; ++i)
    {
        vec2 offset = vogelDisk(i, float(count), turn);
        vec2 uv = clamp(place.xy + offset * radius, tile.xy, tile.zw);
        lit += shadow2D(s_shadows, vec3(uv, place.z + dot(tilt, vec3(offset, -length(offset)))));
    }
    return lit / float(count);
}

int cascadeAt(float viewDepth, int count, float dither)
{
    int cascade = 0;
    for (int i = 0; i < count - 1; ++i)
        if (viewDepth > u_cascadeSpans[i].x * (1.0 - 0.15 * dither))
            cascade = i + 1;
    return cascade;
}

float sunShadow(vec3 position, vec3 normal, vec3 sun, float viewDepth, int count, vec2 noise)
{
    float reach = u_cascadeSpans[count - 1].x;
    if (viewDepth >= reach)
        return 1.0;

    int cascade = cascadeAt(viewDepth, count, noise.x);
    vec4 tile = u_cascadeTiles[cascade];
    float texel = u_cascadeSpans[cascade].y;
    float depthRange = u_cascadeSpans[cascade].z;
    vec2 uvPerMeter = u_cascadeSpans[cascade].w * vec2(1.0, u_shadowStyle.w);

    float slope = sqrt(1.0 - square(saturate(dot(normal, sun))));
    vec3 lifted = position + normal * (texel * u_shadowStyle.y * (0.4 + slope)) + sun * (texel * u_shadowStyle.x);
    vec3 place = mul(u_cascades[cascade], vec4(lifted, 1.0)).xyz;

    float turn = noise.y * 6.2831853;
    float steep = max(dot(normal, sun), 0.05);
    vec2 across = mul(u_cascades[cascade], vec4(normal, 0.0)).xy / (uvPerMeter * steep);
    vec3 tilt = vec3(across * min(8.0 / max(length(across), 1e-4), 1.0), min(slope / steep, 4.0) * 0.3) / depthRange;
    float search = min(u_shadowStyle.z * 40.0, 1.5) + 2.0 * texel;
    float blockers = 0.0;
    float blockerDepth = 0.0;
    for (int i = 0; i < int(u_detail.w); ++i)
    {
        vec2 offset = vogelDisk(i, u_detail.w, turn);
        vec2 uv = clamp(place.xy + offset * (search * uvPerMeter), tile.xy, tile.zw);
        float depth = texture2DLod(s_shadowDepth, uv, 0.0).x;
        if (depth < place.z + dot(tilt, vec3(offset, -length(offset))) * search)
        {
            blockers += 1.0;
            blockerDepth += depth;
        }
    }

    if (blockers == 0.0)
        return 1.0;

    float away = (place.z - blockerDepth / blockers) * depthRange;
    float radius = clamp(away * u_shadowStyle.z, 1.4 * texel, search);
    float lit = litThrough(place, tile, radius * uvPerMeter, radius * tilt, turn, int(u_detail.z));
    return mix(lit, 1.0, saturate((viewDepth / reach - 0.9) * 10.0));
}

#endif
