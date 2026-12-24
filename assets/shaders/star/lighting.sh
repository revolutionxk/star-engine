#ifndef STAR_LIGHTING_SH
#define STAR_LIGHTING_SH

#include "view.sh"
#include "objects.sh"
#include "brdf.sh"
#include "shadows.sh"
#include "environment.sh"
#include "indirect.sh"
#include "reflection_probes.sh"

#define GRID_COLUMNS 16.0
#define GRID_ROWS 9.0
#define GRID_SLICES 24.0
#define GRID_CELLS 3456
#define LIGHT_TEXELS 4
#define SPOT_LIGHT 1.5
#define AREA_LIGHT 2.5
#define PI 3.14159265
#define SUN_RADIUS 0.0046

uniform vec4 u_sunDirection;
uniform vec4 u_sunColor;
uniform vec4 u_lightGrid;
uniform vec4 u_viewStyle;

SAMPLER2D(s_ambientOcclusion, 9);
SAMPLER2D(s_reflections, 10);
SAMPLER2D(s_lights, 13);

vec4 lightTexel(int index)
{
    return texelFetch(s_lights, tableCell(index), 0);
}

float gridTexel(int index)
{
    vec4 four = texelFetch(s_lights, tableCell(int(u_lightGrid.y) + (index >> 2)), 0);
    int part = index & 3;
    if (part == 0) return four.x;
    if (part == 1) return four.y;
    return part == 2 ? four.z : four.w;
}

int gridCell(vec2 ndc, float viewDepth)
{
    vec2 cells = vec2(GRID_COLUMNS, GRID_ROWS);
    vec2 at = clamp(floor((ndc * 0.5 + 0.5) * cells), vec2_splat(0.0), cells - 1.0);
    float slice = clamp(floor(log2(max(viewDepth, 1e-3)) * u_lightGrid.x), 0.0, GRID_SLICES - 1.0);
    return int(at.x + (at.y + slice * GRID_ROWS) * GRID_COLUMNS);
}

#include "cloud_shadows.sh"
#include "caustics.sh"

vec3 cascadeTint(float viewDepth, int count)
{
    int cascade = cascadeAt(viewDepth, count, 0.0);
    if (cascade == 0) return vec3(1.0, 0.35, 0.35);
    if (cascade == 1) return vec3(0.35, 1.0, 0.35);
    if (cascade == 2) return vec3(0.35, 0.55, 1.0);
    return vec3(1.0, 1.0, 0.35);
}

int faceTowards(vec3 way)
{
    vec3 size = abs(way);
    if (size.x >= size.y && size.x >= size.z)
        return way.x > 0.0 ? 0 : 1;
    if (size.y >= size.z)
        return way.y > 0.0 ? 2 : 3;
    return way.z > 0.0 ? 4 : 5;
}

float beamOf(float along, vec4 shape, float kind)
{
    return kind > AREA_LIGHT ? saturate(along) : square(saturate(along * shape.x + shape.y));
}

float outOfItself(Surface s, vec3 L)
{
    return 0.25 * saturate(1.0 - dot(s.flatNormal, L) * 5.0);
}

float localShadow(int face, vec3 L, float texel, Surface s, float turn, float softness, float push)
{
    float slope = sqrt(1.0 - square(saturate(dot(s.flatNormal, L))));
    vec4 at = vec4(s.position + s.flatNormal * (texel * (1.0 + 2.0 * slope)) + L * max(texel, push), 1.0);
    vec4 tile = lightTexel(face + 4);
    float w = dot(lightTexel(face + 3), at);
    vec3 place = vec3(dot(lightTexel(face), at), dot(lightTexel(face + 1), at), dot(lightTexel(face + 2), at)) / w;
    return litThrough(place, tile, vec2(1.0, u_shadowStyle.w) * (softness * u_detail.y), vec3_splat(0.0), turn,
                      int(u_detail.z * 0.67));
}

vec3 edgeSeen(vec3 a, vec3 b)
{
    float along = dot(a, b);
    float turn = (0.8543985 + (0.4965155 + 0.0145206 * abs(along)) * abs(along)) /
                 (3.4175940 + (4.1616724 + abs(along)) * abs(along));
    float scale = along > 0.0 ? turn : 0.5 * inversesqrt(max(1.0 - along * along, 1e-7)) - turn;
    return cross(a, b) * scale;
}

void addAreaLight(inout Light sum, Surface s, vec4 place, vec3 color, vec4 aim, vec4 shape, float receives, float turn)
{
    vec3 above = abs(aim.y) < 0.99 ? vec3(0.0, 1.0, 0.0) : vec3(1.0, 0.0, 0.0);
    vec3 across = normalize(cross(above, aim.xyz));
    vec3 upwards = cross(aim.xyz, across);
    vec3 right = across * cos(shape.w) + upwards * sin(shape.w);
    vec3 up = cross(aim.xyz, right);
    vec3 toCenter = place.xyz - s.position;
    if (dot(toCenter, aim.xyz) >= 0.0)
        return;

    vec3 wide = right * shape.x;
    vec3 tall = up * shape.y;
    vec3 a = normalize(toCenter - wide - tall);
    vec3 b = normalize(toCenter + wide - tall);
    vec3 c = normalize(toCenter + wide + tall);
    vec3 d = normalize(toCenter - wide + tall);
    vec3 seen = edgeSeen(a, b) + edgeSeen(b, c) + edgeSeen(c, d) + edgeSeen(d, a);
    float size = length(seen);
    seen *= dot(seen, toCenter) < 0.0 ? -1.0 : 1.0;
    float cover = max((size * size + dot(seen, s.normal)) / (size + 1.0), 0.0);

    float away2 = max(dot(toCenter, toCenter), 1e-4);
    float window = square(saturate(1.0 - square(away2 * place.w)));
    if (window <= 0.0 || cover <= 0.0)
        return;
    float lit = window;
    vec3 L = toCenter * inversesqrt(away2);
    if (aim.w >= 0.0 && receives > 0.5)
        lit *= localShadow(int(aim.w), L, shape.z * sqrt(away2), s, turn, 5.0, outOfItself(s, L));

    vec3 R = reflect(-s.view, s.normal);
    float facing = dot(R, aim.xyz);
    vec3 hit = facing < -1e-4 ? R * (dot(toCenter, aim.xyz) / facing) : R * 1000.0;
    vec2 at = vec2(dot(hit - toCenter, right), dot(hit - toCenter, up));
    at = clamp(at, -shape.xy, shape.xy);
    vec3 nearest = toCenter + right * at.x + up * at.y;
    float reach2 = max(dot(nearest, nearest), 1e-4);
    vec3 shine = nearest * inversesqrt(reach2);

    float area = 4.0 * shape.x * shape.y;
    float rough = sqrt(s.a2);
    float widened = saturate(rough + sqrt(area) * inversesqrt(reach2) * 0.35);
    Surface polished = s;
    polished.sheen = vec3_splat(0.0);
    Light glint;
    glint.diffuse = vec3_splat(0.0);
    glint.specular = vec3_splat(0.0);
    if (dot(s.normal, shine) > 0.0)
        addLight(glint, polished, shine, shine, color * (lit * saturate(dot(-shine, aim.xyz)) * square(rough / widened) / reach2));
    sum.specular += glint.specular + sheenTowards(s, L) * color * (lit * saturate(dot(-L, aim.xyz)) / away2);
    sum.diffuse += s.diffuse * color * (cover * lit * PI / area);
}

void addTableLight(inout Light sum, Surface s, int index, float receives, float turn)
{
    vec4 place = lightTexel(index);
    vec4 color = lightTexel(index + 1);
    vec4 aim = lightTexel(index + 2);
    vec4 shape = lightTexel(index + 3);

    if (color.w > AREA_LIGHT)
    {
        addAreaLight(sum, s, place, color.rgb, aim, shape, receives, turn);
        return;
    }

    vec3 L = -aim.xyz;
    float reach = 1.0;
    float away = 0.0;
    if (color.w > 0.5)
    {
        vec3 toLight = place.xyz - s.position;
        float away2 = max(dot(toLight, toLight), 1e-4);
        float window = saturate(1.0 - square(away2 * place.w));
        away = sqrt(away2);
        L = toLight / away;
        reach = window * window / away2;
        if (color.w > SPOT_LIGHT)
            reach *= beamOf(dot(-L, aim.xyz), shape, color.w);
    }

    if (reach <= 0.0 || !isReached(s, L))
        return;
    if (aim.w >= 0.0 && receives > 0.5)
    {
        int face = int(aim.w) + (color.w > SPOT_LIGHT ? 0 : faceTowards(-L) * 5);
        reach *= localShadow(face, L, shape.z * away, s, turn, 1.6, isWrapped(s) ? outOfItself(s, L) : 0.0);
    }
    addLight(sum, s, L, L, color.rgb * reach);
}

vec3 sunHighlight(Surface s, vec3 sun)
{
    vec3 R = reflect(-s.view, s.normal);
    float along = dot(sun, R);
    float edge = cos(SUN_RADIUS);
    if (along >= edge)
        return R;
    return normalize(edge * sun + normalize(R - along * sun) * sin(SUN_RADIUS));
}

Light lightReaching(Surface s, vec4 clip, vec2 pixel, float receivesShadow)
{
    vec2 noise = vec2(interleavedNoise(pixel), interleavedNoise(pixel.yx + 47.0));
    float viewDepth = clip.w;
    int cascades = int(u_sunColor.w);

    Light sum;
    sum.diffuse = vec3_splat(0.0);
    sum.specular = vec3_splat(0.0);

    vec3 sun = u_sunDirection.xyz;
    if (dot(u_sunColor.rgb, vec3_splat(1.0)) > 0.0 && isReached(s, sun))
    {
        float lit = cascades > 0 && receivesShadow > 0.5
            ? sunShadow(s.position + sun * (isWrapped(s) ? outOfItself(s, sun) : 0.0), s.flatNormal, sun, viewDepth, cascades, noise)
            : 1.0;
        if (lit > 0.0)
            lit *= underClouds(s.position) * underWater(s.position, sun);
        if (lit > 0.0)
            addLight(sum, s, sun, sunHighlight(s, sun), u_sunColor.rgb * lit);
    }

    int cell = gridCell(clip.xy / clip.w, viewDepth);
    int span = int(gridTexel(cell));
    int first = GRID_CELLS + (span >> 8);
    int everywhere = int(u_lightGrid.z);
    int count = everywhere + (span & 255);
    for (int i = 0; i < count; ++i)
    {
        bool isNear = i >= everywhere;
        int light = isNear ? int(gridTexel(first + i - everywhere)) : i;
        addTableLight(sum, s, light * LIGHT_TEXELS, receivesShadow, isNear ? noise.y * 6.2831853 : 0.0);
    }
    return sum;
}

Light lightAround(Surface s, vec3 albedo, vec4 reflected)
{
    vec3 mirrored = (s.f0 * s.dfg.x + s.dfg.y) * s.energy;
    vec3 R = reflect(-s.view, s.normal);
    float horizon = square(saturate(1.0 + dot(R, s.flatNormal)));
    float shaded = specularOcclusion(s.NdV, s.occlusion, s.roughness) * horizon;
    vec3 lobe = normalize(mix(R, s.normal, s.roughness * s.roughness));
    vec3 around = radianceFrom(lobe, s.roughness);
    vec3 irradiance = irradianceFrom(s.normal);
    float sheltered = 1.0;

    Indirect indirect = indirectAt(s.position, s.normal, s.view, lobe);
    if (indirect.cover > 0.0)
    {
        vec3 weights = vec3(0.2126, 0.7152, 0.0722);
        float open = min(dot(indirect.mirrored, weights) / max(dot(irradianceFrom(lobe), weights), 1e-4), 1.0);
        vec3 inside = mix(around * open, indirect.mirrored, smoothstep(0.2, 0.7, s.roughness));
        around = mix(around, inside, indirect.cover);
        irradiance = mix(irradiance, indirect.along, indirect.cover);
        sheltered = mix(1.0, open, indirect.cover);
    }
    vec4 room = roomSeen(s.position, lobe, s.roughness);
    around = (around * (1.0 - room.a) + room.rgb) * shaded;

    Light sum;
    sum.diffuse = irradiance * s.diffuse * bouncedOcclusion(s.occlusion, albedo);
    sum.specular = mix(around, reflected.rgb, reflected.a) * mirrored;
    if (dot(s.sheen, vec3_splat(1.0)) > 0.0)
        sum.specular += irradiance * s.sheen * (sheenAround(s.NdV, s.sheenRoughness) * s.occlusion);
    if (s.coat > 0.0)
    {
        float coatF = (0.04 + 0.96 * fifth(1.0 - saturate(dot(s.flatNormal, s.view)))) * s.coat;
        vec3 coatWay = reflect(-s.view, s.flatNormal);
        vec4 coatRoom = roomSeen(s.position, coatWay, s.coatRoughness);
        vec3 coated = radianceFrom(coatWay, s.coatRoughness) * (sheltered * (1.0 - coatRoom.a)) + coatRoom.rgb;
        sum.diffuse *= 1.0 - coatF;
        sum.specular = sum.specular * (1.0 - coatF) + coated * (coatF * shaded);
    }
    return sum;
}

#endif
