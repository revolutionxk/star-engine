#ifndef STAR_WATER_SH
#define STAR_WATER_SH

#include "view.sh"
#include "objects.sh"
#include "noise.sh"

uniform vec4 u_waterStyle;
uniform vec4 u_waterMotion;
uniform vec4 u_waterColor;
uniform vec4 u_waterWave0;
uniform vec4 u_waterWave1;
uniform vec4 u_waterWave2;
uniform vec4 u_waterWave3;

#define WAVES 4

vec4 waveOf(int index)
{
    if (index == 0) return u_waterWave0;
    if (index == 1) return u_waterWave1;
    if (index == 2) return u_waterWave2;
    return u_waterWave3;
}

float waterTime()
{
    return u_waterMotion.x >= 0.0 ? u_waterMotion.x : u_time.x;
}

struct Swell
{
    vec3 moved;
    vec3 normal;
    float fold;
};

Swell swellAt(vec2 rest, float coarseness)
{
    float time = waterTime();
    Swell swell;
    swell.moved = vec3_splat(0.0);
    swell.normal = vec3(0.0, 1.0, 0.0);
    swell.fold = 0.0;
    for (int i = 0; i < WAVES; ++i)
    {
        vec4 wave = waveOf(i);
        float turns = length(wave.xy);
        float height = wave.z * saturate(2.0 - coarseness * turns);
        float phase = dot(wave.xy, rest) - wave.w * time;
        float rising = cos(phase) * height;
        float high = sin(phase) * height;
        swell.moved += vec3(wave.x / turns * rising * u_waterStyle.x, high, wave.y / turns * rising * u_waterStyle.x);
        swell.normal -= vec3(wave.x * rising, u_waterStyle.x * turns * high, wave.y * rising);
        swell.fold += u_waterStyle.x * turns * high;
    }
    swell.normal = normalize(swell.normal);
    return swell;
}

#endif
