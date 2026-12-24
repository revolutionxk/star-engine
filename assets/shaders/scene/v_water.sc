$input a_position, i_data0, i_data1, i_data2, i_data3
$output v_position, v_normal, v_tangent, v_texcoord0, v_object, v_curClip, v_prevClip

#include <bgfx_shader.sh>
#include <star/water.sh>

#define CELLS_TO_THE_EDGE 80.0
#define DETAILED 28.0

void main()
{
    vec2 center = vec2(i_data0.w, i_data2.w);
    vec2 extent = vec2(i_data0.x, i_data2.z);
    vec2 low = center - extent;
    vec2 high = center + extent;
    vec2 focus = clamp(u_eye.xz, low, high);
    vec2 along = abs(a_position.xz);
    vec2 side = max(mix(focus - low, high - focus, step(vec2_splat(0.0), a_position.xz)), vec2_splat(1e-3));
    vec2 even = min(DETAILED / side, vec2_splat(1.0));
    vec2 rest = focus + sign(a_position.xz) * side * (even * along + (1.0 - even) * along * along * along);
    vec2 gap = side * (even + 3.0 * (1.0 - even) * along * along) / CELLS_TO_THE_EDGE;

    Swell swell = swellAt(rest, max(gap.x, gap.y));
    vec3 world = vec3(rest.x, i_data1.w, rest.y) + swell.moved;
    gl_Position = mul(u_viewProj, vec4(mix(world, u_eye.xyz, u_viewMode.y), 1.0));
    v_position = world;
    v_normal = swell.normal;
    v_tangent = vec4(rest, swell.moved.y, swell.fold);
    v_texcoord0 = rest;
    v_object = vec4(i_data3.x, 0.0, 0.0, 0.0);
    v_curClip = mul(u_viewProjNow, vec4(world, 1.0));
    v_prevClip = mul(u_viewProjBefore, vec4(world, 1.0));
}
