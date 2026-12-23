$input v_texcoord0

#include <bgfx_shader.sh>
#include <star/motion.sh>

SAMPLER2D(s_velocity, 0);
SAMPLER2D(s_depth, 1);

uniform vec4 u_motion;
uniform vec4 u_motionTiles;

#define TAPS 8

void main()
{
    vec2 corner = (gl_FragCoord.xy - 0.5) * u_motionTiles.xy;
    vec2 fastest = vec2_splat(0.0);
    float most = 0.0;
    for (int y = 0; y < TAPS; ++y)
        for (int x = 0; x < TAPS; ++x)
        {
            vec2 uv = min(corner + (vec2(x, y) + 0.5) / float(TAPS) * u_motionTiles.xy, vec2_splat(0.9999));
            vec2 moved = texture2DLod(s_depth, uv, 0.0).x < 1.0 ? texture2DLod(s_velocity, uv, 0.0).xy : skyMoved(uv);
            float speed = dot(moved * u_screen.xy, moved * u_screen.xy);
            if (speed > most)
            {
                most = speed;
                fastest = moved;
            }
        }
    vec2 across = acrossScreen(fastest) * u_motion.x;
    float pixels = length(across * u_screen.xy);
    gl_FragColor = vec4(across * min(1.0, u_motion.y / max(pixels, 1e-4)), 0.0, 1.0);
}
