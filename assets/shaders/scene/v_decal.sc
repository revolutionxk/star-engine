$input a_position, i_data0, i_data1, i_data2, i_data3
$output v_object

#include <bgfx_shader.sh>

#define MARGIN 0.51

void main()
{
    vec4 corner = vec4(sign(a_position) * MARGIN, 1.0);
    vec3 world = vec3(dot(i_data0, corner), dot(i_data1, corner), dot(i_data2, corner));
    gl_Position = mul(u_viewProj, vec4(world, 1.0));
#if BGFX_SHADER_LANGUAGE_GLSL
    gl_Position.z = clamp(gl_Position.z, -gl_Position.w, gl_Position.w);
#else
    gl_Position.z = clamp(gl_Position.z, 0.0, gl_Position.w);
#endif
    v_object = i_data3;
}
