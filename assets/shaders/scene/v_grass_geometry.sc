$input a_position, a_normal, a_tangent, a_texcoord0, i_data0, i_data1, i_data2, i_data3
$output v_position, v_normal, v_tangent, v_texcoord0, v_object, v_curClip, v_prevClip

#include <bgfx_shader.sh>
#define TOWARDS_THE_EYE 0.0
#define TRIMMED 0.08
#include <star/grass.sh>
#include <star/pass/grass_vertex.sh>

void main()
{
    Blade blade = bladeAt(a_position, a_normal, a_texcoord0, a_tangent, i_data3.x, i_data0, i_data1, i_data2);
    gl_Position = mul(u_viewProj, vec4(mix(blade.position, u_eye.xyz, max(u_viewMode.y, TOWARDS_THE_EYE)), 1.0));
    v_position = blade.position;
    v_normal = blade.normal;
    v_tangent = vec4(blade.color, blade.occlusion);
    v_texcoord0 = vec2(blade.away, a_position.y);
    v_object = vec4(i_data3.x, 0.0, 0.0, 0.0);
    v_curClip = mul(u_viewProjNow, vec4(blade.position, 1.0));
    v_prevClip = mul(u_viewProjBefore, vec4(blade.before, 1.0));
}
