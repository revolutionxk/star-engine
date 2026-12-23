$input v_texcoord0

#include <bgfx_shader.sh>
#include <star/motion.sh>

SAMPLER2D(s_color, 0);
SAMPLER2D(s_velocity, 1);
SAMPLER2D(s_depth, 2);
SAMPLER2D(s_tiles, 3);

uniform vec4 u_motion;
uniform vec4 u_motionTiles;

#define MOST_TAPS 32

float awayAt(float depth)
{
    return depth >= 1.0 ? 1e5 : linearDepth(depth);
}

float speedAt(vec2 uv, float depth)
{
    vec2 moved = depth < 1.0 ? texture2DLod(s_velocity, uv, 0.0).xy : skyMoved(uv);
    return min(length(moved * u_screen.xy) * u_motion.x, u_motion.y);
}

float inFront(float a, float b)
{
    return saturate(1.0 - (a - b) / (0.05 * min(a, b) + 0.02));
}

float within(float pixels, float speed)
{
    return saturate(1.0 - pixels / max(speed, 1e-3));
}

void main()
{
    vec2 uv = gl_FragCoord.xy * u_screen.zw;
    vec3 center = texture2DLod(s_color, uv, 0.0).rgb;
    float noise = steadyNoise(gl_FragCoord.xy);
    vec2 tile = (vec2(noise, steadyNoise(gl_FragCoord.yx + 31.0)) - 0.5) * 0.5;
    vec2 way = texture2DLod(s_tiles, uv + tile * u_motionTiles.xy, 0.0).xy;
    float pixels = length(way * u_screen.xy);
    if (pixels < 0.5)
    {
        gl_FragColor = vec4(center, 1.0);
        return;
    }

    float depth = texture2DLod(s_depth, uv, 0.0).x;
    float away = awayAt(depth);
    float speed = speedAt(uv, depth);
    int taps = int(u_motion.z);
    float total = float(taps) / (max(speed, 0.5) * 40.0);
    vec3 sum = center * total;
    for (int i = 0; i < MOST_TAPS; ++i)
    {
        if (i >= taps)
            break;
        float t = (float(i) + noise) / float(taps) - 0.5;
        vec2 place = uv + way * t;
        float otherDepth = texture2DLod(s_depth, place, 0.0).x;
        float otherAway = awayAt(otherDepth);
        float otherSpeed = speedAt(place, otherDepth);
        float along = abs(t) * pixels;
        float weight = inFront(otherAway, away) * within(along, otherSpeed * 0.5) +
                       inFront(away, otherAway) * within(along, speed * 0.5) +
                       2.0 * step(along, min(speed, otherSpeed) * 0.5);
        sum += texture2DLod(s_color, place, 0.0).rgb * weight;
        total += weight;
    }
    gl_FragColor = vec4(sum / total, 1.0);
}
