$input v_color0, v_texcoord0

#include <bgfx_shader.sh>

SAMPLER2D(s_src, 0);
SAMPLER2D(s_mask, 1);

uniform vec4 u_picturePlace;
uniform vec4 u_pictureLimits;
uniform vec4 u_maskPlace;
uniform vec4 u_maskLimits;
uniform vec4 u_look[4];
uniform vec4 u_lookWays;

vec2 placed(vec2 pixel, vec4 place, vec4 limits)
{
    return clamp(pixel * place.xy + place.zw, limits.xy, limits.zw);
}

float grain(vec2 pixel)
{
    return fract(52.9829189 * fract(dot(pixel, vec2(0.06711056, 0.00583715)))) - 0.5;
}

void main()
{
    vec4 seen = texture2D(s_src, placed(v_texcoord0, u_picturePlace, u_pictureLimits));
    seen.w = mix(seen.w, 1.0, u_lookWays.x);

    vec4 color = vec4(dot(u_look[0], seen), dot(u_look[1], seen), dot(u_look[2], seen), dot(u_look[3], seen));
    color.w = saturate(color.w);
    color.xyz = clamp(color.xyz + vec3_splat(grain(gl_FragCoord.xy) * u_lookWays.z), vec3_splat(0.0), color.www);
    if (u_lookWays.y > 0.5)
        color *= texture2D(s_mask, placed(v_texcoord0, u_maskPlace, u_maskLimits)).w;
    gl_FragColor = color * v_color0;
}
