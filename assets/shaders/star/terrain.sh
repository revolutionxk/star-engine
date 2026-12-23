#ifndef STAR_TERRAIN_SH
#define STAR_TERRAIN_SH

#include "material.sh"

uniform vec4 u_groundLook0;
uniform vec4 u_groundLook1;
uniform vec4 u_groundLook2;
uniform vec4 u_groundLook3;
uniform vec4 u_groundRepeats;
uniform vec4 u_groundStyle;
uniform vec4 u_groundGrass;
uniform vec4 u_groundShade;
uniform vec4 u_groundTint;

#define CLIFF_EDGE 0.08
#define FAR_REPEAT 0.17

struct Layer
{
    vec3 color;
    float roughness;
    float bump;
};

Layer layerOf(vec4 texel, vec4 look)
{
    Layer layer;
    layer.color = texel.rgb * look.rgb;
    layer.roughness = look.a;
    layer.bump = sqrt(dot(texel.rgb, vec3(0.3, 0.6, 0.1)));
    return layer;
}

#define GROUND(_sampler, _place, _far) mix(texture2DBias(_sampler, _place, u_detail.x), \
                                           texture2DBias(_sampler, (_place) * FAR_REPEAT, u_detail.x), _far)

vec4 cliffTexel(vec3 place, vec3 normal, float far)
{
    vec3 size = abs(normal);
    float side = smoothstep(0.35, 0.65, size.x / max(size.x + size.z, 1e-4));
    vec4 facingZ = GROUND(s_normal, place.xy * u_groundRepeats.y, far);
    vec4 facingX = GROUND(s_normal, place.zy * u_groundRepeats.y, far);
    return mix(facingZ, facingX, side);
}

vec3 raisedBy(float bump, vec3 place, vec3 normal, float strength)
{
    vec3 across = dFdx(place);
    vec3 down = dFdy(place);
    vec3 a = cross(down, normal);
    vec3 b = cross(normal, across);
    float area = dot(across, a);
    vec3 slope = sign(area) * (dFdx(bump) * a + dFdy(bump) * b);
    return normalize(max(abs(area), 1e-8) * normal - slope * strength);
}

float grassOver(vec4 paint, float flatness, float away)
{
    if (u_groundShade.x <= 0.0 || away >= u_groundShade.x)
        return 0.0;
    float grown = smoothstep(0.35, 0.7, dot(paint, u_groundGrass)) * smoothstep(u_groundShade.z - 0.05, u_groundShade.z + 0.05, flatness);
    return u_groundShade.y * grown * (1.0 - smoothstep(0.1, 0.8, away / u_groundShade.x));
}

Material groundMaterial(Pixel pixel)
{
    vec3 normal = normalize(pixel.normal);
    float away = length(pixel.toEye);
    float far = quality() >= QUALITY_MEDIUM ? smoothstep(12.0, 70.0, away) * 0.75 : 0.0;
    vec2 place = pixel.position.xz;

    vec4 paint = max(pixel.tangent, vec4_splat(0.0));
    float steep = 1.0 - smoothstep(u_groundStyle.x - CLIFF_EDGE, u_groundStyle.x + CLIFF_EDGE, normal.y);
    paint.xzw *= 1.0 - steep;
    paint.y += steep;

    Layer layers[4];
    layers[0] = layerOf(GROUND(s_albedo, place * u_groundRepeats.x, far), u_groundLook0);
    layers[1] = layerOf(cliffTexel(pixel.position, normal, far), u_groundLook1);
    layers[2] = layerOf(GROUND(s_metalRough, place * u_groundRepeats.z, far), u_groundLook2);
    layers[3] = layerOf(GROUND(s_emissive, place * u_groundRepeats.w, far), u_groundLook3);

    vec4 raised = paint * (vec4(layers[0].bump, layers[1].bump, layers[2].bump, layers[3].bump) + 0.35);
    float top = max(max(raised.x, raised.y), max(raised.z, raised.w));
    vec4 share = max(raised - top * 0.72, vec4_splat(0.0)) * step(vec4_splat(1e-4), paint);
    share /= max(dot(share, vec4_splat(1.0)), 1e-4);

    vec3 color = layers[0].color * share.x + layers[1].color * share.y + layers[2].color * share.z + layers[3].color * share.w;
    float roughness = layers[0].roughness * share.x + layers[1].roughness * share.y + layers[2].roughness * share.z + layers[3].roughness * share.w;
    float bump = layers[0].bump * share.x + layers[1].bump * share.y + layers[2].bump * share.z + layers[3].bump * share.w;

    Material material;
    float covered = grassOver(paint, normal.y, away);
    material.baseColor = mix(color, u_groundTint.rgb, covered) * (1.0 - covered * 0.6);
    material.opacity = 1.0;
    material.metallic = 0.0;
    material.roughness = roughness;
    material.occlusion = 1.0 - covered * 0.6;
    material.clearcoat = 0.0;
    material.clearcoatRoughness = 1.0;
    material.emissive = vec3_splat(0.0);
    material.sheen = vec3_splat(0.0);
    material.subsurface = vec3_splat(0.0);
    material.transmission = 0.0;
    material.refraction = 0.0;
    material.normal = normal;
    if (quality() >= QUALITY_MEDIUM)
        material.normal = raisedBy(bump, pixel.position, normal, u_groundStyle.y * 0.022 * (1.0 - smoothstep(10.0, 45.0, away)));
    return material;
}

#define standardMaterial groundMaterial

#endif
