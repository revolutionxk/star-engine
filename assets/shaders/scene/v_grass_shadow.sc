$input a_position, a_normal, a_tangent, a_texcoord0, i_data0, i_data1, i_data2, i_data3
$output v_texcoord0, v_object, v_color0

#include <bgfx_shader.sh>
#include <star/grass.sh>
#include <star/pass/grass_vertex.sh>

void main()
{
    Blade blade = bladeAt(a_position, a_normal, a_texcoord0, a_tangent, i_data3.x, i_data0, i_data1, i_data2);
    gl_Position = mul(u_viewProj, vec4(blade.position, 1.0));
    v_texcoord0 = a_texcoord0;
    v_object = vec4(i_data3.x, 0.0, 0.0, 0.0);
    v_color0 = vec4_splat(0.0);
}
