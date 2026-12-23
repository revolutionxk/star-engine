$input v_texcoord0, v_color0, v_object, v_curClip, v_prevClip

#include <bgfx_shader.sh>
#include <star/view.sh>

#define SPRITE_SOFT 0
#define SPRITE_SMOKE 1
#define SPRITE_SPARK 2
#define SPRITE_RING 3
#define SPRITE_FLAKE 4

SAMPLER2D(s_sprite, 4);
SAMPLER2D(s_halfDepth, 15);

uniform vec4 u_particleSheet;

float grain(vec2 cell)
{
    return fract(sin(dot(cell, vec2(127.1, 311.7))) * 43758.5453);
}

float clouds(vec2 place)
{
    vec2 cell = floor(place);
    vec2 part = fract(place);
    part = part * part * (3.0 - 2.0 * part);
    return mix(mix(grain(cell), grain(cell + vec2(1.0, 0.0)), part.x),
               mix(grain(cell + vec2(0.0, 1.0)), grain(cell + vec2(1.0, 1.0)), part.x), part.y);
}

float billows(vec2 place)
{
    float sum = clouds(place) * 0.55 + clouds(place * 2.1 + 17.0) * 0.28;
    return quality() >= QUALITY_HIGH ? sum + clouds(place * 4.3 + 31.0) * 0.17 : sum * 1.2;
}

vec4 picture(vec2 uv, float frame)
{
    float which = floor(mod(frame, u_particleSheet.x * u_particleSheet.y));
    vec2 cell = vec2(mod(which, u_particleSheet.x), floor(which / u_particleSheet.x));
    return texture2D(s_sprite, (cell + vec2(uv.x, 1.0 - uv.y)) / u_particleSheet.xy);
}

void main()
{
    vec2 at = v_texcoord0 * 2.0 - 1.0;
    float away = length(at);
    float seed = v_object.x;
    float share = v_object.y;
    int kind = int(v_object.z + 0.5);
    vec4 color = v_color0;

    float mask = 1.0;
    if (v_prevClip.w > 0.5)
    {
        float frames = u_particleSheet.x * u_particleSheet.y;
        vec4 now = picture(v_texcoord0, min(v_object.w, u_particleSheet.z > 0.0 ? v_object.w : frames - 1.0));
        if (frames > 1.5)
            now = mix(now, picture(v_texcoord0, u_particleSheet.z > 0.0 ? v_object.w + 1.0 : min(v_object.w + 1.0, frames - 1.0)), fract(v_object.w));
        color.rgb *= now.rgb;
        mask = now.a;
    }
    else if (away >= 1.0)
        discard;
    else if (kind == SPRITE_SOFT)
        mask = pow(1.0 - away, 1.6);
    else if (kind == SPRITE_SMOKE)
    {
        vec2 drift = vec2(seed * 57.0, seed * 131.0 + share * 0.6);
        float thick = billows(at * 1.7 + drift);
        mask = smoothstep(0.0, 0.75, (1.0 - away * away) * (0.35 + thick) - 0.12);
        color.rgb *= 0.72 + 0.5 * billows(at * 1.7 + drift + vec2(0.18, 0.22));
    }
    else if (kind == SPRITE_SPARK)
        mask = pow(max(1.0 - abs(at.x), 0.0), 3.0) * (1.0 - at.y * at.y) * (1.0 - away);
    else if (kind == SPRITE_RING)
        mask = smoothstep(0.0, 0.12, 1.0 - away) * smoothstep(0.55, 0.92, away);
    else if (kind == SPRITE_FLAKE)
        mask = smoothstep(0.0, 0.25, 1.0 - away);
    else
        mask = pow(max(1.0 - away, 0.0), 2.0) + 0.9 * pow(max(1.0 - abs(at.x * at.y) * 24.0, 0.0), 4.0) * pow(1.0 - away, 1.4);

    if (v_prevClip.z > 0.0)
    {
        float holes = billows(at * 2.3 + vec2(seed * 91.0, seed * 37.0));
        float gone = share * v_prevClip.z * 1.15;
        mask *= smoothstep(gone - 0.12, gone + 0.12, holes);
    }

    if (v_prevClip.y > 0.0)
    {
        float seen = texture2DLod(s_halfDepth, gl_FragCoord.xy * u_screen.zw, 0.0).x;
        mask *= saturate((seen - v_curClip.w) / v_prevClip.y);
    }

    float alpha = saturate(color.a * mask);
    if (alpha <= 0.002)
        discard;
    gl_FragColor = vec4(min(color.rgb * alpha, vec3_splat(32000.0)), alpha * (1.0 - v_prevClip.x));
}
