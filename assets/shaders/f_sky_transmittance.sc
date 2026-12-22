$input v_texcoord0

#include <bgfx_shader.sh>
#include "atmosphere.sh"

#define TRANSMITTANCE_STEPS 40

void main()
{
    vec2 uv = uvFromTexelCenters(v_texcoord0, TRANSMITTANCE_SIZE);

    float rho = AIR_CHORD * uv.y;
    float height = rho * rho / (sqrt(rho * rho + PLANET_RADIUS * PLANET_RADIUS) + PLANET_RADIUS);
    float nearest = AIR_THICKNESS - height;
    float pathLength = mix(nearest, rho + AIR_CHORD, uv.x);
    float mu = pathLength <= 0.0
        ? 1.0
        : (AIR_CHORD * AIR_CHORD - rho * rho - pathLength * pathLength) / (2.0 * (PLANET_RADIUS + height) * pathLength);
    mu = clamp(mu, -1.0, 1.0);

    vec3 depth = vec3_splat(0.0);
    float stepLength = pathLength / float(TRANSMITTANCE_STEPS);
    for (int i = 0; i < TRANSMITTANCE_STEPS; ++i)
        depth += sampleAir(heightAlongRay(height, mu, (float(i) + 0.5) * stepLength)).extinction * stepLength;

    gl_FragColor = vec4(exp(-depth), 1.0);
}
