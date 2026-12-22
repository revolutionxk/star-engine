#ifndef STAR_SKY_SCATTERING_SH
#define STAR_SKY_SCATTERING_SH

#include "atmosphere.sh"

SAMPLER2D(s_transmittance, 0);
SAMPLER2D(s_multiScatter, 1);

uniform vec4 u_skySunDir;
uniform vec4 u_skySunLight;
uniform vec4 u_skyMoonLight;

vec3 lightThroughAir(float height, float lightMu)
{
    return texture2DLod(s_transmittance, transmittanceUv(height, lightMu), 0.0).rgb * sunVisibility(height, lightMu);
}

vec3 multiScatter(float height, float lightMu)
{
    return texture2DLod(s_multiScatter, multiScatterUv(height, lightMu), 0.0).rgb;
}

vec3 scatteredLight(Air air, float height, float lightMu, float viewLight)
{
    vec3 phased = air.rayleigh * rayleighPhase(viewLight) + vec3_splat(air.mie * miePhase(viewLight));
    vec3 scattering = air.rayleigh + vec3_splat(air.mie);
    return lightThroughAir(height, lightMu) * phased + multiScatter(height, lightMu) * scattering;
}

vec3 groundLight(float lightMu)
{
    vec3 direct = lightThroughAir(0.0, lightMu) * max(lightMu, 0.0) / AIR_PI;
    return u_airGround.rgb * (direct + multiScatter(0.0, lightMu));
}

#define SKY_STEPS 32

vec3 skyRadiance(float height, float viewMu, float sunMu, float viewSun)
{
    float radius = PLANET_RADIUS + height;
    float ground = distanceToGround(height, viewMu);
    float pathLength = ground >= 0.0 ? ground : distanceToSpace(height, viewMu);

    vec3 radiance = vec3_splat(0.0);
    vec3 through = vec3_splat(1.0);
    float previous = 0.0;

    for (int i = 0; i < SKY_STEPS; ++i)
    {
        float ratio = float(i + 1) / float(SKY_STEPS);
        float next = pathLength * ratio * ratio;
        float stepLength = next - previous;
        float t = previous + stepLength * 0.4;
        previous = next;

        float h = heightAlongRay(height, viewMu, t);
        float mu = clamp((radius * sunMu + t * viewSun) / (PLANET_RADIUS + h), -1.0, 1.0);

        Air air = sampleAir(h);
        vec3 source = u_skySunLight.rgb * scatteredLight(air, h, mu, viewSun)
                    + u_skyMoonLight.rgb * scatteredLight(air, h, -mu, -viewSun);

        vec3 stepThrough = exp(-air.extinction * stepLength);
        radiance += through * source * (vec3_splat(1.0) - stepThrough) / max(air.extinction, vec3_splat(1e-7));
        through *= stepThrough;
    }

    if (ground >= 0.0)
    {
        float mu = clamp((radius * sunMu + ground * viewSun) / PLANET_RADIUS, -1.0, 1.0);
        radiance += through * (u_skySunLight.rgb * groundLight(mu) + u_skyMoonLight.rgb * groundLight(-mu));
    }
    return radiance;
}

#endif
