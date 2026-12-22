#include "vertex.sh"

void main()
{
    Vertex now = vertexAt(a_position, a_normal, a_texcoord0, u_time.x);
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
    v_object = i_data3.x;
    v_color0 = now.custom;
}
