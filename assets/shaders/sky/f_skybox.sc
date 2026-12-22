$input v_worldDir

#include <bgfx_shader.sh>
#include <star/panorama.sh>

SAMPLER2D(s_envMap, 0);

uniform vec4 u_skyboxParams;

void main()
{
    vec2 uv = dirToEquirectUV(normalize(v_worldDir));
    gl_FragColor = vec4(texture2DLod(s_envMap, uv, 0.0).rgb * u_skyboxParams.x, 0.0);
}
