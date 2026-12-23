$input a_position, a_indices, a_weight, i_data0, i_data1, i_data2, i_data3
$output v_object

#include <bgfx_shader.sh>
#include <star/material.sh>
#include <star/pass/vertex.sh>

void main()
{
    vec3 position = a_position;
    if (i_data3.z > 0.0)
    {
        Skin skin = skinAt(i_data3.z, a_indices, a_weight);
        position = placed(skin.rowX, skin.rowY, skin.rowZ, a_position);
    }
    gl_Position = mul(u_viewProj, vec4(placed(i_data0, i_data1, i_data2, position), 1.0));
    v_object = i_data3.x;
}
