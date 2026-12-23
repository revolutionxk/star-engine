#ifndef STAR_MOTION_SH
#define STAR_MOTION_SH

#include "view.sh"

vec2 skyMoved(vec2 uv)
{
    vec3 way = mul(vec4(viewPlace(uv, 1.0), 0.0), u_worldToView).xyz;
    vec4 before = mul(u_viewProjBefore, vec4(way, 0.0));
    return (ndcOf(uv) - before.xy / before.w) * 0.5;
}

vec2 acrossScreen(vec2 moved)
{
#if BGFX_SHADER_LANGUAGE_GLSL
    return moved;
#else
    return vec2(moved.x, -moved.y);
#endif
}

#endif
