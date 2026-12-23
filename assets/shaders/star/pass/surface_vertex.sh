#include "vertex.sh"

void main()
{
    float object = i_data3.x;
    vec3 rowX = i_data0.xyz;
    vec3 rowY = i_data1.xyz;
    vec3 rowZ = i_data2.xyz;
    float handedness = dot(rowX, cross(rowY, rowZ)) < 0.0 ? -1.0 : 1.0;

    Shape shape;
    shape.position = a_position;
    shape.normal = a_normal;
    shape.tangent = a_tangent.xyz;
    Shape shapeBefore = shape;
    if (i_data3.z > 0.0)
    {
        int index = int(gl_VertexID);
        shape = deformed(i_data3.z, index, a_indices, a_weight, a_position, a_normal, a_tangent.xyz);
        shapeBefore = deformed(i_data3.w, index, a_indices, a_weight, a_position, a_normal, a_tangent.xyz);
    }

    Vertex now = vertexAt(shape.position, shape.normal, a_texcoord0, u_time.x);
    vec3 world = placed(i_data0, i_data1, i_data2, now.position);
    gl_Position = mul(u_viewProj, vec4(mix(world, u_eye.xyz, u_viewMode.y), 1.0));

    v_position = world;
    v_normal = normalize(handedness * vec3(dot(cross(rowY, rowZ), now.normal),
                                           dot(cross(rowZ, rowX), now.normal),
                                           dot(cross(rowX, rowY), now.normal)));
    v_tangent = vec4(dot(rowX, shape.tangent), dot(rowY, shape.tangent), dot(rowZ, shape.tangent), a_tangent.w * handedness);
    v_texcoord0 = now.uv;
    v_object = vec4(object, 0.0, 0.0, 0.0);
    v_curClip = mul(u_viewProjNow, vec4(world, 1.0));

    vec3 before = shapeBefore.position;
#ifdef HAS_VERTEX
    before = vertexAt(shapeBefore.position, shapeBefore.normal, a_texcoord0, u_time.y).position;
#endif
    vec3 worldBefore = placed(objectTexel(object, 0), objectTexel(object, 1), objectTexel(object, 2), before);
    v_prevClip = mul(u_viewProjBefore, vec4(worldBefore, 1.0));
#ifdef HAS_CUSTOM
    v_color0 = now.custom;
#endif
}
