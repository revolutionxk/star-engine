#ifndef STAR_CLOUDS_SH
#define STAR_CLOUDS_SH

#include <star/view.sh>

#define PLANET 6360000.0
#define FURTHEST_CLOUD 70000.0
#define LONGEST_WAY 14000.0
#define FADE_METERS 34000.0
#define CLOUD_PI 3.14159265

SAMPLER2D(s_weather, 3);
SAMPLER3D(s_cloudNoise, 4);

uniform vec4 u_cloudShape;
uniform vec4 u_cloudScale;
uniform vec4 u_cloudDrift;
uniform vec4 u_cloudColor;
uniform vec4 u_cloudSun;
uniform vec4 u_cloudSunColor;

float cloudAt(vec3 position, vec3 eye, bool isFine)
{
    vec2 away = position.xz - eye.xz;
    float height = (position.y + dot(away, away) / (2.0 * PLANET) - u_cloudShape.z) / u_cloudShape.w;
    if (height <= 0.0 || height >= 1.0)
        return 0.0;
    vec2 drifted = position.xz - u_cloudDrift.xy;
    vec2 weather = texture2DLod(s_weather, drifted * u_cloudScale.x, 0.0).xy;
    float cover = saturate((weather.x - (1.0 - u_cloudShape.x)) * 3.0);
    if (cover <= 0.0)
        return 0.0;

    float top = mix(0.25, 1.0, saturate(cover * (0.35 + 0.65 * weather.y)));
    float profile = smoothstep(0.0, 0.1, height) * (1.0 - smoothstep(top * 0.45, top, height));
    vec3 place = vec3(drifted.x, position.y, drifted.y);
    float shape = texture3DLod(s_cloudNoise, place * u_cloudScale.y, 0.0).x * profile;
    shape = saturate((shape - (1.0 - cover * 0.75)) / max(cover * 0.75, 1e-3));
    if (isFine && shape > 0.0)
    {
        float fine = texture3DLod(s_cloudNoise, place * u_cloudScale.z, 0.0).y;
        float frayed = mix(1.0 - fine, fine, saturate(height * 8.0)) * u_cloudScale.w * (1.0 - shape * 0.6);
        shape = saturate((shape - frayed) / (1.0 - frayed));
    }
    return shape * u_cloudShape.y * (0.6 + 0.8 * height);
}

float lobe(float cosine, float g)
{
    float g2 = g * g;
    float under = 1.0 + g2 - 2.0 * g * cosine;
    return (1.0 - g2) / (4.0 * CLOUD_PI * under * sqrt(max(under, 1e-4)));
}

float layerDistance(float eyeHeight, float layer, float rise)
{
    float flat2 = max(1.0 - rise * rise, 1e-6);
    float gap = layer - eyeHeight;
    float under = rise * rise + 2.0 * flat2 * gap / PLANET;
    if (under < 0.0)
        return -1.0;
    float root = sqrt(under);
    if (gap >= 0.0)
        return 2.0 * gap / max(rise + root, 1e-6);
    return rise < 0.0 ? 2.0 * gap / min(rise - root, -1e-6) : -1.0;
}

vec2 cloudSpan(vec3 eye, vec3 way)
{
    float base = layerDistance(eye.y, u_cloudShape.z, way.y);
    float top = layerDistance(eye.y, u_cloudShape.z + u_cloudShape.w, way.y);
    if (eye.y < u_cloudShape.z)
        return vec2(base, top);
    if (eye.y > u_cloudShape.z + u_cloudShape.w)
        return top < 0.0 ? vec2_splat(-1.0) : vec2(top, base < 0.0 ? top + LONGEST_WAY : base);
    return vec2(0.0, way.y >= 0.0 || base < 0.0 ? top : base);
}

vec3 sunInside(vec3 position, vec3 eye, float cosine, int steps)
{
    float depth = 0.0;
    float reach = 0.0;
    float stride = u_cloudShape.w * 0.035;
    for (int i = 0; i < 6; ++i)
    {
        if (i >= steps)
            break;
        depth += cloudAt(position + u_cloudSun.xyz * (reach + stride * 0.5), eye, false) * stride;
        reach += stride;
        stride *= 1.9;
    }
    float light = 0.0;
    float share = 1.0;
    float thin = 1.0;
    float forward = 1.0;
    for (int j = 0; j < 4; ++j)
    {
        float phase = mix(lobe(cosine, 0.8 * forward), lobe(cosine, -0.25 * forward), 0.35);
        light += share * exp(-depth * thin) * phase;
        share *= 0.62;
        thin *= 0.38;
        forward *= 0.55;
    }
    return u_cloudSunColor.rgb * (light * CLOUD_PI * 1.6);
}

vec4 cloudsAlong(vec3 eye, vec3 way, vec3 sky, float furthest, int steps, int sunSteps, float noise)
{
    vec2 span = cloudSpan(eye, way);
    float from = max(span.x, 0.0);
    float to = min(min(span.y, from + LONGEST_WAY), min(furthest, FURTHEST_CLOUD));
    if (span.x < 0.0 || to <= from)
        return vec4(0.0, 0.0, 0.0, 0.0);

    float cosine = dot(way, u_cloudSun.xyz);
    float stride = (to - from) / float(steps);
    vec3 light = vec3_splat(0.0);
    float through = 1.0;
    float reached = 0.0;
    float weights = 0.0;
    for (int i = 0; i < 128; ++i)
    {
        if (i >= steps || through < 0.01)
            break;
        float away = from + (float(i) + noise) * stride;
        vec3 position = eye + way * away;
        float stops = cloudAt(position, eye, away < 24000.0);
        if (stops <= 0.0)
            continue;
        float height = saturate((position.y - u_cloudShape.z) / u_cloudShape.w);
        vec3 lit = sunInside(position, eye, cosine, sunSteps) + sky * (0.35 + 0.65 * height);
        float left = exp(-stops * stride);
        light += lit * u_cloudColor.rgb * (through * (1.0 - left));
        reached += away * through * (1.0 - left);
        weights += through * (1.0 - left);
        through *= left;
    }
    float fade = exp(-pow(reached / max(weights, 1e-4) / FADE_METERS, 2.0));
    return vec4(light, 1.0 - through) * fade;
}

#endif
