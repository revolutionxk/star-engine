#ifndef STAR_GRASS_VERTEX_SH
#define STAR_GRASS_VERTEX_SH

#ifndef TRIMMED
#define TRIMMED 0.0
#endif

#include "vertex.sh"

#define THINNING 30.0
#define TURN 6.2831853
#define PUSHER_EDGE 1.8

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

struct Soil
{
    float height;
    float thickness;
    vec3 normal;
};

vec2 soilTexel(ivec2 at)
{
    vec4 texel = texelFetch(s_normal, at, 0);
    return vec2((texel.r * 65280.0 + texel.g * 255.0) / 65535.0, texel.b);
}

Soil soilAt(vec2 place)
{
    vec2 spot = clamp((place - u_grassPlace.xy) * u_grassPlace.z, vec2_splat(0.0), vec2_splat(u_grassWind.w - 0.001));
    ivec2 corner = ivec2(spot);
    vec2 inside = spot - vec2(corner);
    vec2 a = soilTexel(corner);
    vec2 b = soilTexel(corner + ivec2(1, 0));
    vec2 c = soilTexel(corner + ivec2(0, 1));
    vec2 d = soilTexel(corner + ivec2(1, 1));
    vec2 rise = inside.x > inside.y ? vec2(b.x - a.x, d.x - b.x) : vec2(d.x - c.x, c.x - a.x);
    Soil soil;
    soil.height = (a.x + dot(rise, inside)) * u_grassPlace.w;
    soil.thickness = mix(mix(a.y, b.y, inside.x), mix(c.y, d.y, inside.x), inside.y);
    rise *= u_grassPlace.w * u_grassPlace.z;
    soil.normal = normalize(vec3(-rise.x, 1.0, -rise.y));
    return soil;
}

struct Blade
{
    vec3 position;
    vec3 before;
    vec3 normal;
    vec3 color;
    float occlusion;
    float away;
};

vec2 windAt(vec2 root, vec4 chance, float time)
{
    vec2 wind = u_grassWind.xy;
    float speed = length(wind);
    if (speed < 1e-3)
        return vec2_splat(0.0);
    vec2 travelled = wind * time;
    float gust = rolling((root - travelled) * 0.13) * 0.7 + rolling((root - travelled * 1.6) * 0.5) * 0.3;
    float strength = min(speed * 0.13, 1.6);
    float shiver = sin(time * (4.0 + chance.z * 4.0) + chance.w * TURN) * 0.07;
    return wind / speed * (strength * (gust * 1.5 + shiver));
}

vec3 curveAt(vec2 bend, float size, float along, out vec3 way)
{
    vec3 middle = vec3(0.0, size * 0.55, 0.0);
    vec3 tip = normalize(vec3(bend.x, 1.0, bend.y)) * size;
    way = middle * (1.0 - along) + (tip - middle) * along;
    return middle * (2.0 * along * (1.0 - along)) + tip * (along * along);
}

vec3 pushedFrom(vec3 root, float size, int first, int count)
{
    vec3 push = vec3_splat(0.0);
    for (int i = 0; i < count; ++i)
    {
        vec4 pusher = tableTexel(first + i);
        vec2 apart = root.xz - pusher.xz;
        float far = length(apart);
        float above = (pusher.y - root.y) / max(size, 1e-3);
        float weight = (1.0 - smoothstep(0.5, PUSHER_EDGE, far / pusher.w)) * (1.0 - smoothstep(0.3, 1.0, above));
        push += vec3(apart / max(far, 1e-3) * (weight * 2.4), weight);
    }
    return vec3(push.xy, saturate(push.z));
}

Blade bladeAt(vec3 local, vec3 roll, vec2 uv, vec4 chance, float object, vec4 rowX, vec4 rowY, vec4 rowZ)
{
    vec4 growth = objectTexel(object, 4);
    vec4 sight = objectTexel(object, 5);
    float along = local.y;
    vec3 root = placed(rowX, rowY, rowZ, vec3(local.x, 0.0, local.z));
    Soil soil = soilAt(root.xz);
    root.y += soil.height;

    float lush = rolling(root.xz * 0.45) * 0.6 + rolling(root.xz * 0.11 + 31.7) * 0.4;
    float away = distance(root, sight.xyz) / sight.w;
    float kept = 1.0 / (1.0 + THINNING * away * away);
    float room = growth.x * soil.thickness * kept;
    float grown = saturate((room * 1.1 - uv.y) / max(room * 0.15, 1e-3)) * (1.0 - smoothstep(0.8, 1.0, away));
    float size = u_grassBlade.x * (1.0 - u_grassBlade.y * (chance.x * 0.9 + (1.0 - lush) * 0.6)) * grown;

    vec3 push = growth.z > 0.5 ? pushedFrom(root, size, int(growth.y), int(growth.z)) : vec3_splat(0.0);
    size *= 1.0 - 0.3 * push.z;

    vec2 facing = normalize(vec2(dot(rowX.xz, roll.xz), dot(rowZ.xz, roll.xz)));
    vec2 leaning = facing * (u_grassBlade.w * (0.2 + 1.3 * chance.y * chance.y)) + soil.normal.xz * 0.4 + push.xy;
    vec3 way;
    vec3 wayBefore;
    vec3 rise = curveAt(leaning + windAt(root.xz, chance, u_time.x), size, along, way);
    vec3 riseBefore = curveAt(leaning + windAt(root.xz, chance, u_time.y), size, along, wayBefore);

    vec2 across = vec2(-facing.y, facing.x);
    vec2 toEye = normalize(sight.xz - root.xz + vec2_splat(1e-4));
    vec2 open = vec2(-toEye.y, toEye.x);
    across = normalize(across + open * (dot(across, open) < 0.0 ? -0.8 : 0.8));
    float wide = u_grassBlade.z * (0.7 + 0.6 * chance.z) * inversesqrt(kept) * step(1e-3, grown) * (1.0 - TRIMMED);
    vec3 aside = vec3(across.x, 0.0, across.y) * (uv.x * 0.5 * wide * (1.0 - along * along));

    vec3 normal = normalize(cross(vec3(across.x, 0.0, across.y), way + vec3(0.0, 1e-4, 0.0)));
    normal = normal.y < 0.0 ? -normal : normal;
    normal = normalize(normal + vec3(across.x, 0.0, across.y) * (uv.x * 0.45));

    Blade blade;
    blade.position = root + rise + aside;
    blade.before = root + riseBefore + aside;
    blade.normal = normalize(mix(normal, soil.normal, saturate(0.55 + away)));
    float dry = smoothstep(0.0, 0.25, u_grassWind.z * 1.25 - (chance.w * 0.6 + lush * 0.65));
    vec3 tip = mix(u_grassTip.rgb, u_grassDry.rgb, dry) * (0.55 + 0.45 * chance.y + 0.45 * lush);
    vec3 color = mix(u_grassRoot.rgb, tip, along);
    float blended = smoothstep(0.25, 0.9, away);
    blade.color = mix(color, u_grassGround.rgb, blended * 0.9);
    blade.occlusion = mix(mix(0.35, 1.0, sqrt(along)), 1.0, blended);
    blade.away = away;
    return blade;
}

#endif
