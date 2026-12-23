$input a_position
$output v_texcoord0, v_color0, v_object, v_curClip, v_prevClip

#include <bgfx_shader.sh>
#include <star/particles.sh>
#include <star/lighting.sh>
#include <star/fog.sh>

SAMPLER2D(s_particleOrder, 3);

uniform vec4 u_particleDraw;
uniform mat4 u_emitterNow;

vec3 lightInside(vec3 position, vec3 normal, vec4 clip)
{
    Surface s;
    s.position = position;
    s.normal = normal;
    s.flatNormal = normal;
    vec3 sum = irradianceFrom(normal);
    Indirect indirect = indirectAt(position, normal, normal, normal);
    sum = mix(sum, indirect.along, indirect.cover);

    vec3 sun = u_sunDirection.xyz;
    if (dot(u_sunColor.rgb, vec3_splat(1.0)) > 0.0)
    {
        s.flatNormal = sun;
        float lit = u_sunColor.w > 0.5 ? sunShadow(position, sun, sun, clip.w, int(u_sunColor.w), vec2_splat(0.5)) : 1.0;
        sum += u_sunColor.rgb * (lit * underClouds(position) * (0.35 + 0.65 * square(saturate(dot(normal, sun) * 0.5 + 0.5))));
    }

    int cell = gridCell(clip.xy / max(clip.w, 1e-3), clip.w);
    int span = int(gridTexel(cell));
    int first = GRID_CELLS + (span >> 8);
    int count = min(span & 255, 16);
    for (int i = 0; i < count; ++i)
    {
        int index = int(gridTexel(first + i)) * LIGHT_TEXELS;
        vec4 from = lightTexel(index);
        vec4 color = lightTexel(index + 1);
        vec4 aim = lightTexel(index + 2);
        vec4 shape = lightTexel(index + 3);
        vec3 toLight = from.xyz - position;
        float away2 = max(dot(toLight, toLight), 0.04);
        float window = saturate(1.0 - square(away2 * from.w));
        vec3 L = toLight / sqrt(away2);
        float reach = window * window / away2;
        if (color.w > SPOT_LIGHT)
            reach *= square(saturate(dot(-L, aim.xyz) * shape.x + shape.y));
        if (reach > 0.0 && aim.w >= 0.0)
        {
            int face = int(aim.w) + (color.w > SPOT_LIGHT ? 0 : faceTowards(-L) * 5);
            s.flatNormal = L;
            reach *= localShadow(face, L, shape.z * sqrt(away2), s, 0.0);
        }
        sum += color.rgb * (reach * (0.35 + 0.65 * square(saturate(dot(normal, L) * 0.5 + 0.5))));
    }
    return sum;
}

void main()
{
    int slot = int(a_position.z) + int(u_particleDraw.x);
    if (u_particleDraw.y > 0.5)
        slot = int(texelFetch(s_particleOrder, particleCell(int(u_particleSet.y) + slot), 0).x);
    ivec2 cell = particleCell(int(u_particleSet.y) + slot);
    vec4 place = texelFetch(s_particlePlaces, cell, 0);
    vec4 movement = texelFetch(s_particleMoves, cell, 0);
    float seed = movement.w;
    float life = particleLife(seed);
    float share = place.w / life;

    gl_Position = vec4(0.0, 0.0, -2.0, 1.0);
    v_texcoord0 = vec2_splat(0.0);
    v_color0 = vec4_splat(0.0);
    v_object = vec4_splat(0.0);
    v_curClip = vec4_splat(0.0);
    v_prevClip = vec4_splat(0.0);
    if (share < 1.0)
    {
        vec4 sizes = particleParameter(1);
        vec4 look = particleParameter(10);
        vec4 sprite = particleParameter(11);
        vec4 facing = particleParameter(12);
        vec4 curves = curvesOverLife(share);
        float size = between(sizes.xy, particleChance(seed, 10)) * curves.x * u_particleDraw.z * 0.5;

        vec3 center = place.xyz;
        vec3 velocity = movement.xyz * curves.y;
        if (particleParameter(13).x > 0.5)
        {
            center = mul(u_emitterNow, vec4(center, 1.0)).xyz;
            velocity = mul(u_emitterNow, vec4(velocity, 0.0)).xyz;
        }

        vec3 right = mul(vec4(1.0, 0.0, 0.0, 0.0), u_worldToView).xyz;
        vec3 up = mul(vec4(0.0, 1.0, 0.0, 0.0), u_worldToView).xyz;
        vec3 toEye = normalize(u_eye.xyz - center);
        int kind = int(facing.x);
        vec2 corner = a_position.xy;
        float turn = between(sizes.zw, particleChance(seed, 11)) + between(particleParameter(2).xy, particleChance(seed, 12)) * place.w;
        float longer = 0.0;
        if (kind == FACING_GROUND)
        {
            right = vec3(1.0, 0.0, 0.0);
            up = vec3(0.0, 0.0, -1.0);
        }
        else if (kind == FACING_MOVEMENT)
        {
            float speed = length(velocity);
            up = speed > 1e-4 ? velocity / speed : up;
            right = normalize(cross(up, toEye) + right * 1e-4);
            longer = speed * facing.y * 0.5;
            turn = 0.0;
        }
        vec2 turned = vec2(corner.x * cos(turn) - corner.y * sin(turn), corner.x * sin(turn) + corner.y * cos(turn));
        vec3 position = center + right * (turned.x * size) + up * (turned.y * (size + longer));
        if (kind == FACING_CAMERA && facing.y > 0.0)
        {
            vec3 across = velocity - toEye * dot(velocity, toEye);
            position += across * (facing.y * 0.5 * dot(normalize(across + vec3_splat(1e-5)), right * turned.x + up * turned.y));
        }

        vec4 clip = mul(u_viewProjNow, vec4(position, 1.0));
        vec4 color = mix(particleParameter(8), particleParameter(9), particleChance(seed, 13)) * colorOverLife(share);
        color.a *= saturate((clip.w - 0.15) * 4.0);
        if (look.z > 0.5)
        {
            vec3 round = normalize(right * corner.x + up * corner.y + toEye * 0.8);
            color.rgb *= lightInside(center + round * size * 0.5, round, clip);
        }
        color.rgb *= look.x;

        vec4 fog = fogAt(clip.xy / max(clip.w, 1e-3), clip.w);
        color.rgb = color.rgb * fog.a + fog.rgb * (1.0 - look.y);

        float frames = sprite.y * sprite.z;
        float frame = sprite.w > 0.0 ? place.w * sprite.w : share * frames;
        gl_Position = clip;
        v_texcoord0 = corner * 0.5 + 0.5;
        v_color0 = color;
        v_object = vec4(seed, share, sprite.x, frame);
        v_curClip = clip;
        v_prevClip = vec4(look.y, look.w, facing.z, facing.w);
    }
}
