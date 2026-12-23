#ifndef STAR_GRASS_SH
#define STAR_GRASS_SH

#include "material.sh"

uniform vec4 u_grassPlace;
uniform vec4 u_grassBlade;
uniform vec4 u_grassWind;
uniform vec4 u_grassRoot;
uniform vec4 u_grassTip;
uniform vec4 u_grassDry;
uniform vec4 u_grassGround;

#define LEAST_FACING 0.5

Material grassMaterial(Pixel pixel)
{
    vec3 view = normalize(pixel.toEye);
    vec3 normal = normalize(pixel.normal);
    normal = normalize(normal + view * max(LEAST_FACING - dot(normal, view), 0.0));

    Material material;
    material.baseColor = pixel.tangent.rgb;
    material.opacity = 1.0;
    material.metallic = 0.0;
    material.roughness = 0.9;
    material.occlusion = pixel.tangent.a;
    material.clearcoat = 0.0;
    material.clearcoatRoughness = 1.0;
    material.normal = normal;
    material.emissive = vec3_splat(0.0);
    material.sheen = vec3_splat(0.0);
    material.subsurface = saturate(pixel.tangent.rgb * 2.0);
    material.transmission = 0.0;
    material.refraction = 0.0;
    return material;
}

#define standardMaterial grassMaterial

#endif
