$input v_position, v_normal, v_tangent, v_texcoord0, v_object, v_curClip, v_prevClip

#include <bgfx_shader.sh>
#include <star/water.sh>
#include <star/lighting.sh>
#include <star/fog.sh>

#define WATER_F0 0.02
#define SMOOTHEST 0.045
#define MOST_RIPPLES 9
#define GOLDEN_TURN 2.39996
#define BENDING 0.35
#define MOST_BENT 0.06
#define MOST_STEPS 28
#define STEP_GROWTH 1.32
#define REFINEMENTS 5
#define WHOLLY_REFLECTED 0.66

struct Ripples
{
    vec2 slope;
    float lost;
};

Ripples ripplesAt(vec2 place, float time)
{
    Ripples ripples;
    ripples.slope = vec2_splat(0.0);
    ripples.lost = 0.0;
    int count = quality() >= QUALITY_HIGH ? MOST_RIPPLES : quality() == QUALITY_MEDIUM ? 6 : 4;
    float footprint = max(length(dFdx(place)), length(dFdy(place)));
    float gusts = 0.55 + 0.9 * rolling(place * 0.045 + time * 0.03);
    float size = 2.9;
    vec2 bent = place;
    for (int i = 0; i < count; ++i)
    {
        float angle = float(i) * GOLDEN_TURN + 0.6;
        vec2 way = vec2(cos(angle), sin(angle));
        float turns = 6.2831853 / size;
        float phase = dot(way, bent) * turns - sqrt(9.81 * turns) * time;
        float crest = exp(sin(phase) - 1.0);
        float steep = 0.11 * u_waterStyle.y * gusts;
        float seen = 1.0 - smoothstep(0.15, 0.5, footprint / size);
        vec2 slope = way * (crest * cos(phase) * steep);
        ripples.slope += slope * seen;
        ripples.lost += steep * steep * 0.16 * (1.0 - seen);
        bent += slope * (size * 0.6);
        size *= 0.72;
    }
    return ripples;
}

vec4 seenBehind(vec2 uv)
{
    return texture2DLod(s_reflections, uv, 0.0);
}

vec4 mirroredOnScreen(vec3 from, vec3 way, vec2 pixel)
{
    int steps = quality() >= QUALITY_HIGH ? MOST_STEPS : quality() == QUALITY_MEDIUM ? 16 : 0;
    float reach = 0.25 * (1.0 + interleavedNoise(pixel) * 0.32);
    float before = 0.0;
    for (int i = 0; i < MOST_STEPS; ++i)
    {
        if (i >= steps)
            break;
        vec4 clip = mul(u_viewProjNow, vec4(from + way * reach, 1.0));
        vec2 uv = uvOf(clip.xy / clip.w);
        if (clip.w <= 0.0 || any(greaterThan(abs(uv - 0.5), vec2_splat(0.5))))
            break;
        float gone = clip.w - seenBehind(uv).a;
        if (gone > 0.0 && gone < (reach - before) * 1.5 + 0.2)
        {
            float low = before;
            float high = reach;
            for (int j = 0; j < REFINEMENTS; ++j)
            {
                float middle = (low + high) * 0.5;
                clip = mul(u_viewProjNow, vec4(from + way * middle, 1.0));
                if (clip.w > seenBehind(uvOf(clip.xy / clip.w)).a)
                    high = middle;
                else
                    low = middle;
            }
            clip = mul(u_viewProjNow, vec4(from + way * high, 1.0));
            uv = uvOf(clip.xy / clip.w);
            vec2 edge = smoothstep(vec2_splat(0.0), vec2_splat(0.12), 0.5 - abs(uv - 0.5));
            return vec4(min(seenBehind(uv).rgb, vec3_splat(64.0)), edge.x * edge.y);
        }
        before = reach;
        reach *= STEP_GROWTH;
    }
    return vec4_splat(0.0);
}

float foamAt(vec2 place, float time, float depth, float fold)
{
    float pattern = rolling(place * 1.9 + vec2(time * 0.21, -time * 0.13)) * 0.55 +
                    rolling(place * 4.7 - vec2(time * 0.17, time * 0.29)) * 0.3 + rolling(place * 11.0) * 0.15;
    float swash = 0.35 + 0.2 * sin(time * 0.9 + rolling(place * 0.2) * 6.0);
    float shore = 1.0 - saturate(depth / max(swash * (0.4 + u_waterStyle.z), 1e-3));
    float top = smoothstep(0.35, 0.8, fold);
    float amount = max(shore * shore * 1.1, top * 0.9) * u_waterStyle.z * 1.4;
    return smoothstep(pattern * 0.9, pattern * 0.9 + 0.35, amount) * saturate(amount * 3.0);
}

void main()
{
    float time = waterTime();
    vec3 toEye = u_eye.xyz - v_position;
    float range = length(toEye);
    vec3 view = toEye / range;
    float here = v_curClip.w;
    vec2 screenUv = gl_FragCoord.xy * u_screen.zw;

    vec2 rest = v_tangent.xy;
    vec2 drifted = rest - u_waterMotion.yz * time;
    Swell swell = swellAt(rest, max(length(dFdx(rest)), length(dFdy(rest))));
    Ripples ripples = ripplesAt(drifted, time);
    vec3 normal = normalize(swell.normal / max(swell.normal.y, 0.2) - vec3(ripples.slope.x, 0.0, ripples.slope.y));
    bool isBelow = dot(swell.normal, view) < 0.0 && u_eye.y < v_position.y;
    vec3 facing = isBelow ? -normal : normal;
    facing = normalize(facing + view * max(0.04 - dot(facing, view), 0.0));

    Surface s;
    s.position = v_position;
    s.view = view;
    s.normal = facing;
    s.flatNormal = isBelow ? vec3(0.0, -1.0, 0.0) : vec3(0.0, 1.0, 0.0);
    s.NdV = clamp(dot(facing, view), 1e-3, 1.0);
    s.roughness = sqrt(sqrt(min(SMOOTHEST * SMOOTHEST * SMOOTHEST * SMOOTHEST + ripples.lost, 0.25)));
    s.a2 = filteredA2(facing, s.roughness);
    s.f0 = vec3_splat(WATER_F0);
    s.dfg = dfgOf(s.NdV, s.roughness);
    s.energy = vec3_splat(1.0);
    s.occlusion = 1.0;
    s.coat = 0.0;
    s.coatRoughness = 1.0;
    s.sheen = vec3_splat(0.0);
    s.sheenRoughness = 1.0;
    s.wrap = vec3_splat(0.3);
    s.diffuse = vec3_splat(1.0);

    Light direct = lightReaching(s, v_curClip, gl_FragCoord.xy, 1.0);
    vec3 lit = direct.diffuse + irradianceFrom(vec3(0.0, 1.0, 0.0));
    float sunwards = square(square(saturate(dot(view, -u_sunDirection.xyz))));
    float raised = saturate(v_tangent.z / max(u_waterStyle.w, 0.01));
    vec3 scattered = u_waterColor.rgb * lit * (1.0 + sunwards * raised * 3.0);

    bool hasBehind = u_viewStyle.y > 0.5;
    vec3 strongest = u_waterColor.rgb / max(max(u_waterColor.r, max(u_waterColor.g, u_waterColor.b)), 1e-3);
    vec3 dimming = (0.69 - log(max(strongest, vec3_splat(0.03))) * 0.8) / u_waterColor.w;
    float stretch = range / max(here, 1e-3);
    vec4 straight = hasBehind ? seenBehind(screenUv) : vec4(0.0, 0.0, 0.0, 6.0e4);
    float thickness = max(straight.a - here, 0.0) * stretch;
    float depth = thickness * abs(view.y);

    vec3 lean = mul(u_worldToView, vec4(facing - s.flatNormal, 0.0)).xyz;
    vec2 aside = vec2(lean.x, -screenUpwards() * lean.y) * (BENDING * min(thickness, 3.0) / max(here, 1.0));
    aside *= min(1.0, MOST_BENT / max(length(aside), 1e-5));
    aside *= step(abs(screenUv + aside - 0.5), vec2_splat(0.5));
    vec4 bent = hasBehind ? seenBehind(screenUv + aside) : straight;
    if (bent.a < here)
        bent = straight;
    float path = isBelow ? range : max(bent.a - here, 0.0) * stretch;

    float mirror = s.dfg.x * WATER_F0 + s.dfg.y;
    vec3 R = reflect(-view, facing);
    R.y = isBelow ? -abs(R.y) : abs(R.y);
    vec3 reflected;
    if (isBelow)
    {
        mirror = smoothstep(WHOLLY_REFLECTED + 0.12, WHOLLY_REFLECTED - 0.04, s.NdV);
        reflected = scattered;
        path = 0.0;
    }
    else
    {
        reflected = radianceFrom(R, s.roughness);
        vec4 room = roomSeen(s.position, R, s.roughness);
        reflected = reflected * (1.0 - room.a) + room.rgb;
        if (hasBehind)
        {
            vec4 mirrored = mirroredOnScreen(v_position + facing * 0.02, R, gl_FragCoord.xy);
            reflected = mix(reflected, mirrored.rgb, mirrored.a);
        }
    }

    vec3 clear = exp(-dimming * path * (1.0 + abs(view.y)));
    float foam = isBelow ? 0.0 : foamAt(drifted, time, depth, v_tangent.w);
    float open = (1.0 - mirror) * (1.0 - foam);
    float covered = hasBehind ? saturate(thickness * 9.0) : 1.0;
    vec3 surface = scattered * (1.0 - clear) * open + reflected * mirror * (1.0 - foam) + direct.specular * (1.0 - foam) +
                   lit * (0.72 * foam);
    vec3 through = bent.rgb * clear * open;

    vec4 fog = fogAt(v_curClip.xy / v_curClip.w, v_curClip.w);
    float hidden = 1.0 - dot(clear, vec3_splat(0.3333)) * open;
    vec3 color = surface * fog.a + fog.rgb * hidden + through;
    color = mix(straight.rgb, color, covered);
    gl_FragColor = vec4(min(color, vec3_splat(32000.0)), hasBehind ? 1.0 : saturate(0.75 + mirror));
}
