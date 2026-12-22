#ifndef STAR_ATMOSPHERE_SH
#define STAR_ATMOSPHERE_SH

#define AIR_PI 3.14159265359
#define PLANET_RADIUS 6360.0
#define AIR_THICKNESS 100.0
#define AIR_CHORD 1132.254387

#define TRANSMITTANCE_SIZE vec2(256.0, 64.0)
#define MULTI_SCATTER_SIZE vec2(32.0, 32.0)
#define SKY_VIEW_SIZE vec2(256.0, 144.0)

uniform vec4 u_airRayleigh;
uniform vec4 u_airMie;
uniform vec4 u_airOzone;
uniform vec4 u_airGround;

vec2 uvToTexelCenters(vec2 uv, vec2 size)
{
    return (uv * (size - 1.0) + 0.5) / size;
}

vec2 uvFromTexelCenters(vec2 uv, vec2 size)
{
    return saturate((uv * size - 0.5) / (size - 1.0));
}

struct Air
{
    vec3 rayleigh;
    float mie;
    vec3 extinction;
};

Air sampleAir(float height)
{
    float density = exp(-height * u_airRayleigh.w);
    float haze = exp(-height * u_airMie.z);
    float ozone = max(1.0 - abs(height - 25.0) / 15.0, 0.0);

    Air air;
    air.rayleigh = u_airRayleigh.xyz * density;
    air.mie = u_airMie.x * haze;
    air.extinction = air.rayleigh + vec3_splat(u_airMie.y * haze) + u_airOzone.xyz * ozone;
    return air;
}

float horizonDistance(float height)
{
    return sqrt(max(height * (2.0 * PLANET_RADIUS + height), 0.0));
}

float horizonCos(float height)
{
    return -horizonDistance(height) / (PLANET_RADIUS + height);
}

float distanceToSpace(float height, float mu)
{
    float b = (PLANET_RADIUS + height) * mu;
    float c = (AIR_THICKNESS - height) * (2.0 * PLANET_RADIUS + height + AIR_THICKNESS);
    return max(sqrt(max(b * b + c, 0.0)) - b, 0.0);
}

float distanceToGround(float height, float mu)
{
    float b = -(PLANET_RADIUS + height) * mu;
    float c = height * (2.0 * PLANET_RADIUS + height);
    float discriminant = b * b - c;
    if (mu >= 0.0 || discriminant < 0.0)
        return -1.0;
    return c / (b + sqrt(discriminant));
}

float heightAlongRay(float height, float mu, float t)
{
    float rise = height * (2.0 * PLANET_RADIUS + height) + t * t + 2.0 * (PLANET_RADIUS + height) * mu * t;
    return max(rise / (sqrt(max(rise + PLANET_RADIUS * PLANET_RADIUS, 0.0)) + PLANET_RADIUS), 0.0);
}

vec2 transmittanceUv(float height, float mu)
{
    float rho = horizonDistance(height);
    float nearest = AIR_THICKNESS - height;
    float farthest = rho + AIR_CHORD;
    float x = (distanceToSpace(height, mu) - nearest) / (farthest - nearest);
    return uvToTexelCenters(saturate(vec2(x, rho / AIR_CHORD)), TRANSMITTANCE_SIZE);
}

vec2 multiScatterUv(float height, float sunMu)
{
    return uvToTexelCenters(saturate(vec2(sunMu * 0.5 + 0.5, height / AIR_THICKNESS)), MULTI_SCATTER_SIZE);
}

vec2 skyViewUv(float height, float mu, float sunAzimuthCos)
{
    float horizon = acos(horizonCos(height));
    float angle = acos(clamp(mu, -1.0, 1.0));

    float v = angle < horizon
        ? 0.5 - 0.5 * sqrt(max(1.0 - angle / horizon, 0.0))
        : 0.5 + 0.5 * sqrt(max((angle - horizon) / (AIR_PI - horizon), 0.0));
    float u = sqrt(saturate(0.5 - 0.5 * sunAzimuthCos));
    return uvToTexelCenters(vec2(u, v), SKY_VIEW_SIZE);
}

float sunVisibility(float height, float sunMu)
{
    return smoothstep(-0.0047, 0.0047, sunMu - horizonCos(height));
}

float rayleighPhase(float c)
{
    return 3.0 / (16.0 * AIR_PI) * (1.0 + c * c);
}

float miePhase(float c)
{
    float g = u_airMie.w;
    float k = 3.0 / (8.0 * AIR_PI) * (1.0 - g * g) / (2.0 + g * g);
    return k * (1.0 + c * c) / pow(max(1.0 + g * g - 2.0 * g * c, 1e-4), 1.5);
}

#endif
