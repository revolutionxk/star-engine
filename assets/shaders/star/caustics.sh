#ifndef STAR_CAUSTICS_SH
#define STAR_CAUSTICS_SH

uniform vec4 u_waterArea;
uniform vec4 u_waterLevel;

float focusedLight(vec2 place, float time)
{
    vec2 start = mod(place * 2.1, vec2_splat(6.2831853)) - 250.0;
    vec2 at = start;
    float sum = 1.0;
    for (int i = 0; i < 4; ++i)
    {
        float moment = time * (1.0 - 3.5 / float(i + 1));
        at = start + vec2(cos(moment - at.x) + sin(moment + at.y), sin(moment - at.y) + cos(moment + at.x));
        sum += 1.0 / length(vec2(start.x / (sin(at.x + moment) * 200.0), start.y / (cos(at.y + moment) * 200.0)));
    }
    float light = 1.17 - pow(sum * 0.25, 1.4);
    light = light * light;
    light = light * light;
    return light * light;
}

float underWater(vec3 position, vec3 sun)
{
    float depth = u_waterLevel.x - position.y;
    vec2 aside = abs(position.xz - u_waterArea.xy) - u_waterArea.zw;
    if (u_waterLevel.y <= 0.0 || depth <= 0.0 || max(aside.x, aside.y) > 0.0)
        return 1.0;
    float reached = exp(-depth * u_waterLevel.y * 0.5);
    if (quality() < QUALITY_MEDIUM)
        return reached;
    vec2 surface = position.xz + sun.xz * (depth / max(sun.y, 0.25));
    float shown = smoothstep(0.0, 0.35, depth) * exp(-depth * 0.16) * u_waterLevel.w;
    float pattern = focusedLight(surface, u_waterLevel.z * 0.55);
    return reached * mix(1.0, 0.55 + min(pattern, 4.0) * 1.5, shown);
}

#endif
