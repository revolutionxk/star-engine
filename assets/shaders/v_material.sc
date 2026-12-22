$input a_position, a_normal, a_tangent, a_texcoord0, i_data0
$output v_position, v_normal, v_tangent, v_texcoord0, v_object, v_curClip, v_prevClip

#include <bgfx_shader.sh>
#include "scene.sh"

void main()
{
    float object = i_data0.x;
    vec3 rowX = objectTexel(object, 0).xyz;
    vec3 rowY = objectTexel(object, 1).xyz;
    vec3 rowZ = objectTexel(object, 2).xyz;
    float handedness = dot(rowX, cross(rowY, rowZ)) < 0.0 ? -1.0 : 1.0;

    vec3 world = placed(object, 0, a_position);
    gl_Position = mul(u_viewProj, vec4(world, 1.0));

    v_position = world;
    v_normal = handedness * vec3(dot(cross(rowY, rowZ), a_normal),
                                 dot(cross(rowZ, rowX), a_normal),
                                 dot(cross(rowX, rowY), a_normal));
    v_tangent = vec4(dot(rowX, a_tangent.xyz), dot(rowY, a_tangent.xyz), dot(rowZ, a_tangent.xyz),
                     a_tangent.w * handedness);
    v_normal = normalize(v_normal);
    v_texcoord0 = a_texcoord0;
    v_object = object;
    v_curClip = mul(u_viewProjNow, vec4(world, 1.0));
    v_prevClip = mul(u_viewProjBefore, vec4(placed(object, 3, a_position), 1.0));
}
