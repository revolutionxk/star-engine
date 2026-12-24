#ifndef STAR_NOISE_SH
#define STAR_NOISE_SH

float scattered(ivec2 cell)
{
    uint mixed = uint(cell.x) * 1597334677u ^ uint(cell.y) * 3812015801u;
    mixed = (mixed ^ (mixed >> 15u)) * 2246822519u;
    return float((mixed ^ (mixed >> 13u)) & 65535u) / 65535.0;
}

float rolling(vec2 place)
{
    vec2 corner = floor(place);
    ivec2 cell = ivec2(corner);
    vec2 inside = place - corner;
    inside *= inside * (3.0 - 2.0 * inside);
    return mix(mix(scattered(cell), scattered(cell + ivec2(1, 0)), inside.x),
               mix(scattered(cell + ivec2(0, 1)), scattered(cell + ivec2(1, 1)), inside.x), inside.y);
}

#endif
