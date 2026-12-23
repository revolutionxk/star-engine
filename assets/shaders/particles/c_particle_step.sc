#include <bgfx_compute.sh>
#include <star/view.sh>
#include <star/particles.sh>

SAMPLER2D(s_halfDepth, 3);
IMAGE2D_WO(i_places, rgba32f, 4);
IMAGE2D_WO(i_moves, rgba32f, 5);

uniform vec4 u_particleSpawn;
uniform vec4 u_particleBefore;
uniform vec4 u_particleCarried;
uniform mat4 u_emitterNow;
uniform mat4 u_emitterEarlier;

#define HIT_THICKNESS 0.6

vec3 onSphere(float a, float b)
{
    float up = a * 2.0 - 1.0;
    float around = b * 6.2831853;
    float side = sqrt(max(1.0 - up * up, 0.0));
    return vec3(cos(around) * side, up, sin(around) * side);
}

vec3 whirl(vec3 place)
{
    vec3 a = sin(place.yzx * vec3(1.7, 1.9, 2.3) + vec3(0.0, 2.1, 4.2)) + 0.5 * sin(place.zxy * vec3(3.7, 4.1, 3.3) + vec3(1.3, 3.7, 0.4));
    vec3 b = cos(place.zxy * vec3(2.1, 1.6, 1.8) + vec3(5.3, 0.7, 1.9)) + 0.5 * cos(place.yzx * vec3(4.3, 3.1, 3.9) + vec3(2.9, 0.2, 5.1));
    return cross(a, b);
}

void born(uint number, float share, out vec4 place, out vec4 movement)
{
    float seed = chanceOf(number + uint(u_particleCarried.w));
    vec4 lifeAndSpeed = particleParameter(0);
    vec4 shape = particleParameter(6);
    vec4 box = particleParameter(7);
    int kind = int(shape.x);
    float a = particleChance(seed, 1);
    float b = particleChance(seed, 2);
    float c = particleChance(seed, 3);

    vec3 from = vec3_splat(0.0);
    vec3 way = vec3(0.0, 1.0, 0.0);
    float reach = shape.w > 0.5 ? 1.0 : pow(c, 0.3333333);
    if (kind == SHAPE_POINT)
        way = onSphere(a, b);
    else if (kind == SHAPE_SPHERE || kind == SHAPE_DOME)
    {
        way = onSphere(a, b);
        if (kind == SHAPE_DOME)
            way.y = abs(way.y);
        from = way * (shape.y * reach);
    }
    else if (kind == SHAPE_CONE)
    {
        float around = b * 6.2831853;
        vec2 side = vec2(cos(around), sin(around)) * (shape.w > 0.5 ? 1.0 : sqrt(c));
        from = vec3(side.x, 0.0, side.y) * shape.y;
        way = normalize(vec3(side.x * shape.z, 1.0, side.y * shape.z));
    }
    else if (kind == SHAPE_BOX)
    {
        from = (vec3(a, b, c) - 0.5) * box.xyz;
        if (shape.w > 0.5)
        {
            float face = particleChance(seed, 4) * 3.0;
            float side = particleChance(seed, 5) < 0.5 ? -0.5 : 0.5;
            if (face < 1.0) from.x = side * box.x;
            else if (face < 2.0) from.y = side * box.y;
            else from.z = side * box.z;
        }
    }
    else
    {
        float around = b * 6.2831853;
        way = vec3(cos(around), 0.0, sin(around));
        from = way * (shape.y * (shape.w > 0.5 ? 1.0 : mix(0.85, 1.0, c)));
    }
    way = normalize(mix(way, onSphere(particleChance(seed, 6), particleChance(seed, 7)), box.w) + vec3(0.0, 1e-4, 0.0));
    vec3 velocity = way * between(lifeAndSpeed.zw, particleChance(seed, 8));

    if (particleParameter(13).x < 0.5)
    {
        vec3 now = mul(u_emitterNow, vec4(from, 1.0)).xyz;
        vec3 earlier = mul(u_emitterEarlier, vec4(from, 1.0)).xyz;
        from = mix(earlier, now, share);
        vec3 turned = mul(u_emitterNow, vec4(velocity, 0.0)).xyz;
        velocity = turned * (length(velocity) / max(length(turned), 1e-5)) + u_particleCarried.xyz * particleParameter(3).w;
    }
    place = vec4(from, 0.0);
    movement = vec4(velocity, seed);
}

void collide(inout vec3 place, inout vec3 velocity, float bounce, float radius)
{
    vec4 clip = mul(u_viewProjNow, vec4(place, 1.0));
    if (clip.w <= 0.05)
        return;
    vec2 uv = uvOf(clip.xy / clip.w);
    if (any(lessThan(uv, vec2_splat(0.0))) || any(greaterThan(uv, vec2_splat(1.0))))
        return;
    vec2 texel = u_particleBefore.zw;
    float seen = texture2DLod(s_halfDepth, uv, 0.0).x;
    float behind = clip.w + radius - seen;
    if (behind <= 0.0 || behind > HIT_THICKNESS)
        return;
    float right = texture2DLod(s_halfDepth, uv + vec2(texel.x, 0.0), 0.0).x;
    float left = texture2DLod(s_halfDepth, uv - vec2(texel.x, 0.0), 0.0).x;
    float below = texture2DLod(s_halfDepth, uv + vec2(0.0, texel.y), 0.0).x;
    float above = texture2DLod(s_halfDepth, uv - vec2(0.0, texel.y), 0.0).x;
    vec3 center = viewPlace(uv, seen);
    vec3 across = abs(right - seen) < abs(left - seen) ? viewPlace(uv + vec2(texel.x, 0.0), right) - center
                                                       : center - viewPlace(uv - vec2(texel.x, 0.0), left);
    vec3 down = abs(below - seen) < abs(above - seen) ? viewPlace(uv + vec2(0.0, texel.y), below) - center
                                                      : center - viewPlace(uv - vec2(0.0, texel.y), above);
    vec3 inView = normalize(cross(down, across));
    if (inView.z < 0.0)
        inView = -inView;
    vec3 normal = mul(vec4(inView, 0.0), u_worldToView).xyz;
    float into = dot(velocity, normal);
    if (into >= 0.0)
        return;
    velocity = (velocity - normal * into) * (0.4 + 0.6 * bounce) - normal * (into * bounce);
    place += normal * min(behind * max(dot(inView, normalize(-center)), 0.2), HIT_THICKNESS);
}

NUM_THREADS(64, 1, 1)
void main()
{
    int index = int(gl_GlobalInvocationID.x);
    int capacity = int(u_particleSet.z);
    if (index >= capacity)
        return;
    int cell = int(u_particleSet.y) + index;
    float dt = u_particleSet.w;

    int first = int(u_particleSpawn.x);
    int count = int(u_particleSpawn.y);
    int since = index - first;
    since += since < 0 ? capacity : 0;
    vec4 place = vec4(0.0, 0.0, 0.0, DEAD_AGE);
    vec4 movement = vec4_splat(0.0);
    float passed = dt;

    if (since < count)
    {
        float share = (float(since) + 1.0) / float(count);
        born(uint(u_particleSpawn.z) + uint(since), share, place, movement);
        passed = u_particleSpawn.w > 0.5 ? particleLife(movement.w) * particleChance(movement.w, 9) : dt * (1.0 - share);
    }
    else if (index < int(u_particleBefore.y))
    {
        ivec2 before = particleCell(int(u_particleBefore.x) + index);
        place = texelFetch(s_particlePlaces, before, 0);
        movement = texelFetch(s_particleMoves, before, 0);
    }

    float life = particleLife(movement.w);
    if (place.w < life)
    {
        vec4 forces = particleParameter(2);
        vec4 wind = particleParameter(3);
        vec4 stir = particleParameter(4);
        vec4 last = particleParameter(5);
        bool isLocal = particleParameter(13).x > 0.5;
        vec3 center = isLocal ? vec3_splat(0.0) : mul(u_emitterNow, vec4(0.0, 0.0, 0.0, 1.0)).xyz;

        vec3 toCenter = center - place.xyz;
        vec3 pushed = vec3(0.0, -forces.z, 0.0) + normalize(toCenter + vec3_splat(1e-5)) * last.x;
        pushed += normalize(cross(vec3(0.0, 1.0, 0.0), -toCenter) + vec3_splat(1e-5)) * stir.w;
        if (stir.x > 0.0)
            pushed += whirl(place.xyz * stir.y + vec3(0.0, -u_time.x * 0.35, movement.w * 0.7)) * stir.x;

        vec3 velocity = movement.xyz + pushed * (passed * 0.5);
        velocity = wind.xyz + (velocity - wind.xyz) * exp(-forces.w * passed);
        place.xyz += velocity * (curvesOverLife(place.w / life).y * passed);
        velocity += pushed * (passed * 0.5);
        if (last.z > 0.5 && !isLocal && u_particleBefore.z > 0.0)
            collide(place.xyz, velocity, last.y, last.w);
        movement.xyz = velocity;
        place.w += passed;
    }
    else
        place.w = DEAD_AGE;

    imageStore(i_places, particleCell(cell), place);
    imageStore(i_moves, particleCell(cell), movement);
}
