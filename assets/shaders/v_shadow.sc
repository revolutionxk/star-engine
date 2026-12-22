$input a_position, a_texcoord0, i_data0
$output v_texcoord0, v_object

#include <bgfx_shader.sh>
#include "scene.sh"

void main()
{
    gl_Position = mul(u_viewProj, vec4(placed(i_data0.x, 0, a_position), 1.0));
    if (i_data0.y > 0.5)
    {
#if BGFX_SHADER_LANGUAGE_GLSL
        gl_Position.z = max(gl_Position.z, -gl_Position.w);
#else
        gl_Position.z = max(gl_Position.z, 0.0);
#endif
    }
    v_texcoord0 = a_texcoord0;
    v_object = i_data0.x;
}
