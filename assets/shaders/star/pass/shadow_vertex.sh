#include "vertex.sh"

void main()
{
    Shape shape;
    shape.position = a_position;
    shape.normal = a_normal;
    shape.tangent = a_normal;
    if (i_data3.z > 0.0)
        shape = deformed(i_data3.z, int(gl_VertexID), a_indices, a_weight, a_position, a_normal, a_normal);
    Vertex now = vertexAt(shape.position, shape.normal, a_texcoord0, u_time.x);
    gl_Position = mul(u_viewProj, vec4(placed(i_data0, i_data1, i_data2, now.position), 1.0));
    if (i_data3.y > 0.5)
    {
#if BGFX_SHADER_LANGUAGE_GLSL
        gl_Position.z = max(gl_Position.z, -gl_Position.w);
#else
        gl_Position.z = max(gl_Position.z, 0.0);
#endif
    }
    v_texcoord0 = now.uv;
    v_object = vec4(i_data3.x, 0.0, 0.0, 0.0);
    v_color0 = now.custom;
}
