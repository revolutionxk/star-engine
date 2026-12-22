$input v_worldDir

#include <bgfx_shader.sh>
#include "atmosphere.sh"

SAMPLER2D(s_transmittance, 0);
SAMPLER2D(s_skyView, 1);

uniform vec4 u_skySunDir;
uniform vec4 u_skySunLight;
uniform vec4 u_skyMoonLight;
uniform vec4 u_skyView;

#define STAR_CELLS 110.0
#define SUN_DISC_LUMINANCE 60.0
#define MOON_DISC_LUMINANCE 2.2
#define GALAXY_NORMAL vec3(0.4603, 0.3302, 0.8245)
#define NIGHT_GLOW vec3(0.00022, 0.00032, 0.0006)

vec3 hash33(vec3 p)
{
    p = fract(p * vec3(0.1031, 0.1030, 0.0973));
    p += dot(p, p.yxz + 33.33);
    return fract((p.xxy + p.yxx) * p.zyx);
}

float valueNoise(vec3 p)
{
    vec3 cell = floor(p);
    vec3 f = fract(p);
    f = f * f * (3.0 - 2.0 * f);

    float bottom = mix(mix(hash33(cell).x, hash33(cell + vec3(1.0, 0.0, 0.0)).x, f.x),
                       mix(hash33(cell + vec3(0.0, 1.0, 0.0)).x, hash33(cell + vec3(1.0, 1.0, 0.0)).x, f.x), f.y);
    float top = mix(mix(hash33(cell + vec3(0.0, 0.0, 1.0)).x, hash33(cell + vec3(1.0, 0.0, 1.0)).x, f.x),
                    mix(hash33(cell + vec3(0.0, 1.0, 1.0)).x, hash33(cell + vec3(1.0, 1.0, 1.0)).x, f.x), f.y);
    return mix(bottom, top, f.z);
}

vec3 turnWithSun(vec3 dir)
{
    vec3 east = normalize(cross(vec3(0.0, 0.643, 0.766), u_skySunDir.xyz) + vec3(1e-4, 0.0, 0.0));
    vec3 north = cross(u_skySunDir.xyz, east);
    return vec3(dot(dir, east), dot(dir, u_skySunDir.xyz), dot(dir, north));
}

vec3 starField(vec3 dir, float pixelAngle)
{
    vec3 cell = floor(dir * STAR_CELLS);
    vec3 random = hash33(cell);
    vec3 star = normalize(cell + 0.2 + 0.6 * random);

    float radius = max(0.0005, pixelAngle * 0.75);
    float spread = length(dir - star) / radius;
    float glow = exp(-spread * spread) * (0.0005 * 0.0005) / (radius * radius);

    float across = dot(dir, GALAXY_NORMAL);
    float density = 0.12 + 0.3 * exp(-across * across * 30.0);
    float chosen = step(1.0 - density, fract(random.x * 57.31 + random.y * 13.7));
    float brightness = 0.35 * pow(fract(random.z * 91.7), 14.0) + 0.012;
    vec3 tint = mix(vec3(1.0, 0.82, 0.66), vec3(0.72, 0.83, 1.0), fract(random.y * 37.9));
    return tint * (glow * chosen * brightness);
}

vec3 milkyWay(vec3 dir)
{
    float across = dot(dir, GALAXY_NORMAL);
    float cloud = valueNoise(dir * 9.0) * 0.45 + valueNoise(dir * 21.0) * 0.33 + valueNoise(dir * 47.0) * 0.22;
    float lane = exp(-across * across * 220.0) * smoothstep(0.3, 0.6, valueNoise(dir * 6.0 + 19.0));
    float glow = exp(-across * across * 26.0) * (0.35 + 0.9 * cloud * cloud) * (1.0 - 0.7 * lane);
    return vec3(0.0030, 0.0032, 0.0038) * glow;
}

vec3 disc(vec3 dir, vec3 center, float radius, vec3 falloff, float pixelAngle)
{
    float away = length(dir - center) / radius;
    float edge = pixelAngle / radius;
    float rim = max(1.0 - away * away, 0.02);
    return pow(vec3_splat(rim), falloff * 0.5) * (1.0 - smoothstep(1.0 - edge, 1.0 + edge, away));
}

float moonSurface(vec3 dir, vec3 moon, float radius)
{
    vec3 local = (dir - moon) / radius;
    float maria = smoothstep(0.38, 0.62, valueNoise(local * 1.7 + 4.0) * 0.7 + valueNoise(local * 5.3) * 0.3);
    return mix(0.42, 1.0, maria) * (0.9 + 0.2 * valueNoise(local * 14.0));
}

void main()
{
    vec3 dir = normalize(v_worldDir);
    float pixelAngle = length(fwidth(dir)) * 0.7;
    float height = u_skyView.x;

    vec2 viewFlat = dir.xz / max(length(dir.xz), 1e-5);
    vec2 sunFlat = u_skySunDir.xz / max(length(u_skySunDir.xz), 1e-5);
    vec3 color = texture2DLod(s_skyView, skyViewUv(height, dir.y, dot(viewFlat, sunFlat)), 0.0).rgb;

    if (dir.y > horizonCos(height))
    {
        vec3 through = texture2DLod(s_transmittance, transmittanceUv(height, dir.y), 0.0).rgb;

        vec3 beyond = u_skySunLight.rgb * SUN_DISC_LUMINANCE
                    * disc(dir, u_skySunDir.xyz, u_skyView.y, vec3(0.397, 0.503, 0.652), pixelAngle);

        if (u_skyMoonLight.w > 0.0)
        {
            vec3 moon = -u_skySunDir.xyz;
            float moonRadius = 0.0075;
            vec3 face = disc(dir, moon, moonRadius, vec3_splat(0.25), pixelAngle);
            float covered = step(1e-4, face.x);
            beyond += u_skyMoonLight.rgb * MOON_DISC_LUMINANCE * face * moonSurface(dir, moon, moonRadius);

            vec3 turned = turnWithSun(dir);
            beyond += (starField(turned, pixelAngle) + milkyWay(turned)) * (u_skyMoonLight.w * u_skyView.z * (1.0 - covered));
            beyond += NIGHT_GLOW * u_skyMoonLight.w;
        }
        color += beyond * through;
    }

    gl_FragColor = vec4(max(color, vec3_splat(0.0)), 0.0);
}
