$input v_texcoord0, v_object

#include <bgfx_shader.sh>
#include "surface.sh"

void main()
{
    if (texture2D(s_albedo, v_texcoord0).a * objectTexel(v_object, 6).a < objectTexel(v_object, 8).w)
        discard;
    gl_FragColor = vec4_splat(0.0);
}
