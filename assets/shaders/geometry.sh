#include <bgfx_shader.sh>
#include "surface.sh"

void main()
{
#ifdef MASKED
    float cutoff = objectTexel(v_object, 8).w;
    if (texture2D(s_albedo, v_texcoord0).a * objectTexel(v_object, 6).a < cutoff)
        discard;
#endif

    vec4 factors = objectTexel(v_object, 7);
    vec3 N = normalOf(v_normal, v_tangent, v_texcoord0, factors.z, objectTexel(v_object, 9).w, u_eye.xyz - v_position);
    vec2 now = v_curClip.xy / v_curClip.w;
    vec2 before = v_prevClip.xy / v_prevClip.w;

    gl_FragData[0] = vec4(encodeNormal(N), metalRoughOf(factors, v_texcoord0).y, 1.0);
    gl_FragData[1] = vec4((now - before) * 0.5, 0.0, 0.0);
}
