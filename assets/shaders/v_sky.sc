$input a_position
$output v_worldDir

#include <bgfx_shader.sh>

void main()
{
    vec4 onFarPlane = mul(u_invProj, vec4(a_position.xy, 1.0, 1.0));
    v_worldDir = mul(u_invView, vec4(onFarPlane.xyz / onFarPlane.w, 0.0)).xyz;
    gl_Position = vec4(a_position.xy, 1.0, 1.0);
}
