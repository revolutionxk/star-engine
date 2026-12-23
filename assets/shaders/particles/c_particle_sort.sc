#include <bgfx_compute.sh>
#include <star/view.sh>
#include <star/particles.sh>

#define RUN 512
#define PAIRS 256

#define SORT_RUNS 0
#define FLIP 1
#define SPREAD 2
#define SPREAD_RUNS 3

IMAGE2D_RW(i_order, r32f, 3);

uniform vec4 u_particleSort;
uniform mat4 u_emitterNow;

SHARED float s_slots[RUN];
SHARED float s_away[RUN];

ivec2 orderCell(int index)
{
    return particleCell(int(u_particleSet.y) + index);
}

float awayFrom(float slot)
{
    vec4 place = texelFetch(s_particlePlaces, orderCell(int(slot)), 0);
    if (place.w >= DEAD_AGE * 0.5)
        return -1.0;
    vec3 position = particleParameter(13).x > 0.5 ? mul(u_emitterNow, vec4(place.xyz, 1.0)).xyz : place.xyz;
    vec3 toEye = u_eye.xyz - position;
    return dot(toEye, toEye);
}

void sortPair(int a, int b)
{
    if (s_away[a] < s_away[b])
    {
        float away = s_away[a];
        s_away[a] = s_away[b];
        s_away[b] = away;
        float slot = s_slots[a];
        s_slots[a] = s_slots[b];
        s_slots[b] = slot;
    }
}

void flipRun(int pair, int height)
{
    int middle = height / 2;
    int start = (pair / middle) * height;
    int along = pair % middle;
    sortPair(start + along, start + height - 1 - along);
}

void spreadRun(int pair, int height)
{
    int middle = height / 2;
    int first = (pair / middle) * height + pair % middle;
    sortPair(first, first + middle);
}

NUM_THREADS(PAIRS, 1, 1)
void main()
{
    int mode = int(u_particleSort.x);
    int height = int(u_particleSort.y);
    int pair = int(gl_LocalInvocationID.x);
    int start = int(gl_WorkGroupID.x) * RUN;

    if (mode == FLIP || mode == SPREAD)
    {
        int index = int(gl_GlobalInvocationID.x);
        int middle = height / 2;
        int block = (index / middle) * height;
        int along = index % middle;
        int a = block + along;
        int b = mode == FLIP ? block + height - 1 - along : a + middle;
        float first = imageLoad(i_order, orderCell(a)).x;
        float second = imageLoad(i_order, orderCell(b)).x;
        if (awayFrom(first) < awayFrom(second))
        {
            imageStore(i_order, orderCell(a), vec4(second, 0.0, 0.0, 0.0));
            imageStore(i_order, orderCell(b), vec4(first, 0.0, 0.0, 0.0));
        }
        return;
    }

    for (int i = 0; i < 2; ++i)
    {
        int at = pair * 2 + i;
        float slot = mode == SORT_RUNS ? float(start + at) : imageLoad(i_order, orderCell(start + at)).x;
        s_slots[at] = slot;
        s_away[at] = awayFrom(slot);
    }
    barrier();

    if (mode == SORT_RUNS)
        for (int whole = 2; whole <= RUN; whole *= 2)
        {
            flipRun(pair, whole);
            barrier();
            for (int part = whole / 2; part >= 2; part /= 2)
            {
                spreadRun(pair, part);
                barrier();
            }
        }
    else
        for (int part = RUN; part >= 2; part /= 2)
        {
            spreadRun(pair, part);
            barrier();
        }

    for (int j = 0; j < 2; ++j)
        imageStore(i_order, orderCell(start + pair * 2 + j), vec4(s_slots[pair * 2 + j], 0.0, 0.0, 0.0));
}
