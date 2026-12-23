$input v_texcoord0

#include <bgfx_shader.sh>
#include <star/panorama.sh>
#include "sky_scattering.sh"
#include "clouds.sh"

uniform vec4 u_skyView;

void main()
{
    vec3 dir = equirectUVToDir(v_texcoord0);
    float viewSun = clamp(dot(dir, u_skySunDir.xyz), -1.0, 1.0);
    vec3 color = skyRadiance(u_skyView.x, dir.y, u_skySunDir.y, viewSun);
    if (u_cloudShape.y > 0.0 && dir.y > 0.0)
    {
        vec3 overhead = skyRadiance(u_skyView.x, 1.0, u_skySunDir.y, clamp(u_skySunDir.y, -1.0, 1.0));
        vec4 clouds = cloudsAlong(vec3_splat(0.0), dir, overhead, FURTHEST_CLOUD, int(u_cloudColor.w), int(u_cloudSunColor.w), 0.5);
        color = color * (1.0 - clouds.a) + clouds.rgb;
    }
    gl_FragColor = vec4(color, 1.0);
}
