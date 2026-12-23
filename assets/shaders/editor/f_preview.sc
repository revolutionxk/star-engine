$input v_color0, v_texcoord0

#include <bgfx_shader.sh>

#define ENCODED 0
#define LINEAR 1
#define BRIGHT 2
#define SEEN_DEPTH 3
#define LIGHT_DEPTH 4

SAMPLER2D(s_src, 0);

uniform vec4 u_previewLook;

vec3 toDisplay(vec3 color)
{
    vec3 high = 1.055 * pow(max(color, vec3_splat(0.0)), vec3_splat(1.0 / 2.4)) - 0.055;
    return mix(color * 12.92, high, step(vec3_splat(0.0031308), color));
}

void main()
{
    vec4 texel = texture2D(s_src, v_texcoord0);
    int channel = int(u_previewLook.x);
    int encoding = int(u_previewLook.y);

    vec3 color = texel.rgb;
    if (u_previewLook.z > 0.5)
    {
        vec2 slope = texel.xy * 2.0 - 1.0;
        color = vec3(texel.xy, sqrt(saturate(1.0 - dot(slope, slope))) * 0.5 + 0.5);
    }
    if (channel == 1) color = vec3_splat(texel.x);
    if (channel == 2) color = vec3_splat(texel.y);
    if (channel == 3) color = vec3_splat(texel.z);
    if (channel == 4) color = vec3_splat(texel.w);

    if (encoding == BRIGHT)
        color = color / (1.0 + max(color.r, max(color.g, color.b)));
    if (encoding == LINEAR || encoding == BRIGHT)
        color = toDisplay(color);
    if (encoding == SEEN_DEPTH)
        color = vec3_splat(1.0 - pow(saturate(texel.x), 96.0));
    if (encoding == LIGHT_DEPTH)
        color = vec3_splat(1.0 - texel.x);
    gl_FragColor = vec4(saturate(color), 1.0);
}
