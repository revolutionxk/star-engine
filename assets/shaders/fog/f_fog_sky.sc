$input v_worldDir

#include <bgfx_shader.sh>
#include <star/fog.sh>

void main()
{
    vec4 fog = fogAt(ndcOf(gl_FragCoord.xy * u_screen.zw), 1e6);
    gl_FragColor = vec4(fog.rgb, 1.0 - fog.a);
}
