$input a_position, a_normal
$output v_normal

#include <bgfx_shader.sh>

uniform vec4 u_previewUnscale;

void main()
{
    gl_Position = mul(u_model[0], vec4(a_position, 1.0));
    v_normal = mul(u_model[0], vec4(a_normal, 0.0)).xyz * u_previewUnscale.xyz;
}
