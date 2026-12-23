#ifndef STAR_EVALUATE_SH
#define STAR_EVALUATE_SH

Pixel pixelAt(vec3 position, vec3 normal, vec4 tangent, vec2 uv, vec4 custom, float object)
{
    Pixel pixel;
    pixel.position = position;
    pixel.toEye = u_eye.xyz - position;
    pixel.normal = facing(normal, pixel.toEye, objectTexel(object, 6).w);
    pixel.tangent = tangent;
    pixel.uv = uv;
    pixel.custom = custom;
    pixel.object = object;
    return pixel;
}

Material materialAt(Pixel pixel)
{
    Material material = standardMaterial(pixel);
#ifdef HAS_SURFACE
    surface(material, pixel);
#endif
    material.roughness = clamp(material.roughness, MIN_ROUGHNESS, 1.0);
    material.clearcoatRoughness = clamp(material.clearcoatRoughness, MIN_ROUGHNESS, 1.0);
    return material;
}

#ifdef HAS_CUSTOM
#define PIXEL pixelAt(v_position, v_normal, v_tangent, v_texcoord0, v_color0, v_object.x)
#else
#define PIXEL pixelAt(v_position, v_normal, v_tangent, v_texcoord0, vec4_splat(0.0), v_object.x)
#endif

#endif
