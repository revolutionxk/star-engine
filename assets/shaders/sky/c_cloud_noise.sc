#include <bgfx_compute.sh>

IMAGE3D_WO(i_noise, rgba8, 0);

#define SIDE 128.0

vec3 randomAt(vec3 cell, float period)
{
    cell = mod(cell, period);
    vec3 p = vec3(dot(cell, vec3(127.1, 311.7, 74.7)), dot(cell, vec3(269.5, 183.3, 246.1)), dot(cell, vec3(113.5, 271.9, 124.6)));
    return fract(sin(p) * 43758.5453123);
}

float slopes(vec3 cell, vec3 corner, vec3 share, float period)
{
    return dot(randomAt(cell + corner, period) * 2.0 - 1.0, share - corner);
}

float perlin(vec3 place, float period)
{
    vec3 p = place * period;
    vec3 cell = floor(p);
    vec3 f = p - cell;
    vec3 u = f * f * f * (f * (f * 6.0 - 15.0) + 10.0);
    float near = mix(mix(slopes(cell, vec3(0.0, 0.0, 0.0), f, period), slopes(cell, vec3(1.0, 0.0, 0.0), f, period), u.x),
                     mix(slopes(cell, vec3(0.0, 1.0, 0.0), f, period), slopes(cell, vec3(1.0, 1.0, 0.0), f, period), u.x), u.y);
    float far = mix(mix(slopes(cell, vec3(0.0, 0.0, 1.0), f, period), slopes(cell, vec3(1.0, 0.0, 1.0), f, period), u.x),
                    mix(slopes(cell, vec3(0.0, 1.0, 1.0), f, period), slopes(cell, vec3(1.0, 1.0, 1.0), f, period), u.x), u.y);
    return mix(near, far, u.z);
}

float billows(vec3 place, float period)
{
    vec3 p = place * period;
    vec3 cell = floor(p);
    vec3 f = p - cell;
    float closest = 1.0;
    for (int z = -1; z <= 1; ++z)
        for (int y = -1; y <= 1; ++y)
            for (int x = -1; x <= 1; ++x)
            {
                vec3 offset = vec3(x, y, z);
                vec3 away = offset + randomAt(cell + offset, period) - f;
                closest = min(closest, dot(away, away));
            }
    return 1.0 - sqrt(closest);
}

float billowLayers(vec3 place, float period)
{
    return billows(place, period) * 0.625 + billows(place, period * 2.0) * 0.25 + billows(place, period * 4.0) * 0.125;
}

NUM_THREADS(4, 4, 4)
void main()
{
    ivec3 cell = ivec3(gl_GlobalInvocationID);
    vec3 place = (vec3(cell) + 0.5) / SIDE;
    float soft = perlin(place, 4.0) * 0.6 + perlin(place, 8.0) * 0.3 + perlin(place, 16.0) * 0.15 + perlin(place, 32.0) * 0.08;
    soft = saturate(soft * 0.9 + 0.5);
    float round = billowLayers(place, 6.0);
    float shape = saturate(mix(round, 1.0, soft * soft * 0.35 + soft * 0.35));
    float fine = saturate(billowLayers(place, 10.0));
    imageStore(i_noise, cell, vec4(shape, fine, soft, 1.0));
}
