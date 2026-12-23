#ifndef STAR_MATERIAL_SH
#define STAR_MATERIAL_SH

#include "view.sh"
#include "objects.sh"

#define MIN_ROUGHNESS 0.045

SAMPLER2D(s_albedo, 0);
SAMPLER2D(s_normal, 1);
SAMPLER2D(s_metalRough, 2);
SAMPLER2D(s_emissive, 3);
SAMPLER2D(s_occlusion, 4);

struct Vertex
{
    vec3 position;
    vec3 normal;
    vec2 uv;
    vec4 custom;
    float time;
};

struct Pixel
{
    vec3 position;
    vec3 normal;
    vec4 tangent;
    vec3 toEye;
    vec2 uv;
    vec4 custom;
    float object;
};

struct Material
{
    vec3 baseColor;
    float opacity;
    float metallic;
    float roughness;
    float occlusion;
    float clearcoat;
    float clearcoatRoughness;
    vec3 normal;
    vec3 emissive;
    vec3 sheen;
    vec3 subsurface;
    float transmission;
    float refraction;
};

vec3 facing(vec3 normal, vec3 toEye, float doubleSided)
{
    vec3 N = normalize(normal);
    return doubleSided > 0.5 && dot(N, toEye) < 0.0 ? -N : N;
}

vec3 bumped(vec3 N, vec4 tangent, vec3 bump)
{
    vec3 T = tangent.xyz - N * dot(N, tangent.xyz);
    float size = dot(T, T);
    if (size < 1e-10)
        return N;
    T *= inversesqrt(size);
    vec3 B = cross(N, T) * tangent.w;
    return normalize(T * bump.x + B * bump.y + N * max(bump.z, 1e-3));
}

Material standardMaterial(Pixel pixel)
{
    vec4 base = objectTexel(pixel.object, 3) * texture2DBias(s_albedo, pixel.uv, u_detail.x);
    vec4 factors = objectTexel(pixel.object, 4);
    vec3 metalRough = texture2DBias(s_metalRough, pixel.uv, u_detail.x).xyz;
    vec4 finish = objectTexel(pixel.object, 6);

    Material material;
    material.baseColor = base.rgb;
    material.opacity = base.a;
    material.metallic = saturate(factors.x * metalRough.b);
    material.roughness = factors.y * metalRough.g;
    material.occlusion = mix(1.0, texture2DBias(s_occlusion, pixel.uv, u_detail.x).x, factors.w);
    material.clearcoat = finish.x;
    material.clearcoatRoughness = finish.y;
    vec4 cloth = objectTexel(pixel.object, 7);
    vec4 inside = objectTexel(pixel.object, 8);
    material.sheen = cloth.rgb;
    material.transmission = cloth.a;
    material.subsurface = inside.rgb;
    material.refraction = inside.a;
    material.emissive = objectTexel(pixel.object, 5).rgb * texture2DBias(s_emissive, pixel.uv, u_detail.x).rgb;
    material.normal = pixel.normal;
    if (factors.z > 0.0)
    {
        vec2 bump = texture2DBias(s_normal, pixel.uv, u_detail.x).xy * 2.0 - 1.0;
        float up = sqrt(saturate(1.0 - dot(bump, bump)));
        material.normal = bumped(pixel.normal, pixel.tangent, vec3(bump * factors.z, up));
    }
    return material;
}

#endif
