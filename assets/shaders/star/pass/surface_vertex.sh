#include "vertex.sh"

void main()
{
    float object = i_data3.x;
    vec3 rowX = i_data0.xyz;
    vec3 rowY = i_data1.xyz;
    vec3 rowZ = i_data2.xyz;
    float handedness = dot(rowX, cross(rowY, rowZ)) < 0.0 ? -1.0 : 1.0;

    vec3 position = a_position;
    vec3 normal = a_normal;
    vec3 tangent = a_tangent.xyz;
    vec3 before = a_position;
    vec3 normalBefore = a_normal;
    if (i_data3.z > 0.0)
    {
        Skin skin = skinAt(i_data3.z, a_indices, a_weight);
        Skin skinBefore = skinAt(i_data3.w, a_indices, a_weight);
        position = placed(skin.rowX, skin.rowY, skin.rowZ, a_position);
        normal = normalize(turned(skin, a_normal));
        tangent = turned(skin, a_tangent.xyz);
        before = placed(skinBefore.rowX, skinBefore.rowY, skinBefore.rowZ, a_position);
        normalBefore = normalize(turned(skinBefore, a_normal));
    }

    Vertex now = vertexAt(position, normal, a_texcoord0, u_time.x);
    vec3 world = placed(i_data0, i_data1, i_data2, now.position);
    gl_Position = mul(u_viewProj, vec4(world, 1.0));

    v_position = world;
    v_normal = normalize(handedness * vec3(dot(cross(rowY, rowZ), now.normal),
                                           dot(cross(rowZ, rowX), now.normal),
                                           dot(cross(rowX, rowY), now.normal)));
    v_tangent = vec4(dot(rowX, tangent), dot(rowY, tangent), dot(rowZ, tangent), a_tangent.w * handedness);
    v_texcoord0 = now.uv;
    v_object = object;
    v_curClip = mul(u_viewProjNow, vec4(world, 1.0));

#ifdef HAS_VERTEX
    before = vertexAt(before, normalBefore, a_texcoord0, u_time.y).position;
#endif
    vec3 worldBefore = placed(objectTexel(object, 0), objectTexel(object, 1), objectTexel(object, 2), before);
    v_prevClip = mul(u_viewProjBefore, vec4(worldBefore, 1.0));
#ifdef HAS_CUSTOM
    v_color0 = now.custom;
#endif
}
