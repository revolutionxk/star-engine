#include "evaluate.sh"

void main()
{
    Material material = materialAt(PIXEL);
#ifdef MASKED
    if (material.opacity < objectTexel(v_object.x, 5).w)
        discard;
#endif

    float reflects = material.metallic > 0.5 || material.roughness < 0.3 ? 1.0 : 0.0;
    vec2 now = v_curClip.xy / v_curClip.w;
    vec2 before = v_prevClip.xy / v_prevClip.w;
    gl_FragData[0] = vec4(encodeNormal(material.normal), material.roughness, reflects);
    gl_FragData[1] = vec4((now - before) * 0.5, 0.0, 0.0);
}
