$input v_texcoord0

#include <bgfx_shader.sh>
#include <star/view.sh>

SAMPLER2D(s_tiles, 0);

uniform vec4 u_motionTiles;

void main()
{
    vec2 fastest = vec2_splat(0.0);
    float most = 0.0;
    for (int y = -1; y <= 1; ++y)
        for (int x = -1; x <= 1; ++x)
        {
            vec2 moved = texture2DLod(s_tiles, (gl_FragCoord.xy + vec2(x, y)) * u_motionTiles.xy, 0.0).xy;
            float speed = dot(moved * u_screen.xy, moved * u_screen.xy);
            if (speed > most)
            {
                most = speed;
                fastest = moved;
            }
        }
    gl_FragColor = vec4(fastest, 0.0, 1.0);
}
