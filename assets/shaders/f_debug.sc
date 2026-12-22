$input v_color0

#include <bgfx_shader.sh>
#include "debug.sh"

void main()
{
    gl_FragColor = vec4(beforeExposure(v_color0.rgb), v_color0.a);
}
