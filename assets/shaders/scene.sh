#ifndef STAR_SCENE_SH
#define STAR_SCENE_SH

#define TABLE_WIDTH 1024
#define OBJECT_TEXELS 10

uniform vec4 u_eye;
uniform vec4 u_screen;
uniform mat4 u_viewProjNow;
uniform mat4 u_viewProjBefore;
uniform mat4 u_worldToView;
uniform vec4 u_lens;

SAMPLER2D(s_objects, 12);

ivec2 tableCell(int index)
{
    return ivec2(index % TABLE_WIDTH, index / TABLE_WIDTH);
}

vec4 objectTexel(float object, int part)
{
    return texelFetch(s_objects, tableCell(int(object) * OBJECT_TEXELS + part), 0);
}

vec3 placed(float object, int firstRow, vec3 position)
{
    vec4 at = vec4(position, 1.0);
    return vec3(dot(objectTexel(object, firstRow), at),
                dot(objectTexel(object, firstRow + 1), at),
                dot(objectTexel(object, firstRow + 2), at));
}

float interleavedNoise(vec2 pixel)
{
    return fract(52.9829189 * fract(dot(pixel + 5.588238 * u_eye.w, vec2(0.06711056, 0.00583715))));
}

vec2 encodeNormal(vec3 n)
{
    n /= abs(n.x) + abs(n.y) + abs(n.z);
    vec2 folded = (vec2_splat(1.0) - abs(n.yx)) * vec2(n.x >= 0.0 ? 1.0 : -1.0, n.y >= 0.0 ? 1.0 : -1.0);
    return (n.z >= 0.0 ? n.xy : folded) * 0.5 + 0.5;
}

vec3 decodeNormal(vec2 stored)
{
    vec2 f = stored * 2.0 - 1.0;
    vec3 n = vec3(f, 1.0 - abs(f.x) - abs(f.y));
    float t = max(-n.z, 0.0);
    n.x += n.x >= 0.0 ? -t : t;
    n.y += n.y >= 0.0 ? -t : t;
    return normalize(n);
}

vec2 ndcOf(vec2 uv)
{
#if BGFX_SHADER_LANGUAGE_GLSL
    return uv * 2.0 - 1.0;
#else
    return vec2(uv.x * 2.0 - 1.0, 1.0 - uv.y * 2.0);
#endif
}

vec2 uvOf(vec2 ndc)
{
#if BGFX_SHADER_LANGUAGE_GLSL
    return ndc * 0.5 + 0.5;
#else
    return vec2(ndc.x * 0.5 + 0.5, 0.5 - ndc.y * 0.5);
#endif
}

float linearDepth(float depth)
{
#if BGFX_SHADER_LANGUAGE_GLSL
    depth = depth * 2.0 - 1.0;
#endif
    return u_lens.w / (depth + u_lens.z);
}

vec3 viewPlace(vec2 uv, float away)
{
    return vec3(ndcOf(uv) * u_lens.xy * away, -away);
}

#endif
