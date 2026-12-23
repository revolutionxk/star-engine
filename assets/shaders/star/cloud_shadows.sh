#ifndef STAR_CLOUD_SHADOWS_SH
#define STAR_CLOUD_SHADOWS_SH

#define CLOUD_CELLS 64

uniform vec4 u_cloudShadow;
uniform vec4 u_cloudShadowTable;

float cloudCell(ivec2 cell)
{
    cell = clamp(cell, ivec2(0, 0), ivec2(CLOUD_CELLS - 1, CLOUD_CELLS - 1));
    vec4 four = lightTexel(int(u_cloudShadowTable.x) + cell.y * (CLOUD_CELLS / 4) + (cell.x >> 2));
    int part = cell.x & 3;
    if (part == 0) return four.x;
    if (part == 1) return four.y;
    return part == 2 ? four.z : four.w;
}

float underClouds(vec3 position)
{
    if (u_cloudShadow.z <= 0.0)
        return 1.0;
    vec2 above = position.xz + u_sunDirection.xz * ((u_cloudShadow.w - position.y) / max(u_sunDirection.y, 0.12));
    vec2 place = (above - u_cloudShadow.xy) * u_cloudShadow.z - 0.5;
    vec2 low = floor(place);
    vec2 share = place - low;
    ivec2 cell = ivec2(low);
    vec2 aside = abs(place / float(CLOUD_CELLS) - 0.5) * 2.0;
    float beyond = smoothstep(0.7, 0.95, max(aside.x, aside.y));
    if (beyond >= 1.0)
        return u_cloudShadowTable.y;
    float lit = mix(mix(cloudCell(cell), cloudCell(cell + ivec2(1, 0)), share.x),
                    mix(cloudCell(cell + ivec2(0, 1)), cloudCell(cell + ivec2(1, 1)), share.x), share.y);
    return mix(lit, u_cloudShadowTable.y, beyond);
}

#endif
