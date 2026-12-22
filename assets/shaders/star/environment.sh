#ifndef STAR_ENVIRONMENT_SH
#define STAR_ENVIRONMENT_SH

#include "panorama.sh"

uniform vec4 u_ambientSky;
uniform vec4 u_ambientGround;
uniform vec4 u_environment;

SAMPLER2D(s_environment, 7);
SAMPLER2D(s_dfg, 8);

vec3 environmentStrip(vec2 uv, float strip)
{
    float inside = clamp(uv.y, u_environment.w, 1.0 - u_environment.w);
    return texture2DLod(s_environment, vec2(uv.x, (strip + inside) * u_environment.z), 0.0).rgb;
}

vec3 hemisphere(vec3 dir)
{
    return mix(u_ambientGround.rgb, u_ambientSky.rgb, dir.y * 0.5 + 0.5);
}

vec3 irradianceFrom(vec3 normal)
{
    if (u_environment.x <= 0.0)
        return hemisphere(normal);
    return environmentStrip(dirToEquirectUV(normal), u_environment.y) * u_environment.x;
}

vec3 stripRadiance(vec3 dir, float roughness, float first)
{
    float level = roughness * (u_environment.y - 1.0);
    float low = floor(level);
    vec2 uv = dirToEquirectUV(dir);
    vec3 sharp = environmentStrip(uv, first + low);
    vec3 soft = environmentStrip(uv, first + min(low + 1.0, u_environment.y - 1.0));
    return mix(sharp, soft, level - low);
}

vec3 radianceFrom(vec3 dir, float roughness)
{
    if (u_environment.x <= 0.0)
        return hemisphere(dir);
    return stripRadiance(dir, roughness, 0.0) * u_environment.x;
}

vec2 dfgOf(float NdV, float roughness)
{
    return texture2DLod(s_dfg, clamp(vec2(NdV, roughness), 0.002, 0.998), 0.0).xy;
}

float specularOcclusion(float NdV, float occlusion, float roughness)
{
    return saturate(pow(NdV + occlusion, exp2(-16.0 * roughness * roughness - 1.0)) - 1.0 + occlusion);
}

vec3 bouncedOcclusion(float occlusion, vec3 albedo)
{
    vec3 a = 2.0404 * albedo - 0.3324;
    vec3 b = -4.7951 * albedo + 0.6417;
    vec3 c = 2.7552 * albedo + 0.6903;
    return max(vec3_splat(occlusion), ((occlusion * a + b) * occlusion + c) * occlusion);
}

#endif
