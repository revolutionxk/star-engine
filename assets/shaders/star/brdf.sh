#ifndef STAR_BRDF_SH
#define STAR_BRDF_SH

struct Surface
{
    vec3 position;
    vec3 view;
    vec3 normal;
    vec3 flatNormal;
    vec3 diffuse;
    vec3 f0;
    vec3 energy;
    vec2 dfg;
    float NdV;
    float roughness;
    float a2;
    float occlusion;
    float coat;
    float coatRoughness;
};

struct Light
{
    vec3 diffuse;
    vec3 specular;
};

float square(float x)
{
    return x * x;
}

float fifth(float x)
{
    return square(square(x)) * x;
}

float D_GGX(float NdH, float a2)
{
    float f = (NdH * a2 - NdH) * NdH + 1.0;
    return a2 / (f * f);
}

float V_SmithGGX(float NdV, float NdL, float a2)
{
    float view = NdL * sqrt((NdV - a2 * NdV) * NdV + a2);
    float light = NdV * sqrt((NdL - a2 * NdL) * NdL + a2);
    return 0.5 / max(view + light, 1e-5);
}

float V_Kelemen(float LdH)
{
    return 0.25 / max(LdH * LdH, 1e-4);
}

vec3 F_Schlick(float LdH, vec3 f0)
{
    float edge = fifth(1.0 - LdH);
    return f0 * (1.0 - edge) + vec3_splat(saturate(50.0 * f0.g) * edge);
}

float filteredA2(vec3 normal, float roughness)
{
    vec3 across = dFdx(normal);
    vec3 down = dFdy(normal);
    float spread = min(0.3 * (dot(across, across) + dot(down, down)), 0.1);
    return min(square(square(roughness)) + spread, 1.0);
}

void addLight(inout Light sum, Surface s, vec3 L, vec3 highlight, vec3 radiance)
{
    float NdL = saturate(dot(s.normal, L));
    vec3 H = normalize(s.view + highlight);
    float NdH = saturate(dot(s.normal, H));
    float LdH = saturate(dot(highlight, H));
    float NdS = saturate(dot(s.normal, highlight));

    vec3 F = F_Schlick(LdH, s.f0);
    float lobe = D_GGX(NdH, s.a2) * V_SmithGGX(s.NdV, max(NdS, 1e-3), s.a2);
    vec3 specular = F * s.energy * (lobe * NdS);
    float under = 1.0;

    if (s.coat > 0.0)
    {
        float coatNdL = saturate(dot(s.flatNormal, highlight));
        float coatNdH = saturate(dot(s.flatNormal, H));
        float coatF = (0.04 + 0.96 * fifth(1.0 - LdH)) * s.coat;
        float coatA2 = square(square(s.coatRoughness));
        under = 1.0 - coatF;
        specular = specular * under + vec3_splat(D_GGX(coatNdH, coatA2) * V_Kelemen(LdH) * coatF * coatNdL);
    }

    sum.diffuse += s.diffuse * radiance * (NdL * under);
    sum.specular += min(specular, vec3_splat(512.0)) * radiance;
}

#endif
