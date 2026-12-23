$input v_texcoord0

#include <bgfx_shader.sh>
#include <star/view.sh>
#include <star/decals.sh>

SAMPLER2D(s_depth, 0);
SAMPLER2D(s_geometry, 1);
SAMPLER2D(s_velocity, 2);
SAMPLER2D(s_history, 3);
SAMPLER2D(s_halfDepth, 4);

uniform vec4 u_reflections;

#define MOST_STEPS 96
#define REFINEMENTS 6
#define ROUGHEST 0.6

vec3 bouncedOff(vec3 view, vec3 normal, float roughness, vec2 random)
{
    float a = roughness * roughness;
    float cosTheta2 = (1.0 - random.x * 0.7) / (1.0 + (a * a - 1.0) * random.x * 0.7);
    float cosTheta = sqrt(cosTheta2);
    float sinTheta = sqrt(max(1.0 - cosTheta2, 0.0));
    float angle = random.y * 6.2831853;

    vec3 up = abs(normal.z) < 0.999 ? vec3(0.0, 0.0, 1.0) : vec3(1.0, 0.0, 0.0);
    vec3 across = normalize(cross(up, normal));
    vec3 facet = (across * cos(angle) + cross(normal, across) * sin(angle)) * sinTheta + normal * cosTheta;
    vec3 way = reflect(-view, facet);
    return dot(way, normal) > 0.02 ? way : reflect(-view, normal);
}

float exactAway(vec2 uv)
{
    return linearDepth(texture2DLod(s_depth, uv, 0.0).x);
}

float sceneAway(vec2 uv)
{
    return texture2DLod(s_halfDepth, uv, 0.0).x;
}

void main()
{
    gl_FragColor = vec4_splat(0.0);
    ivec2 pixel = ivec2(gl_FragCoord.xy);
    float depth = texelFetch(s_depth, pixel, 0).x;
    vec4 geometry = texelFetch(s_geometry, pixel, 0);
    if (u_decals.x > 0.5)
        geometry = covered(geometry, decalsAt(gl_FragCoord.xy * u_screen.zw));
    if (depth >= 1.0 || geometry.w < 0.5 || geometry.z >= ROUGHEST)
        return;

    float away = linearDepth(depth);
    vec3 normal = mul(u_worldToView, vec4(decodeNormal(geometry.xy), 0.0)).xyz;
    vec3 place = viewPlace(gl_FragCoord.xy * u_screen.zw, away);
    vec3 view = normalize(-place);
    vec2 random = vec2(interleavedNoise(gl_FragCoord.xy), interleavedNoise(gl_FragCoord.yx + 13.0));
    vec3 way = bouncedOff(view, normal, geometry.z, random);
    place += normal * (away * 0.0015);

    float reach = u_reflections.x;
    float nearest = 0.05;
    if (place.z + way.z * reach > -nearest)
        reach = (-nearest - place.z) / way.z;

    vec3 end = place + way * reach;
    vec2 from = uvOf(place.xy / (u_lens.xy * -place.z));
    vec2 to = uvOf(end.xy / (u_lens.xy * -end.z));
    float fromK = -1.0 / place.z;
    float toK = -1.0 / end.z;

    vec2 span = to - from;
    vec2 room = (step(vec2_splat(0.0), span) - from) / (abs(span) + 1e-6) * sign(span + 1e-9);
    float cut = saturate(min(abs(room.x), abs(room.y)));
    float pixels = length(span * cut * u_screen.xy);
    int steps = int(clamp(pixels * 0.5, 4.0, u_reflections.w * (geometry.z > 0.25 ? 0.5 : 1.0)));
    float stride = cut / float(steps);

    float before = 0.0;
    float rayBefore = -place.z;
    for (int i = 0; i < MOST_STEPS; ++i)
    {
        if (i >= steps)
            break;
        float t = (float(i) + 0.3 + 0.7 * random.x) * stride;
        float ray = 1.0 / mix(fromK, toK, t);
        float behind = ray - sceneAway(from + span * t);
        float thickness = u_reflections.y * 0.25 + abs(ray - rayBefore) * 1.5;
        if (behind > 0.0 && behind < thickness)
        {
            float low = before;
            float high = t;
            for (int j = 0; j < REFINEMENTS; ++j)
            {
                float middle = (low + high) * 0.5;
                if (1.0 / mix(fromK, toK, middle) > exactAway(from + span * middle))
                    high = middle;
                else
                    low = middle;
            }

            vec2 hit = from + span * high;
            if (texture2DLod(s_depth, hit, 0.0).x >= 1.0)
                return;
            vec3 hitNormal = mul(u_worldToView, vec4(decodeNormal(texture2DLod(s_geometry, hit, 0.0).xy), 0.0)).xyz;
            if (dot(hitNormal, way) > 0.1)
                return;
            vec2 moved = texture2DLod(s_velocity, hit, 0.0).xy;
            vec2 old = uvOf(ndcOf(hit) - moved * 2.0);
            vec2 edge = smoothstep(vec2_splat(0.0), vec2_splat(0.08), old) *
                        smoothstep(vec2_splat(0.0), vec2_splat(0.08), 1.0 - old);
            float travelled = high * reach * toK / max(mix(fromK, toK, high), 1e-5);
            float sure = edge.x * edge.y * (1.0 - smoothstep(0.7, 1.0, travelled / u_reflections.x)) *
                         (1.0 - smoothstep(ROUGHEST * 0.6, ROUGHEST, geometry.z)) * u_reflections.z;
            vec3 color = texture2DLod(s_history, old, 0.0).rgb;
            gl_FragColor = vec4(min(color, vec3_splat(400.0)), saturate(sure));
            return;
        }
        before = t;
        rayBefore = ray;
    }
}
