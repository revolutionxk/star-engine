$input v_texcoord0

#include <bgfx_shader.sh>
#include <star/view.sh>
#include <star/panorama.sh>

SAMPLER2D(s_src, 0);

uniform vec4 u_faceRight;
uniform vec4 u_faceUp;
uniform vec4 u_faceForward;

#define BRIGHTEST 200.0

void main()
{
    vec3 way = equirectUVToDir(v_texcoord0);
    float ahead = dot(way, u_faceForward.xyz);
    vec2 side = vec2(dot(way, u_faceRight.xyz), dot(way, u_faceUp.xyz));
    if (ahead < max(abs(side.x), abs(side.y)) * 0.999)
        discard;
    vec3 color = texture2DLod(s_src, uvOf(side / ahead), 0.0).rgb;
    gl_FragColor = vec4(min(color, vec3_splat(BRIGHTEST)), 1.0);
}
