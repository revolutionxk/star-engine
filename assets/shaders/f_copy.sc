$input v_texcoord0

#include <bgfx_shader.sh>

SAMPLER2D(s_src, 0);

void main()
{
    gl_FragColor = texture2DLod(s_src, v_texcoord0, 0.0);
}
