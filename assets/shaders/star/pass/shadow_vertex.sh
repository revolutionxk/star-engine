#include "vertex.sh"

void main()
{
    vec3 position = a_position;
    vec3 normal = a_normal;
    if (i_data3.z > 0.0)
    {
        Skin skin = skinAt(i_data3.z, a_indices, a_weight);
        position = placed(skin.rowX, skin.rowY, skin.rowZ, a_position);
        normal = normalize(turned(skin, a_normal));
    }
    Vertex now = vertexAt(position, normal, a_texcoord0, u_time.x);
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
