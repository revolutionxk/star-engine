$input v_texcoord0

#include <bgfx_shader.sh>
#include <star/motion.sh>

SAMPLER2D(s_current, 0);
SAMPLER2D(s_history, 1);
SAMPLER2D(s_depth, 2);
SAMPLER2D(s_velocity, 3);

uniform vec4 u_taa;
uniform vec4 u_taaShift;

vec3 toYCoCg(vec3 c)
{
    return vec3(dot(c, vec3(0.25, 0.5, 0.25)), dot(c, vec3(0.5, 0.0, -0.5)), dot(c, vec3(-0.25, 0.5, -0.25)));
}

vec3 fromYCoCg(vec3 c)
{
    float base = c.x - c.z;
    return vec3(base + c.y, c.x + c.z, base - c.y);
}

vec3 compressed(vec3 c)
{
    return toYCoCg(c / (1.0 + max(c.r, max(c.g, c.b))));
}

vec3 expanded(vec3 stored)
{
    vec3 c = max(fromYCoCg(stored), vec3_splat(0.0));
    return c / max(1.0 - max(c.r, max(c.g, c.b)), 1e-3);
}

vec3 sharpHistory(vec2 uv)
{
    vec2 place = uv * u_screen.xy;
    vec2 center = floor(place - 0.5) + 0.5;
    vec2 f = place - center;
    vec2 w0 = f * (-0.5 + f * (1.0 - 0.5 * f));
    vec2 w1 = 1.0 + f * f * (-2.5 + 1.5 * f);
    vec2 w2 = f * (0.5 + f * (2.0 - 1.5 * f));
    vec2 w3 = f * f * (-0.5 + 0.5 * f);
    vec2 middle = w1 + w2;

    vec2 before = (center - 1.0) * u_screen.zw;
    vec2 between = (center + w2 / middle) * u_screen.zw;
    vec2 after = (center + 2.0) * u_screen.zw;

    vec4 sum = vec4(texture2DLod(s_history, vec2(between.x, before.y), 0.0).rgb, 1.0) * (middle.x * w0.y);
    sum += vec4(texture2DLod(s_history, vec2(before.x, between.y), 0.0).rgb, 1.0) * (w0.x * middle.y);
    sum += vec4(texture2DLod(s_history, between, 0.0).rgb, 1.0) * (middle.x * middle.y);
    sum += vec4(texture2DLod(s_history, vec2(after.x, between.y), 0.0).rgb, 1.0) * (w3.x * middle.y);
    sum += vec4(texture2DLod(s_history, vec2(between.x, after.y), 0.0).rgb, 1.0) * (middle.x * w3.y);
    return max(sum.rgb / sum.a, vec3_splat(0.0));
}

vec3 clippedTowards(vec3 center, vec3 reach, vec3 value)
{
    vec3 away = value - center;
    vec3 units = abs(away / max(reach, vec3_splat(1e-5)));
    float most = max(units.x, max(units.y, units.z));
    return most > 1.0 ? center + away / most : value;
}

vec2 movedSince(vec2 uv, float depth, ivec2 texel)
{
    if (depth < 1.0)
        return texelFetch(s_velocity, texel, 0).xy;
    return skyMoved(uv);
}

void main()
{
    vec2 uv = gl_FragCoord.xy * u_screen.zw;
    vec2 place = uvOf(ndcOf(uv) - u_taaShift.xy) * u_taa.zw;
    ivec2 last = ivec2(u_taa.zw) - ivec2(1, 1);
    ivec2 pixel = clamp(ivec2(place), ivec2(0, 0), last);
    bool isRebuilding = u_taaShift.z < 1.0;

    vec3 current = vec3_splat(0.0);
    float weights = 0.0;
    float closeness = 0.0;
    vec3 mean = vec3_splat(0.0);
    vec3 squares = vec3_splat(0.0);
    vec3 lowest = vec3_splat(1e9);
    vec3 highest = vec3_splat(-1e9);
    float nearest = 2.0;
    ivec2 nearestTexel = pixel;
    for (int y = -1; y <= 1; ++y)
        for (int x = -1; x <= 1; ++x)
        {
            ivec2 texel = clamp(pixel + ivec2(x, y), ivec2(0, 0), last);
            vec3 taken = compressed(texelFetch(s_current, texel, 0).rgb);
            vec2 away = (vec2(texel) + 0.5 - place) / u_taaShift.z;
            float weight = isRebuilding ? exp(-2.29 * dot(away, away)) : float(x == 0 && y == 0);
            current += taken * weight;
            weights += weight;
            closeness = max(closeness, weight);
            mean += taken;
            squares += taken * taken;
            lowest = min(lowest, taken);
            highest = max(highest, taken);
            float depth = texelFetch(s_depth, texel, 0).x;
            if (depth < nearest)
            {
                nearest = depth;
                nearestTexel = texel;
            }
        }

    current /= max(weights, 1e-4);

    vec2 moved = movedSince(uv, nearest, nearestTexel);
    vec2 old = uvOf(ndcOf(uv) - moved * 2.0);
    bool isSeen = u_taa.y > 0.5 && old.x > 0.0 && old.x < 1.0 && old.y > 0.0 && old.y < 1.0;
    if (!isSeen)
    {
        gl_FragColor = vec4(expanded(current), 0.0);
        return;
    }

    float speed = length(moved * u_screen.xy);
    float still = 1.0 - saturate(speed * 2.0);
    mean /= 9.0;
    vec3 spread = sqrt(max(squares / 9.0 - mean * mean, vec3_splat(0.0))) * 1.25;
    vec3 low = mix(max(mean - spread, lowest), lowest, still);
    vec3 high = mix(min(mean + spread, highest), highest, still);
    vec3 seen = compressed(sharpHistory(old));
    vec3 allowed = clippedTowards((low + high) * 0.5, (high - low) * 0.5 + 1e-4, seen);
    float calm = texelFetch(s_history, ivec2(old * u_screen.xy), 0).a * still;
    vec3 history = mix(allowed, seen, calm * 0.85);

    float reference = mix(current.x, allowed.x, still);
    float unlike = abs(mix(history.x, seen.x, still) - reference) / max(max(reference, seen.x), 0.1) * (1.0 - calm * 0.75);
    float steady = pow(1.0 - saturate(unlike), 2.0);
    float keep = mix(u_taa.x - 0.06, min(u_taa.x + 0.05 + 0.02 * still, 0.97), steady) - saturate(speed * 0.05) * 0.08;
    keep = 1.0 - (1.0 - max(keep, 0.0)) * max(closeness, 0.1);
    gl_FragColor = vec4(expanded(mix(current, history, keep)), min(calm + 0.1, 1.0) * still);
}
