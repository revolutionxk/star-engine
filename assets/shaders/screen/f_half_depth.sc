$input v_texcoord0

#include <bgfx_shader.sh>
#include <star/view.sh>

SAMPLER2D(s_depth, 0);

void main()
{
    float depth = texelFetch(s_depth, ivec2(gl_FragCoord.xy) * 2, 0).x;
    gl_FragColor = vec4(depth >= 1.0 ? 1e6 : linearDepth(depth), 0.0, 0.0, 1.0);
}
