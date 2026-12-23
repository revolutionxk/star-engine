#ifndef STAR_PARTICLES_SH
#define STAR_PARTICLES_SH

#define PARTICLE_ROW_BITS 10
#define PARTICLE_PARAMETERS 16
#define PARTICLE_SAMPLES 32
#define DEAD_AGE 1e8

#define SHAPE_POINT 0
#define SHAPE_SPHERE 1
#define SHAPE_DOME 2
#define SHAPE_CONE 3
#define SHAPE_BOX 4
#define SHAPE_RING 5

#define FACING_CAMERA 0
#define FACING_MOVEMENT 1
#define FACING_GROUND 2

uniform vec4 u_particleSet;

SAMPLER2D(s_particlePlaces, 0);
SAMPLER2D(s_particleMoves, 1);
SAMPLER2D(s_particleTable, 2);

ivec2 particleCell(int index)
{
    return ivec2(index & ((1 << PARTICLE_ROW_BITS) - 1), index >> PARTICLE_ROW_BITS);
}

vec4 particleParameter(int index)
{
    return texelFetch(s_particleTable, particleCell(int(u_particleSet.x) + index), 0);
}

vec4 particleSample(int first, float share)
{
    float place = clamp(share, 0.0, 1.0) * float(PARTICLE_SAMPLES - 1);
    int before = min(int(place), PARTICLE_SAMPLES - 2);
    return mix(particleParameter(first + before), particleParameter(first + before + 1), place - float(before));
}

vec4 colorOverLife(float share)
{
    return particleSample(PARTICLE_PARAMETERS, share);
}

vec4 curvesOverLife(float share)
{
    return particleSample(PARTICLE_PARAMETERS + PARTICLE_SAMPLES, share);
}

uint scrambled(uint value)
{
    uint state = value * 747796405u + 2891336453u;
    uint word = ((state >> ((state >> 28u) + 4u)) ^ state) * 277803737u;
    return (word >> 22u) ^ word;
}

float chanceOf(uint value)
{
    return float(scrambled(value) >> 8u) / 16777216.0;
}

float particleChance(float seed, int purpose)
{
    return chanceOf(uint(seed * 16777216.0) * 31u + uint(purpose) * 2654435u);
}

float between(vec2 range, float chance)
{
    return mix(range.x, range.y, chance);
}

float particleLife(float seed)
{
    return max(between(particleParameter(0).xy, particleChance(seed, 0)), 0.01);
}

#endif
