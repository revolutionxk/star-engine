$input v_texcoord0

#include <bgfx_shader.sh>
#include "shaderlib.sh"

SAMPLER2D(s_hdr, 0);
SAMPLER2D(s_depth, 1);
SAMPLER2D(s_scene, 2);
SAMPLER2D(s_gbuffer, 3);

uniform mat4 u_ssrProj;
uniform mat4 u_ssrInvProj;
uniform vec4 u_ssrParams;
uniform vec4 u_ssrTexel;

#define SSR_MAX_STEPS 80

vec3 ssrViewPos(vec2 uvRaw, float d)
{
    vec4 clip = vec4(uvRaw * 2.0 - 1.0, toClipSpaceDepth(d), 1.0);
    vec4 view = mul(u_ssrInvProj, clip);
    return view.xyz / view.w;
}

float ssrViewZ(vec2 zwAtZero, vec2 zwPerDepth, float d)
{
    vec2 zw = zwAtZero + zwPerDepth * toClipSpaceDepth(d);
    return zw.x / zw.y;
}

vec2 ssrFlip(vec2 uv, float flip)
{
    return vec2(uv.x, flip > 0.5 ? 1.0 - uv.y : uv.y);
}

void main()
{
    float flip = u_ssrTexel.z;
    vec2 uvTex = v_texcoord0;
    vec2 texel = u_ssrTexel.xy;

    if (u_ssrTexel.w > 0.5) {
        vec4 scene = texture2DLod(s_scene, uvTex, 0.0);
        if (scene.a < 0.5) {
            gl_FragColor = vec4(scene.rgb, 1.0);
            return;
        }

        float roughness = texture2DLod(s_gbuffer, uvTex, 0.0).a;
        float offsScale = mix(0.75, 6.0, roughness);

        float centerDepth = texture2DLod(s_depth, uvTex, 0.0).x;
        vec3 sumC = vec3(0.0, 0.0, 0.0);
        float sumA = 0.0;
        float wsum = 0.0;
        for (int x = -2; x <= 2; ++x)
            for (int y = -2; y <= 2; ++y) {
                vec2 o = vec2(float(x), float(y)) * texel * offsScale;
                vec4 r = texture2DLod(s_hdr, uvTex + o, 0.0);
                float d = texture2DLod(s_depth, uvTex + o, 0.0).x;
                float w = exp(-abs(d - centerDepth) * 3000.0);
                sumC += r.rgb * w;
                sumA += r.a * w;
                wsum += w;
            }
        vec3 refl = sumC / max(wsum, 1e-4);
        float conf = clamp(sumA / max(wsum, 1e-4), 0.0, 1.0);
        gl_FragColor = vec4(mix(scene.rgb, refl, conf), 1.0);
        return;
    }

    if (texture2DLod(s_hdr, uvTex, 0.0).a < 0.5) {
        gl_FragColor = vec4_splat(0.0);
        return;
    }

    vec3 P = ssrViewPos(ssrFlip(uvTex, flip), texture2DLod(s_depth, uvTex, 0.0).x);

    vec4 gb = texture2DLod(s_gbuffer, uvTex, 0.0);
    vec3 N = normalize(gb.xyz * 2.0 - 1.0);
    vec3 V = normalize(P);
    if (dot(N, V) > 0.0)
        N = -N;
    vec3 R = normalize(reflect(V, N));

    float steps = min(max(u_ssrParams.z, 1.0), float(SSR_MAX_STEPS));
    float stepLen = u_ssrParams.x / steps;
    float noise = fract(sin(dot(uvTex, vec2(12.9898, 78.233))) * 43758.5453);
    float start = 0.5 + noise * 0.5;
    float maxOvershoot = max(u_ssrParams.y, stepLen * 2.0);

    vec4 clipStart = mul(u_ssrProj, vec4(P, 1.0));
    vec4 clipStep = mul(u_ssrProj, vec4(R * stepLen, 0.0));
    float zStep = R.z * stepLen;
    vec2 zwAtZero = mul(u_ssrInvProj, vec4(0.0, 0.0, 0.0, 1.0)).zw;
    vec2 zwPerDepth = mul(u_ssrInvProj, vec4(0.0, 0.0, 1.0, 0.0)).zw;

    vec4 reflection = vec4_splat(0.0);

    for (int i = 0; i < SSR_MAX_STEPS; ++i)
    {
        if (float(i) >= steps)
            break;

        float at = start + float(i);
        vec4 clip = clipStart + clipStep * at;
        vec2 uvRaw = (clip.xy / clip.w) * 0.5 + 0.5;
        if (clip.w <= 0.0 || uvRaw.x <= 0.0 || uvRaw.x >= 1.0 || uvRaw.y <= 0.0 || uvRaw.y >= 1.0)
            break;

        float depth = texture2DLod(s_depth, ssrFlip(uvRaw, flip), 0.0).x;
        float delta = ssrViewZ(zwAtZero, zwPerDepth, depth) - (P.z + zStep * at);
        if (depth >= 0.9999 || delta <= 0.0 || delta >= maxOvershoot)
            continue;

        float before = max(at - 1.0, 0.0);
        for (int j = 0; j < 6; ++j) {
            float middle = (before + at) * 0.5;
            vec4 middleClip = clipStart + clipStep * middle;
            vec2 middleRaw = (middleClip.xy / middleClip.w) * 0.5 + 0.5;
            float middleDepth = texture2DLod(s_depth, ssrFlip(middleRaw, flip), 0.0).x;
            if (ssrViewZ(zwAtZero, zwPerDepth, middleDepth) > P.z + zStep * middle) {
                at = middle;
                uvRaw = middleRaw;
            } else {
                before = middle;
            }
        }

        vec2 edge = smoothstep(0.0, 0.12, uvRaw) * smoothstep(0.0, 0.12, 1.0 - uvRaw);
        float distFade = 1.0 - smoothstep(u_ssrParams.x * 0.6, u_ssrParams.x, at * stepLen);
        reflection = vec4(texture2DLod(s_hdr, ssrFlip(uvRaw, flip), 0.0).rgb, edge.x * edge.y * distFade * u_ssrParams.w);
        break;
    }

    gl_FragColor = reflection;
}
