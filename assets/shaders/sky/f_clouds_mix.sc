$input v_texcoord0

#include <bgfx_shader.sh>
#include <star/view.sh>

SAMPLER2D(s_cloudsNow, 2);

void main()
{
    gl_FragColor = texture2DLod(s_cloudsNow, gl_FragCoord.xy * u_screen.zw, 0.0);
}
