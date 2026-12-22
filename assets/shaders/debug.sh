#ifndef __DEBUG_SH__
#define __DEBUG_SH__

SAMPLER2D(s_exposure, 0);

uniform vec4 u_debugParams;

vec3 beforeExposure(vec3 color)
{
    float exposure = u_debugParams.x;
    if (u_debugParams.y > 0.5)
        exposure *= texture2DLod(s_exposure, vec2(0.5, 0.5), 0.0).g;
    return color / max(exposure, 1e-5);
}

#endif
