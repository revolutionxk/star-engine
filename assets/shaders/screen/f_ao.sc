$input v_texcoord0

#include <bgfx_shader.sh>
#include <star/view.sh>

SAMPLER2D(s_depth, 0);
SAMPLER2D(s_geometry, 1);

uniform vec4 u_ao;
uniform vec4 u_aoSize;

#define PI 3.14159265
#define HALF_PI 1.57079633
#define FALLOFF 0.615

vec3 placeAt(vec2 uv)
{
    ivec2 texel = ivec2(clamp(uv, vec2_splat(0.0), vec2_splat(0.9999)) * u_screen.xy * 0.5);
    return viewPlace((vec2(texel * 2) + 0.5) * u_screen.zw, texelFetch(s_depth, texel, 0).x);
}

float raised(vec3 to, vec3 view, float lowest, float radius)
{
    float away = length(to);
    float weight = saturate((radius - away) / (radius * FALLOFF));
    return mix(lowest, dot(to, view) / max(away, 1e-5), weight);
}

void main()
{
    ivec2 texel = ivec2(gl_FragCoord.xy) * 2;
    vec2 uv = (vec2(texel) + 0.5) * u_screen.zw;
    float away = texelFetch(s_depth, ivec2(gl_FragCoord.xy), 0).x;
    if (away >= u_ao.z)
    {
        gl_FragColor = vec4_splat(1.0);
        return;
    }

    vec3 place = viewPlace(uv, away * 0.9995);
    vec3 view = normalize(-place);
    vec3 normal = mul(u_worldToView, vec4(decodeNormal(texelFetch(s_geometry, texel, 0).xy), 0.0)).xyz;

    float radius = u_ao.x;
    vec2 reach = min(vec2_splat(radius * 0.5 / away) / u_lens.xy, vec2_splat(0.16));
    vec2 smallest = u_screen.zw * 2.6;
    ivec2 tile = ivec2(gl_FragCoord.xy);
    float turn = fract((float((tile.x + tile.y) & 3) * 4.0 + float(tile.x & 3)) / 16.0 + u_eye.w * 0.61803399);
    float shift = fract(float((tile.y - tile.x) & 3) / 4.0 + 0.125 + u_eye.w * 0.75487767);

    float slices = u_aoSize.z;
    float steps = u_aoSize.w;
    float seen = 0.0;
    for (int slice = 0; slice < int(slices); ++slice)
    {
        float angle = (float(slice) + turn) * (PI / slices);
        vec2 way = vec2(cos(angle), sin(angle));
        vec3 flatWay = vec3(way, 0.0);
        vec3 tangent = flatWay - view * dot(flatWay, view);
        vec3 axis = normalize(cross(tangent, view));
        vec3 projected = normal - axis * dot(normal, axis);
        float size = max(length(projected), 1e-4);
        float cosN = saturate(dot(projected, view) / size);
        float n = (dot(tangent, projected) < 0.0 ? -1.0 : 1.0) * acos(cosN);

        float lowestAhead = cos(n + HALF_PI);
        float lowestBehind = cos(n - HALF_PI);
        float ahead = lowestAhead;
        float behind = lowestBehind;
        vec2 uvWay = uvOf(way) - uvOf(vec2_splat(0.0));
        for (int i = 0; i < int(steps); ++i)
        {
            float t = (float(i) + shift) / steps;
            vec2 offset = uvWay * 2.0 * (reach * t * t + smallest);
            ahead = max(ahead, raised(placeAt(uv + offset) - place, view, lowestAhead, radius));
            behind = max(behind, raised(placeAt(uv - offset) - place, view, lowestBehind, radius));
        }

        float h0 = -acos(clamp(behind, -1.0, 1.0));
        float h1 = acos(clamp(ahead, -1.0, 1.0));
        float sinN = sin(n);
        seen += size * 0.25 * (2.0 * cosN + 2.0 * (h0 + h1) * sinN - cos(2.0 * h0 - n) - cos(2.0 * h1 - n));
    }

    float visibility = pow(saturate(seen / slices), u_ao.y);
    float faded = saturate((away / u_ao.z - 0.7) / 0.3);
    gl_FragColor = vec4_splat(mix(1.0, visibility, u_ao.w * (1.0 - faded)));
}
