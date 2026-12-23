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

vec3 seenThrough(vec2 screenUv, vec2 pixel, Surface s, Material material)
{
    vec3 lean = mul(u_worldToView, vec4(s.normal, 0.0)).xyz;
    vec2 aside = vec2(-lean.x, screenUpwards() * lean.y) * (material.refraction * 0.32 * (0.25 + 0.75 * (1.0 - s.NdV)));
    vec2 center = screenUv + aside;
    float blur = material.roughness * material.roughness * 0.09;
    if (blur < 0.0008)
        return texture2DLod(s_reflections, center, 0.0).rgb;
    vec3 sum = vec3_splat(0.0);
    float turn = interleavedNoise(pixel) * 6.2831853;
    for (int i = 0; i < 12; ++i)
        sum += min(texture2DLod(s_reflections, center + vogelDisk(i, 12.0, turn) * blur * vec2(u_screen.y * u_screen.z, 1.0), 0.0).rgb, vec3_splat(64.0));
    return sum / 12.0;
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
    s.sheen = material.sheen;
    s.sheenRoughness = max(material.roughness, 0.15);
    s.wrap = saturate(material.subsurface) * 0.6;

    float clear = u_viewStyle.z > 0.5 ? saturate(material.transmission) * (1.0 - material.metallic) : 0.0;
    float covered = 1.0 - max(s.sheen.r, max(s.sheen.g, s.sheen.b)) * sheenAround(s.NdV, s.sheenRoughness);
    vec3 albedo = material.baseColor * ((1.0 - material.metallic) * (1.0 - clear) * covered);
    s.diffuse = albedo * (1.0 - (s.f0 * s.dfg.x + s.dfg.y) * s.energy);

    vec4 reflected = vec4_splat(0.0);
    if (u_viewStyle.x > 0.5)
        s.occlusion = min(s.occlusion, texture2DLod(s_ambientOcclusion, screenUv, 0.0).x);
    if (u_viewStyle.y > 0.5 && u_viewStyle.z < 0.5)
        reflected = texture2DLod(s_reflections, screenUv, 0.0);

    if (viewMode() == VIEW_WIREFRAME || viewMode() > VIEW_LIGHT_ONLY)
    {
        gl_FragColor = inspected(material, s, reflected.rgb, v_curClip, v_prevClip);
        return;
    }

    Light direct = lightReaching(s, v_curClip, gl_FragCoord.xy, receivesShadows(v_object.x) ? 1.0 : 0.0);
    Light ambient = lightAround(s, albedo, reflected);

    float opacity = u_viewStyle.z > 0.5 ? material.opacity : 1.0;
    vec3 behind = vec3_splat(0.0);
    if (clear > 0.0)
    {
        float through = 1.0 - max(s.f0.r, max(s.f0.g, s.f0.b)) - fifth(1.0 - s.NdV) * 0.9;
        if (u_viewStyle.y > 0.5)
        {
            behind = seenThrough(screenUv, gl_FragCoord.xy, s, material) * material.baseColor * (clear * saturate(through));
            opacity = max(opacity, clear);
        }
        else
            opacity *= 1.0 - clear * saturate(through) * dot(material.baseColor, vec3_splat(0.3333));
    }
    vec3 color = (direct.diffuse + ambient.diffuse + material.emissive) * opacity + direct.specular + ambient.specular;
    if (u_viewStyle.w > 0.5 && u_sunColor.w > 0.5)
        color *= cascadeTint(v_curClip.w, int(u_sunColor.w));

    vec4 fog = fogAt(v_curClip.xy / v_curClip.w, v_curClip.w);
    color = color * fog.a + fog.rgb * (u_viewStyle.y > 0.5 ? opacity * (1.0 - clear) : opacity) + behind;

    gl_FragColor = vec4(min(color, vec3_splat(32000.0)), opacity);
}
