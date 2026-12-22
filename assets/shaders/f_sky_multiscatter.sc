$input v_texcoord0

#include <bgfx_shader.sh>
#include "atmosphere.sh"

SAMPLER2D(s_transmittance, 0);

#define DIRECTIONS_SQRT 8
#define MULTI_SCATTER_STEPS 20

vec3 lightThroughAir(float height, float lightMu)
{
    return texture2DLod(s_transmittance, transmittanceUv(height, lightMu), 0.0).rgb * sunVisibility(height, lightMu);
}

void main()
{
    vec2 uv = uvFromTexelCenters(v_texcoord0, MULTI_SCATTER_SIZE);
    float sunMu = uv.x * 2.0 - 1.0;
    float sunSin = sqrt(saturate(1.0 - sunMu * sunMu));
    float height = max(uv.y * AIR_THICKNESS, 0.01);
    float radius = PLANET_RADIUS + height;

    vec3 secondOrder = vec3_splat(0.0);
    vec3 transfer = vec3_splat(0.0);

    for (int d = 0; d < DIRECTIONS_SQRT * DIRECTIONS_SQRT; ++d)
    {
        float row = floor(float(d) / float(DIRECTIONS_SQRT));
        float column = float(d) - row * float(DIRECTIONS_SQRT);
        float azimuth = 2.0 * AIR_PI * (row + 0.5) / float(DIRECTIONS_SQRT);
        float viewMu = 1.0 - 2.0 * (column + 0.5) / float(DIRECTIONS_SQRT);
        float viewSun = viewMu * sunMu + sqrt(saturate(1.0 - viewMu * viewMu)) * sunSin * cos(azimuth);

        float ground = distanceToGround(height, viewMu);
        float pathLength = ground >= 0.0 ? ground : distanceToSpace(height, viewMu);
        float stepLength = pathLength / float(MULTI_SCATTER_STEPS);

        vec3 through = vec3_splat(1.0);
        for (int i = 0; i < MULTI_SCATTER_STEPS; ++i)
        {
            float t = (float(i) + 0.3) * stepLength;
            float h = heightAlongRay(height, viewMu, t);
            float mu = clamp((radius * sunMu + t * viewSun) / (PLANET_RADIUS + h), -1.0, 1.0);

            Air air = sampleAir(h);
            vec3 scattering = air.rayleigh + vec3_splat(air.mie);
            vec3 stepThrough = exp(-air.extinction * stepLength);
            vec3 reached = through * (vec3_splat(1.0) - stepThrough) / max(air.extinction, vec3_splat(1e-7));

            secondOrder += reached * scattering * lightThroughAir(h, mu) / (4.0 * AIR_PI);
            transfer += reached * scattering;
            through *= stepThrough;
        }

        if (ground >= 0.0)
        {
            float mu = clamp((radius * sunMu + ground * viewSun) / PLANET_RADIUS, -1.0, 1.0);
            secondOrder += through * lightThroughAir(0.0, mu) * max(mu, 0.0) * u_airGround.rgb / AIR_PI;
        }
    }

    float share = 1.0 / float(DIRECTIONS_SQRT * DIRECTIONS_SQRT);
    gl_FragColor = vec4(secondOrder * share / (vec3_splat(1.0) - transfer * share), 1.0);
}
