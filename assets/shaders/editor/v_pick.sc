$input a_position, a_indices, a_weight, i_data0, i_data1, i_data2, i_data3
$output v_object

#include <bgfx_shader.sh>
#include <star/material.sh>
#include <star/pass/vertex.sh>

void main()
{
    vec3 position = a_position;
    if (i_data3.z > 0.0)
        position = deformed(i_data3.z, int(gl_VertexID), a_indices, a_weight, a_position, a_position, a_position).position;
    gl_Position = mul(u_viewProj, vec4(placed(i_data0, i_data1, i_data2, position), 1.0));
    v_object = vec4(i_data3.x, 0.0, 0.0, 0.0);
}
