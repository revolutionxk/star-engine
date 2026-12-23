$input v_color0, v_texcoord0

#include <bgfx_shader.sh>
#include "ui/ui_picture.sh"

void main()
{
    gl_FragColor = pictureAt(v_texcoord0, gl_FragCoord.xy) * v_color0;
}
