$input v_texcoord0

#include <bgfx_shader.sh>
#include <star/panorama.sh>
#include "sky_scattering.sh"

uniform vec4 u_skyView;

void main()
{
    vec3 dir = equirectUVToDir(v_texcoord0);
    float viewSun = clamp(dot(dir, u_skySunDir.xyz), -1.0, 1.0);
    gl_FragColor = vec4(skyRadiance(u_skyView.x, dir.y, u_skySunDir.y, viewSun), 1.0);
}
