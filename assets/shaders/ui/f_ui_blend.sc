$input v_color0, v_texcoord0

#include <bgfx_shader.sh>
#include "ui/ui_picture.sh"

#define MULTIPLY 0
#define SCREEN 1
#define OVERLAY 2
#define DARKEN 3
#define LIGHTEN 4
#define COLOR_DODGE 5
#define COLOR_BURN 6
#define HARD_LIGHT 7
#define SOFT_LIGHT 8
#define DIFFERENCE 9
#define EXCLUSION 10
#define PLUS_LIGHTER 11
#define HUE 12
#define SATURATION 13
#define COLOR 14

SAMPLER2D(s_behind, 2);

uniform vec4 u_behindPlace;
uniform vec4 u_behindLimits;
uniform vec4 u_behindWays;

float light(vec3 color)
{
    return dot(color, vec3(0.3, 0.59, 0.11));
}

vec3 withLight(vec3 color, float wanted)
{
    vec3 lit = color + vec3_splat(wanted - light(color));
    float middle = light(lit);
    float low = min(lit.x, min(lit.y, lit.z));
    float high = max(lit.x, max(lit.y, lit.z));
    if (low < 0.0)
        lit = vec3_splat(middle) + (lit - vec3_splat(middle)) * middle / max(middle - low, 1e-5);
    if (high > 1.0)
        lit = vec3_splat(middle) + (lit - vec3_splat(middle)) * (1.0 - middle) / max(high - middle, 1e-5);
    return lit;
}

float richness(vec3 color)
{
    return max(color.x, max(color.y, color.z)) - min(color.x, min(color.y, color.z));
}

vec3 withRichness(vec3 color, float wanted)
{
    float low = min(color.x, min(color.y, color.z));
    return (color - vec3_splat(low)) * wanted / max(richness(color), 1e-5);
}

vec3 hardLight(vec3 below, vec3 above)
{
    return mix(2.0 * below * above, vec3_splat(1.0) - 2.0 * (vec3_splat(1.0) - below) * (vec3_splat(1.0) - above),
               step(vec3_splat(0.5), above));
}

vec3 softLight(vec3 below, vec3 above)
{
    vec3 curve = mix(((16.0 * below - vec3_splat(12.0)) * below + vec3_splat(4.0)) * below, sqrt(below),
                     step(vec3_splat(0.25), below));
    vec3 dark = below - (vec3_splat(1.0) - 2.0 * above) * below * (vec3_splat(1.0) - below);
    vec3 bright = below + (2.0 * above - vec3_splat(1.0)) * (curve - below);
    return mix(dark, bright, step(vec3_splat(0.5), above));
}

vec3 blended(int mode, vec3 below, vec3 above)
{
    if (mode == MULTIPLY) return below * above;
    if (mode == SCREEN) return below + above - below * above;
    if (mode == OVERLAY) return hardLight(above, below);
    if (mode == DARKEN) return min(below, above);
    if (mode == LIGHTEN) return max(below, above);
    if (mode == COLOR_DODGE) return min(below / max(vec3_splat(1.0) - above, vec3_splat(1e-5)), vec3_splat(1.0));
    if (mode == COLOR_BURN)
        return vec3_splat(1.0) - min((vec3_splat(1.0) - below) / max(above, vec3_splat(1e-5)), vec3_splat(1.0));
    if (mode == HARD_LIGHT) return hardLight(below, above);
    if (mode == SOFT_LIGHT) return softLight(below, above);
    if (mode == DIFFERENCE) return abs(below - above);
    if (mode == EXCLUSION) return below + above - 2.0 * below * above;
    if (mode == PLUS_LIGHTER) return min(below + above, vec3_splat(1.0));
    if (mode == HUE) return withLight(withRichness(above, richness(below)), light(below));
    if (mode == SATURATION) return withLight(withRichness(below, richness(above)), light(below));
    if (mode == COLOR) return withLight(above, light(below));
    return withLight(below, light(above));
}

void main()
{
    vec4 above = pictureAt(v_texcoord0, gl_FragCoord.xy) * v_color0;
    vec4 below = texture2D(s_behind, placed(v_texcoord0, u_behindPlace, u_behindLimits));
    below.w = mix(below.w, 1.0, u_behindWays.y);

    vec3 aboveColor = above.xyz / max(above.w, 1e-5);
    vec3 belowColor = saturate(below.xyz / max(below.w, 1e-5));
    vec3 result = blended(int(u_behindWays.x), belowColor, saturate(aboveColor));
    gl_FragColor = vec4(above.w * mix(aboveColor, result, below.w), above.w);
}
