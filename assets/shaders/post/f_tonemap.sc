$input v_texcoord0

#include <bgfx_shader.sh>

SAMPLER2D(s_hdr, 0);
SAMPLER2D(s_bloom, 1);
SAMPLER2D(s_exposure, 2);
SAMPLER2D(s_table, 3);
SAMPLER2D(s_zoneTable, 4);

uniform vec4 u_postParams;
uniform vec4 u_tonemapParams;
uniform vec4 u_colorParams[2];
uniform vec4 u_tableParams;

#define MIDDLE_GRAY 0.18
#define TABLE(_sampler, _color, _steps) mix(texture2DLod(_sampler, tablePlace(_color, floor(_color.b * (_steps - 1.0)), _steps), 0.0).rgb, \
    texture2DLod(_sampler, tablePlace(_color, min(floor(_color.b * (_steps - 1.0)) + 1.0, _steps - 1.0), _steps), 0.0).rgb, \
    fract(_color.b * (_steps - 1.0)))

float sanitizeScalar(float x, float maxValue)
{
    if (x != x)
        return 0.0;
    return clamp(x, 0.0, maxValue);
}

vec3 sanitizeColor(vec3 c, float maxValue)
{
    return vec3(sanitizeScalar(c.x, maxValue), sanitizeScalar(c.y, maxValue), sanitizeScalar(c.z, maxValue));
}

float interleavedNoise(vec2 pixel)
{
    return fract(52.9829189 * fract(dot(pixel, vec2(0.06711056, 0.00583715))));
}

float luminance(vec3 c)
{
    return dot(c, vec3(0.2126, 0.7152, 0.0722));
}

vec3 tonemapAces(vec3 x)
{
    x /= 0.6;
    vec3 c = vec3(
        dot(x, vec3(0.59719, 0.35458, 0.04823)),
        dot(x, vec3(0.07600, 0.90834, 0.01566)),
        dot(x, vec3(0.02840, 0.13383, 0.83777)));

    c = (c * (c + 0.0245786) - 0.000090537) / (c * (0.983729 * c + 0.4329510) + 0.238081);

    return saturate(vec3(
        dot(c, vec3( 1.60475, -0.53108, -0.07367)),
        dot(c, vec3(-0.10208,  1.10813, -0.00605)),
        dot(c, vec3(-0.00327, -0.07276,  1.07602))));
}

vec3 tonemapReinhard(vec3 x)
{
    float luma = luminance(x);
    if (luma <= 0.000001)
        return vec3_splat(0.0);
    float mapped = luma / (1.0 + luma);
    return sanitizeColor(x * (mapped / luma), 1.0);
}

vec3 agxDefaultContrast(vec3 x)
{
    vec3 x2 = x * x;
    vec3 x4 = x2 * x2;
    return 15.5 * x4 * x2
         - 40.14 * x4 * x
         + 31.96 * x4
         - 6.868 * x2 * x
         + 0.4298 * x2
         + 0.1191 * x
         - 0.00232;
}

vec3 tonemapAgx(vec3 x)
{
    const float minEv = -12.47393;
    const float maxEv = 4.026069;

    vec3 inset = vec3(
        dot(x, vec3(0.842479062253094,  0.0784335999999992, 0.0792237451477643)),
        dot(x, vec3(0.0423282422610123, 0.878468636469772,  0.0791661274605434)),
        dot(x, vec3(0.0423756549057051, 0.0784336,          0.879142973793104)));

    inset = max(inset, vec3_splat(1e-10));
    inset = log2(inset);
    inset = (inset - minEv) / (maxEv - minEv);
    inset = saturate(inset);

    vec3 mapped = agxDefaultContrast(inset);

    vec3 outset = vec3(
        dot(mapped, vec3( 1.19687900512017,  -0.0980208811401368, -0.0990297440797205)),
        dot(mapped, vec3(-0.0528968517574562, 1.15190312990417,   -0.0989611768448433)),
        dot(mapped, vec3(-0.0529716355144438,-0.0980434501171241,  1.15107367264116)));

    return sanitizeColor(saturate(outset), 1.0);
}

float gt7Scalar(float v)
{
    const float maxDisplay = 1.0;
    const float contrast = 1.0;
    const float toeStart = 0.22;
    const float midLength = 0.4;
    const float blackTightness = 1.33;

    float l0 = (maxDisplay - toeStart) * midLength / contrast;
    float s0 = toeStart + l0;
    float s1 = toeStart + contrast * l0;
    float c2 = contrast * maxDisplay / max(maxDisplay - s1, 1e-4);

    float toe = toeStart * pow(max(v / toeStart, 1e-6), blackTightness);
    float mid = toeStart + contrast * (v - toeStart);
    float shoulder = maxDisplay - (maxDisplay - s1) * exp(-c2 * (v - s0) / maxDisplay);

    if (v < toeStart) return toe;
    if (v < s0) return mid;
    return shoulder;
}

vec3 tonemapGt7(vec3 x)
{
    return sanitizeColor(saturate(vec3(gt7Scalar(x.x), gt7Scalar(x.y), gt7Scalar(x.z))), 1.0);
}

vec3 applyTonemap(vec3 x, int mode)
{
    if (mode == 1) return tonemapAgx(x);
    if (mode == 2) return tonemapReinhard(x);
    if (mode == 3) return tonemapGt7(x);
    if (mode == 4) return sanitizeColor(saturate(x), 1.0);
    return tonemapAces(x);
}

vec3 toDisplay(vec3 c)
{
    vec3 high = 1.055 * pow(max(c, vec3_splat(0.0)), vec3_splat(1.0 / 2.4)) - 0.055;
    return mix(c * 12.92, high, step(vec3_splat(0.0031308), c));
}

vec3 squeezed(vec2 uv)
{
    vec3 c = max(texture2DLod(s_hdr, uv, 0.0).rgb, vec3_splat(0.0));
    return c / (1.0 + max(c.r, max(c.g, c.b)));
}

vec3 sharpened(vec2 uv)
{
    if (u_postParams.w <= 0.0)
        return texture2DLod(s_hdr, uv, 0.0).rgb;

    vec2 texel = u_tonemapParams.zw;
    vec3 center = squeezed(uv);
    vec3 north = squeezed(uv + vec2(0.0, texel.y));
    vec3 south = squeezed(uv - vec2(0.0, texel.y));
    vec3 east = squeezed(uv + vec2(texel.x, 0.0));
    vec3 west = squeezed(uv - vec2(texel.x, 0.0));
    vec3 lowest = min(center, min(min(north, south), min(east, west)));
    vec3 highest = max(center, max(max(north, south), max(east, west)));
    vec3 crisp = center + (center * 4.0 - north - south - east - west) * u_postParams.w;
    vec3 c = clamp(crisp, lowest, highest);
    return c / max(1.0 - max(c.r, max(c.g, c.b)), 1e-3);
}

vec2 tablePlace(vec3 color, float slice, float steps)
{
    vec2 inside = (color.rg * (steps - 1.0) + 0.5) / steps;
    return vec2((inside.x + slice) / steps, inside.y);
}

vec3 graded(vec3 color, vec2 place)
{
    color *= u_colorParams[0].rgb;
    if (u_colorParams[1].x != 1.0)
        color = MIDDLE_GRAY * pow(max(color / MIDDLE_GRAY, vec3_splat(1e-5)), vec3_splat(u_colorParams[1].x));
    vec2 out_ = (place - 0.5) * vec2(u_colorParams[1].z, 1.0);
    float corner = dot(out_, out_) / (0.25 + 0.25 * u_colorParams[1].z * u_colorParams[1].z);
    color *= mix(1.0, saturate(1.0 - corner * 0.95), u_colorParams[0].w);
    return max(mix(vec3_splat(luminance(color)), color, u_colorParams[1].y), vec3_splat(0.0));
}

void main()
{
    vec3 hdr = sharpened(v_texcoord0);

    vec3 bloom = texture2D(s_bloom, v_texcoord0).rgb;
    hdr += bloom * u_postParams.z;

    float exposure = u_postParams.y;
    if (u_tonemapParams.y > 0.5)
        exposure *= texture2D(s_exposure, vec2(0.5, 0.5)).g;

    hdr = sanitizeColor(hdr * exposure, 4096.0);

    vec3 color = applyTonemap(graded(hdr, v_texcoord0), int(u_tonemapParams.x));
    color = saturate(toDisplay(color));
    if (u_tableParams.x > 0.0)
        color = mix(color, TABLE(s_table, color, u_tableParams.y), u_tableParams.x);
    if (u_tableParams.z > 0.0)
        color = mix(color, TABLE(s_zoneTable, color, u_tableParams.w), u_tableParams.z);
    color += (interleavedNoise(gl_FragCoord.xy) - 0.5) / 255.0;
    gl_FragColor = vec4(color, 1.0);
}
