#include "evaluate.sh"
#include "../lighting.sh"
#include "../decals.sh"
#include "../fog.sh"
#include "../inspect.sh"

#define DIELECTRIC_F0 0.04

void cover(inout Material material, Decals decals)
{
    vec3 color = sqrt(material.baseColor) * decals.color.a + decals.color.rgb;
    material.baseColor = color * color;
    material.emissive = material.emissive * decals.color.a + glowOf(decals);
    material.roughness = max(material.roughness * decals.finish.a + decals.finish.r, MIN_ROUGHNESS);
    material.metallic = material.metallic * decals.finish.a + decals.finish.g;
    material.clearcoat *= decals.finish.a;
    material.normal = turnedBy(decals, material.normal);
}

void main()
{
    Pixel pixel = PIXEL;
    Material material = materialAt(pixel);
    vec2 screenUv = gl_FragCoord.xy * u_screen.zw;
    if (u_decals.x > 0.5 && receivesDecals(pixel.object))
        cover(material, decalsAt(screenUv));
    if (viewMode() == VIEW_LIGHT_ONLY)
    {
        material.baseColor = vec3_splat(GRAY_SURFACE);
        material.metallic = 0.0;
        material.emissive = vec3_splat(0.0);
    }

    Surface s;
    s.position = pixel.position;
    s.view = normalize(pixel.toEye);
    s.normal = material.normal;
    s.flatNormal = pixel.normal;
    s.NdV = clamp(dot(s.normal, s.view), 1e-3, 1.0);
    s.roughness = material.roughness;
    s.a2 = filteredA2(s.normal, s.roughness);
    s.f0 = mix(vec3_splat(DIELECTRIC_F0), material.baseColor, material.metallic);
    s.dfg = dfgOf(s.NdV, s.roughness);
    s.energy = 1.0 + s.f0 * (1.0 / max(s.dfg.x + s.dfg.y, 0.05) - 1.0);
    s.occlusion = material.occlusion;
    s.coat = material.clearcoat;
    s.coatRoughness = material.clearcoatRoughness;

    vec3 albedo = material.baseColor * (1.0 - material.metallic);
    s.diffuse = albedo * (1.0 - (s.f0 * s.dfg.x + s.dfg.y) * s.energy);

    vec4 reflected = vec4_splat(0.0);
    if (u_viewStyle.x > 0.5)
        s.occlusion = min(s.occlusion, texture2DLod(s_ambientOcclusion, screenUv, 0.0).x);
    if (u_viewStyle.y > 0.5)
        reflected = texture2DLod(s_reflections, screenUv, 0.0);

    if (viewMode() == VIEW_WIREFRAME || viewMode() > VIEW_LIGHT_ONLY)
    {
        gl_FragColor = inspected(material, s, reflected.rgb, v_curClip, v_prevClip);
        return;
    }

    Light direct = lightReaching(s, v_curClip, gl_FragCoord.xy, receivesShadows(v_object.x) ? 1.0 : 0.0);
    Light ambient = lightAround(s, albedo, reflected);

    float opacity = u_viewStyle.z > 0.5 ? material.opacity : 1.0;
    vec3 color = (direct.diffuse + ambient.diffuse + material.emissive) * opacity + direct.specular + ambient.specular;
    if (u_viewStyle.w > 0.5 && u_sunColor.w > 0.5)
        color *= cascadeTint(v_curClip.w, int(u_sunColor.w));

    vec4 fog = fogAt(v_curClip.xy / v_curClip.w, v_curClip.w);
    color = color * fog.a + fog.rgb * opacity;

    gl_FragColor = vec4(min(color, vec3_splat(32000.0)), opacity);
}
