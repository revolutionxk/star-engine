$input v_texcoord0

#include <bgfx_shader.sh>
#include "sky_scattering.sh"

uniform vec4 u_skyView;

void main()
{
    vec2 uv = uvFromTexelCenters(v_texcoord0, SKY_VIEW_SIZE);
    float height = u_skyView.x;

    float horizon = acos(horizonCos(height));
    float side = abs(uv.y * 2.0 - 1.0);
    float viewAngle = uv.y < 0.5 ? horizon * (1.0 - side * side) : mix(horizon, AIR_PI, side * side);

    float viewMu = cos(viewAngle);
    float sunMu = u_skySunDir.y;
    float azimuthCos = 1.0 - 2.0 * uv.x * uv.x;
    float viewSun = viewMu * sunMu + sin(viewAngle) * sqrt(saturate(1.0 - sunMu * sunMu)) * azimuthCos;

    gl_FragColor = vec4(skyRadiance(height, viewMu, sunMu, clamp(viewSun, -1.0, 1.0)), 1.0);
}
