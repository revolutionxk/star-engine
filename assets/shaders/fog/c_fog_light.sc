#include <bgfx_compute.sh>
#include <star/lighting.sh>
#include <star/fog.sh>

SAMPLER3D(s_fogBefore, 0);
IMAGE3D_WO(i_fogLit, rgba16f, 1);

uniform vec4 u_fogAir;
uniform vec4 u_fogColor;
uniform vec4 u_fogNoise;

#define PI 3.14159265
#define BRIGHTEST 4096.0

float phase(float cosine, float g)
{
    float g2 = g * g;
    float under = 1.0 + g2 - 2.0 * g * cosine;
    return (1.0 - g2) / (4.0 * under * sqrt(max(under, 1e-4)));
}

float sunReaching(vec3 position, float viewDepth)
{
    int count = int(u_sunColor.w);
    if (count <= 0 || viewDepth >= u_cascadeSpans[count - 1].x)
        return 1.0;
    int cascade = cascadeAt(viewDepth, count, 0.0);
    vec3 place = mul(u_cascades[cascade], vec4(position + u_sunDirection.xyz * u_cascadeSpans[cascade].y, 1.0)).xyz;
    vec4 tile = u_cascadeTiles[cascade];
    return shadow2D(s_shadows, vec3(clamp(place.xy, tile.xy, tile.zw), place.z));
}

vec3 lampReaching(vec3 position, vec3 way, int index)
{
    vec4 place = lightTexel(index);
    vec4 color = lightTexel(index + 1);
    vec4 aim = lightTexel(index + 2);
    vec4 shape = lightTexel(index + 3);
    if (color.w < 0.5)
        return color.rgb * phase(dot(way, -aim.xyz), u_fogAir.w);

    vec3 toLight = place.xyz - position;
    float away2 = max(dot(toLight, toLight), 0.01);
    float window = saturate(1.0 - square(away2 * place.w));
    float reach = window * window / away2;
    vec3 L = toLight / sqrt(away2);
    if (color.w > SPOT_LIGHT)
        reach *= beamOf(dot(-L, aim.xyz), shape, color.w);
    if (reach <= 0.0)
        return vec3_splat(0.0);
    if (aim.w >= 0.0)
    {
        int face = int(aim.w) + (color.w > SPOT_LIGHT ? 0 : faceTowards(-L) * 5);
        vec4 at = vec4(position, 1.0);
        vec4 tile = lightTexel(face + 4);
        float w = dot(lightTexel(face + 3), at);
        vec3 seen = vec3(dot(lightTexel(face), at), dot(lightTexel(face + 1), at), dot(lightTexel(face + 2), at)) / w;
        reach *= shadow2D(s_shadows, vec3(clamp(seen.xy, tile.xy, tile.zw), seen.z));
    }
    return color.rgb * (reach * phase(dot(way, L), u_fogAir.w));
}

NUM_THREADS(8, 8, 4)
void main()
{
    ivec3 cell = ivec3(gl_GlobalInvocationID);
    vec3 size = u_fogSize.xyz;
    vec3 at = (vec3(cell) + u_fogNoise.xyz) / size;
    vec2 ndc = at.xy * 2.0 - 1.0;
    float viewDepth = fogDistance(at.z);

    vec3 local = vec3(ndc * u_lens.xy * viewDepth, -viewDepth);
    vec3 offset = mul(vec4(local, 0.0), u_worldToView).xyz;
    vec3 position = u_eye.xyz + offset;
    vec3 way = normalize(offset);

    float density = u_fogAir.x * exp(-max(position.y - u_fogAir.y, 0.0) * u_fogAir.z);
    vec3 light = u_sunColor.rgb * (phase(dot(way, u_sunDirection.xyz), u_fogAir.w) * sunReaching(position, viewDepth) * underClouds(position));

    int directional = int(u_lightGrid.z);
    for (int i = 0; i < directional; ++i)
        light += lampReaching(position, way, i * LIGHT_TEXELS);
    int span = int(gridTexel(gridCell(ndc, viewDepth)));
    int first = GRID_CELLS + (span >> 8);
    int count = span & 255;
    for (int j = 0; j < count; ++j)
        light += lampReaching(position, way, int(gridTexel(first + j)) * LIGHT_TEXELS);

    vec3 up = vec3(0.001, 1.0, 0.0);
    vec3 down = vec3(0.001, -1.0, 0.0);
    vec3 around = (irradianceFrom(up) + irradianceFrom(down)) * 0.5;
    Indirect indirect = indirectAt(position, up, -way, down);
    around = mix(around, (indirect.along + indirect.mirrored) * 0.5, indirect.cover);
    light += around * u_fogNoise.w;
    light = min(max(light, vec3_splat(0.0)), vec3_splat(BRIGHTEST));
    vec4 lit = vec4(light * u_fogColor.rgb * density, density);

    vec3 middle = (vec3(cell) + 0.5) / size;
    float middleDepth = fogDistance(middle.z);
    vec3 middleLocal = vec3((middle.xy * 2.0 - 1.0) * u_lens.xy * middleDepth, -middleDepth);
    vec4 before = mul(u_viewProjBefore, vec4(u_eye.xyz + mul(vec4(middleLocal, 0.0), u_worldToView).xyz, 1.0));
    vec3 old = vec3(before.xy / before.w * 0.5 + 0.5, fogSlice(before.w));
    bool isSeen = before.w > 0.0 && old.x > 0.0 && old.x < 1.0 && old.y > 0.0 && old.y < 1.0 && old.z < 1.0;
    if (isSeen && u_fogColor.w > 0.0)
        lit = mix(lit, texture3DLod(s_fogBefore, old, 0.0), u_fogColor.w);

    imageStore(i_fogLit, cell, lit);
}
