#ifndef STAR_INSPECT_SH
#define STAR_INSPECT_SH

#define VIEW_WIREFRAME 1
#define VIEW_LIGHT_ONLY 3
#define VIEW_BASE_COLOR 4
#define VIEW_NORMALS 5
#define VIEW_ROUGHNESS 6
#define VIEW_METALLIC 7
#define VIEW_OCCLUSION 8
#define VIEW_REFLECTIONS 9
#define VIEW_DEPTH 10
#define VIEW_MOTION 11
#define VIEW_LIGHT_COUNT 12
#define VIEW_CASCADES 13

#define MOST_LIGHTS_SHOWN 16.0
#define GRAY_SURFACE 0.5

int viewMode()
{
    return int(u_viewMode.x);
}

vec3 asShown(vec3 color)
{
    return pow(saturate(color), vec3_splat(2.2));
}

vec3 heat(float amount)
{
    float x = saturate(amount);
    return saturate(vec3(1.5 - abs(4.0 * x - 3.0), 1.5 - abs(4.0 * x - 2.0), 1.5 - abs(4.0 * x - 1.0)));
}

float lightsAt(vec4 clip)
{
    int span = int(gridTexel(gridCell(clip.xy / clip.w, clip.w)));
    float suns = u_lightGrid.z + (dot(u_sunColor.rgb, vec3_splat(1.0)) > 0.0 ? 1.0 : 0.0);
    return float(span & 255) + suns;
}

vec4 inspected(Material material, Surface s, vec3 reflected, vec4 now, vec4 before)
{
    int mode = viewMode();
    if (mode == VIEW_WIREFRAME)
        return u_viewMode.z > 0.5 ? vec4(0.0, 0.0, 0.0, 0.55) : vec4(mix(vec3_splat(0.6), material.baseColor, 0.6), 1.0);
    if (mode == VIEW_BASE_COLOR)
        return vec4(material.baseColor + material.emissive, 1.0);
    if (mode == VIEW_NORMALS)
        return vec4(asShown(s.normal * 0.5 + 0.5), 1.0);
    if (mode == VIEW_ROUGHNESS)
        return vec4(asShown(vec3_splat(material.roughness)), 1.0);
    if (mode == VIEW_METALLIC)
        return vec4(asShown(vec3_splat(material.metallic)), 1.0);
    if (mode == VIEW_OCCLUSION)
        return vec4(asShown(vec3_splat(s.occlusion)), 1.0);
    if (mode == VIEW_REFLECTIONS)
        return vec4(reflected, 1.0);
    if (mode == VIEW_DEPTH)
        return vec4(asShown(vec3_splat(1.0 / (1.0 + now.w * 0.08))), 1.0);
    if (mode == VIEW_MOTION)
        return vec4(asShown(vec3(abs(now.xy / now.w - before.xy / before.w) * 20.0, 0.0)), 1.0);
    if (mode == VIEW_LIGHT_COUNT)
        return vec4(asShown(heat(lightsAt(now) / MOST_LIGHTS_SHOWN) * (0.35 + 0.65 * s.NdV)), 1.0);
    vec3 tint = u_sunColor.w > 0.5 ? cascadeTint(now.w, int(u_sunColor.w)) : vec3_splat(0.5);
    return vec4(tint * (0.3 + 0.7 * s.NdV), 1.0);
}

#endif
