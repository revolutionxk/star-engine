#ifndef STAR_FOCUS_SH
#define STAR_FOCUS_SH

#include <star/view.sh>

uniform vec4 u_focus;
uniform vec4 u_focusSize;

float blurOf(float depth)
{
    float away = depth >= 1.0 ? 1e6 : linearDepth(depth);
    return clamp(u_focus.x * (1.0 - u_focus.y / max(away, 1e-3)), -u_focus.z, u_focus.z);
}

#endif
