$input v_object

#include <bgfx_shader.sh>
#include <star/view.sh>
#include <star/objects.sh>

SAMPLER2D(s_albedo, 0);
SAMPLER2D(s_normal, 1);
SAMPLER2D(s_metalRough, 2);
SAMPLER2D(s_sceneDepth, 5);
SAMPLER2D(s_sceneNormal, 6);

#define DECAL_TEXELS 7
#define DEPTH_FADE 0.4

vec3 wayThrough(vec2 screen)
{
    return mul(vec4(viewPlace(screen, 1.0), 0.0), u_worldToView).xyz;
}

vec3 stepOnPlane(vec3 offset, vec3 normal, float height, vec2 screen)
{
    vec3 way = wayThrough(screen);
    return way * (height / min(dot(normal, way), -0.02)) - offset;
}

void main()
{
    int first = int(v_object.x) * DECAL_TEXELS;
    vec2 screen = gl_FragCoord.xy * u_screen.zw;
    vec3 offset = wayThrough(screen) * linearDepth(texture2DLod(s_sceneDepth, screen, 0.0).x);
    vec4 place = vec4(u_eye.xyz + offset, 1.0);
    vec4 rowX = tableTexel(first);
    vec4 rowY = tableTexel(first + 1);
    vec4 rowZ = tableTexel(first + 2);
    vec3 at = vec3(dot(rowX, place), dot(rowY, place), dot(rowZ, place));
    if (max(max(abs(at.x), abs(at.y)), abs(at.z)) > 0.5)
        discard;

    vec3 normal = decodeNormal(texture2DLod(s_sceneNormal, screen, 0.0).xy);
    vec3 back = normalize(rowZ.xyz);
    vec4 limits = tableTexel(first + 6);
    float cover = smoothstep(limits.x, limits.y, dot(normal, back)) * (1.0 - smoothstep(DEPTH_FADE, 0.5, abs(at.z)));

    float height = min(dot(normal, offset), -1e-3);
    float finer = exp2(u_detail.x);
    vec3 right = stepOnPlane(offset, normal, height, screen + vec2(u_screen.z, 0.0)) * finer;
    vec3 down = stepOnPlane(offset, normal, height, screen + vec2(0.0, u_screen.w)) * finer;
    vec2 uv = vec2(at.x + 0.5, 0.5 - at.y);
    vec2 acrossRight = vec2(dot(rowX.xyz, right), -dot(rowY.xyz, right));
    vec2 acrossDown = vec2(dot(rowX.xyz, down), -dot(rowY.xyz, down));

    vec4 base = tableTexel(first + 3) * texture2DGrad(s_albedo, uv, acrossRight, acrossDown);
    float alpha = base.a * cover * v_object.y;
    if (alpha < 0.004)
        discard;

    vec4 factors = tableTexel(first + 4);
    vec4 shares = tableTexel(first + 5);
    vec3 metalRough = texture2DGrad(s_metalRough, uv, acrossRight, acrossDown).xyz;
    vec3 relief = normal;
    if (factors.z > 0.0)
    {
        vec2 bump = texture2DGrad(s_normal, uv, acrossRight, acrossDown).xy * 2.0 - 1.0;
        float up = sqrt(saturate(1.0 - dot(bump, bump)));
        relief = normalize(normalize(rowX.xyz) * (bump.x * factors.z) + normalize(rowY.xyz) * (bump.y * factors.z) + back * max(up, 1e-3));
    }

    gl_FragData[0] = vec4(sqrt(base.rgb), alpha * shares.x);
    gl_FragData[1] = vec4(factors.y * metalRough.g, factors.x * metalRough.b, factors.w, alpha * shares.z);
    gl_FragData[2] = vec4(relief * 0.5 + 0.5, alpha * shares.y);
}
