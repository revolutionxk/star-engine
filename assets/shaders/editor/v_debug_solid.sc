$input a_position
$output v_color0

#include <bgfx_shader.sh>
#include "debug_place.sh"

uniform vec4 u_solidColor;

void main()
{
    gl_Position = placedInFront(a_position);
    v_color0 = u_solidColor;
}
