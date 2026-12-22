$input v_position, v_normal, v_tangent, v_texcoord0, v_object, v_curClip, v_prevClip

#include <bgfx_shader.sh>
#include "surface.sh"
#include "brdf.sh"
#include "shadows.sh"
#include "environment.sh"

#define GRID_COLUMNS 16.0
#define GRID_ROWS 9.0
#define GRID_SLICES 24.0
#define GRID_CELLS 3456
#define LIGHT_TEXELS 4
#define SPOT_LIGHT 1.5
#define SUN_RADIUS 0.0046

uniform vec4 u_sunDirection;
uniform vec4 u_sunColor;
uniform vec4 u_lightGrid;
uniform vec4 u_viewStyle;

SAMPLER2D(s_emissive, 3);
SAMPLER2D(s_occlusion, 4);
SAMPLER2D(s_ambientOcclusion, 9);
SAMPLER2D(s_reflections, 10);
SAMPLER2D(s_lights, 13);
SAMPLER2D(s_lightGrid, 14);

vec4 lightTexel(int index)
{
    return texelFetch(s_lights, tableCell(index), 0);
}

float gridTexel(int index)
{
    return texelFetch(s_lightGrid, tableCell(index), 0).x;
}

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

float localShadow(int face, vec3 L, float texel, Surface s, float turn)
{
    float slope = sqrt(1.0 - square(saturate(dot(s.flatNormal, L))));
    vec4 at = vec4(s.position + s.flatNormal * (texel * (1.0 + 2.0 * slope)) + L * texel, 1.0);
    vec4 tile = lightTexel(face + 4);
    float w = dot(lightTexel(face + 3), at);
    vec3 place = vec3(dot(lightTexel(face), at), dot(lightTexel(face + 1), at), dot(lightTexel(face + 2), at)) / w;
    return litThrough(place, tile, vec2_splat(2.0) * u_shadowStyle.w, turn, 8);
}

void addTableLight(inout Light sum, Surface s, int index, float receives, float turn)
{
    vec4 place = lightTexel(index);
    vec4 color = lightTexel(index + 1);
    vec4 aim = lightTexel(index + 2);
    vec4 shape = lightTexel(index + 3);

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
            reach *= square(saturate(dot(-L, aim.xyz) * shape.x + shape.y));
    }

    if (reach <= 0.0 || dot(s.normal, L) <= 0.0)
        return;
    if (aim.w >= 0.0 && receives > 0.5)
    {
        int face = int(aim.w) + (color.w > SPOT_LIGHT ? 0 : faceTowards(-L) * 5);
        reach *= localShadow(face, L, shape.z * away, s, turn);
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

void main()
{
    vec4 base = objectTexel(v_object, 6);
    vec4 factors = objectTexel(v_object, 7);
    vec4 glow = objectTexel(v_object, 8);
    vec4 finish = objectTexel(v_object, 9);

    base *= texture2D(s_albedo, v_texcoord0);
    vec2 metalRough = metalRoughOf(factors, v_texcoord0);
    vec3 toEye = u_eye.xyz - v_position;

    Surface s;
    s.position = v_position;
    s.view = normalize(toEye);
    s.normal = normalOf(v_normal, v_tangent, v_texcoord0, factors.z, finish.w, toEye);
    s.flatNormal = normalize(v_normal);
    if (finish.w > 0.5 && dot(s.flatNormal, toEye) < 0.0)
        s.flatNormal = -s.flatNormal;
    s.NdV = clamp(dot(s.normal, s.view), 1e-3, 1.0);
    s.roughness = metalRough.y;
    s.a2 = filteredA2(s.normal, s.roughness);
    s.f0 = mix(vec3_splat(DIELECTRIC_F0), base.rgb, metalRough.x);
    s.dfg = dfgOf(s.NdV, s.roughness);
    s.energy = 1.0 + s.f0 * (1.0 / max(s.dfg.x + s.dfg.y, 0.05) - 1.0);
    s.occlusion = mix(1.0, texture2D(s_occlusion, v_texcoord0).x, factors.w);
    s.coat = finish.x;
    s.coatRoughness = max(finish.y, MIN_ROUGHNESS);

    vec3 mirrored = (s.f0 * s.dfg.x + s.dfg.y) * s.energy;
    vec3 albedo = base.rgb * (1.0 - metalRough.x);
    s.diffuse = albedo * (1.0 - mirrored);

    float viewDepth = v_curClip.w;
    vec2 screenUv = gl_FragCoord.xy * u_screen.zw;
    vec2 noise = vec2(interleavedNoise(gl_FragCoord.xy), interleavedNoise(gl_FragCoord.yx + 47.0));

    Light sum;
    sum.diffuse = vec3_splat(0.0);
    sum.specular = vec3_splat(0.0);

    int cascades = int(u_sunColor.w);
    vec3 sun = u_sunDirection.xyz;
    if (dot(u_sunColor.rgb, vec3_splat(1.0)) > 0.0 && dot(s.normal, sun) > 0.0)
    {
        float lit = cascades > 0 && finish.z > 0.5
            ? sunShadow(s.position, s.flatNormal, sun, viewDepth, cascades, noise)
            : 1.0;
        if (lit > 0.0)
            addLight(sum, s, sun, sunHighlight(s, sun), u_sunColor.rgb * lit);
    }

    for (int i = 0; i < int(u_lightGrid.z); ++i)
        addTableLight(sum, s, i * LIGHT_TEXELS, finish.z, 0.0);

    vec2 ndc = v_curClip.xy / v_curClip.w * 0.5 + 0.5;
    float slice = clamp(floor(log2(max(viewDepth, 1e-3)) * u_lightGrid.x + u_lightGrid.y), 0.0, GRID_SLICES - 1.0);
    vec2 column = clamp(floor(ndc * vec2(GRID_COLUMNS, GRID_ROWS)), vec2_splat(0.0), vec2(GRID_COLUMNS, GRID_ROWS) - 1.0);
    int span = int(gridTexel(int(column.x + (column.y + slice * GRID_ROWS) * GRID_COLUMNS)));
    int first = GRID_CELLS + span / 256;
    int count = span % 256;
    for (int j = 0; j < count; ++j)
        addTableLight(sum, s, int(gridTexel(first + j)) * LIGHT_TEXELS, finish.z, noise.y * 6.2831853);

    float occlusion = s.occlusion;
    vec4 reflected = vec4_splat(0.0);
    if (u_viewStyle.x > 0.5)
        occlusion = min(occlusion, texture2DLod(s_ambientOcclusion, screenUv, 0.0).x);
    if (u_viewStyle.y > 0.5)
        reflected = texture2DLod(s_reflections, screenUv, 0.0);

    vec3 R = reflect(-s.view, s.normal);
    float horizon = square(saturate(1.0 + dot(R, s.flatNormal)));
    float shaded = specularOcclusion(s.NdV, occlusion, s.roughness) * horizon;
    vec3 lobe = normalize(mix(R, s.normal, s.roughness * s.roughness));
    vec3 around = radianceFrom(lobe, s.roughness) * shaded;
    vec3 ambientDiffuse = irradianceFrom(s.normal) * s.diffuse * bouncedOcclusion(occlusion, albedo);
    vec3 ambientSpecular = mix(around, reflected.rgb, reflected.a) * mirrored;
    if (s.coat > 0.0)
    {
        float coatNdV = saturate(dot(s.flatNormal, s.view));
        float coatF = (0.04 + 0.96 * fifth(1.0 - coatNdV)) * s.coat;
        vec3 coatR = reflect(-s.view, s.flatNormal);
        ambientDiffuse *= 1.0 - coatF;
        ambientSpecular = ambientSpecular * (1.0 - coatF) + radianceFrom(coatR, s.coatRoughness) * (coatF * shaded);
    }
    sum.diffuse += ambientDiffuse;
    sum.specular += ambientSpecular;

    float opacity = u_viewStyle.z > 0.5 ? base.a : 1.0;
    vec3 emissive = glow.rgb * texture2D(s_emissive, v_texcoord0).rgb;
    vec3 color = (sum.diffuse + emissive) * opacity + sum.specular;
    if (u_viewStyle.w > 0.5 && cascades > 0)
        color *= cascadeTint(viewDepth, cascades);

    gl_FragColor = vec4(min(color, vec3_splat(32000.0)), opacity);
}
