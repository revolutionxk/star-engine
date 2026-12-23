$input a_position, a_color0
$output v_color0

#include <bgfx_shader.sh>
#include "debug_place.sh"

void main()
{
    gl_Position = placedInFront(a_position);
    v_color0 = a_color0;
}
