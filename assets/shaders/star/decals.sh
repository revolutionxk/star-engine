#ifndef STAR_DECALS_SH
#define STAR_DECALS_SH

#define MOST_GLOW 64.0

SAMPLER2DARRAY(s_decals, 15);

uniform vec4 u_decals;

struct Decals
{
    vec4 color;
    vec4 finish;
    vec4 relief;
};

Decals decalsAt(vec2 uv)
{
    Decals decals;
    decals.color = texture2DArrayLod(s_decals, vec3(uv, 0.0), 0.0);
    decals.finish = texture2DArrayLod(s_decals, vec3(uv, 1.0), 0.0);
    decals.relief = vec4(0.0, 0.0, 0.0, 1.0);
    if (u_decals.x > 2.5)
        decals.relief = texture2DArrayLod(s_decals, vec3(uv, 2.0), 0.0);
    return decals;
}

vec3 turnedBy(Decals decals, vec3 normal)
{
    return normalize(normal * decals.relief.a + decals.relief.rgb * 2.0 - (1.0 - decals.relief.a));
}

vec3 glowOf(Decals decals)
{
    vec3 color = decals.color.rgb / max(1.0 - decals.color.a, 1e-3);
    return color * color * (MOST_GLOW * decals.finish.b * decals.finish.b);
}

vec4 covered(vec4 geometry, Decals decals)
{
    float roughness = geometry.z * decals.finish.a + decals.finish.r;
    float reflects = roughness < 0.3 || decals.finish.g > 0.5 ? 1.0 : geometry.w;
    return vec4(encodeNormal(turnedBy(decals, decodeNormal(geometry.xy))), roughness, reflects);
}

#endif
