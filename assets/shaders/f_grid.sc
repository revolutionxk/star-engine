$input v_texcoord0

#include <bgfx_shader.sh>
#include "shaderlib.sh"
#include "debug.sh"

uniform mat4 u_gridViewProj;
uniform mat4 u_gridInvViewProj;
uniform vec4 u_gridEye;
uniform vec4 u_gridStyle;
uniform vec4 u_gridColor;

vec3 worldAt(vec2 ndc, float depth)
{
    vec4 place = mul(u_gridInvViewProj, vec4(ndc, toClipSpaceDepth(depth), 1.0));
    return place.xyz / place.w;
}

float lineAt(vec2 at, vec2 width)
{
    vec2 away = abs(fract(at - 0.5) - 0.5) / width;
    float shown = 1.0 - min(min(away.x, away.y), 1.0);
    return shown * (1.0 - smoothstep(0.2, 0.7, max(width.x, width.y)));
}

float axisAt(float away, float width)
{
    return 1.0 - min(abs(away) / (width * 1.5), 1.0);
}

void main()
{
    vec2 ndc = v_texcoord0 * 2.0 - 1.0;
    vec3 near = worldAt(ndc, 0.1);
    vec3 way = normalize(worldAt(ndc, 0.9) - near);
    float travel = -u_gridEye.y / way.y;
    if (abs(way.y) < 1e-5 || travel <= 0.0)
        discard;

    vec3 place = u_gridEye.xyz + way * travel;
    vec2 cells = place.xz / u_gridStyle.x;
    vec2 width = max(fwidth(cells), vec2_splat(1e-5));
    float major = u_gridStyle.y;
    float shown = max(lineAt(cells, width) * 0.4, lineAt(cells / major, width / major));

    vec3 color = u_gridColor.rgb;
    float axisX = axisAt(cells.y, width.y);
    float axisZ = axisAt(cells.x, width.x);
    color = mix(color, vec3(0.90, 0.32, 0.25), axisX);
    color = mix(color, vec3(0.28, 0.48, 1.0), axisZ);
    shown = max(shown, max(axisX, axisZ));

    float reach = u_gridStyle.z;
    float faded = 1.0 - smoothstep(reach * 0.25, reach, length(place.xz - u_gridEye.xz));
    faded *= smoothstep(0.0, 0.08, abs(way.y));
    float alpha = shown * faded * u_gridColor.a;
    if (alpha < 0.004)
        discard;

    vec4 clip = mul(u_gridViewProj, vec4(place, 1.0));
    float depth = clip.z / clip.w;
#if BGFX_SHADER_LANGUAGE_GLSL
    depth = depth * 0.5 + 0.5;
#endif
    gl_FragDepth = depth - 0.00001;
    gl_FragColor = vec4(beforeExposure(color), alpha);
}
