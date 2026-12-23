#ifndef STAR_DEBUG_PLACE_SH
#define STAR_DEBUG_PLACE_SH

#define TOWARDS_THE_EYE 0.999

vec4 placedInFront(vec3 position)
{
    vec3 seen = mul(u_modelView, vec4(position, 1.0)).xyz * TOWARDS_THE_EYE;
    return mul(u_proj, vec4(seen, 1.0));
}

#endif
