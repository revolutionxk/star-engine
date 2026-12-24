$input v_texcoord0

#include <bgfx_shader.sh>
#include <star/view.sh>

SAMPLER2D(s_src, 0);
SAMPLER2D(s_depth, 1);

#define FARTHEST 60000.0

void main()
{
    float depth = texture2DLod(s_depth, v_texcoord0, 0.0).x;
    gl_FragColor = vec4(texture2DLod(s_src, v_texcoord0, 0.0).rgb, depth >= 1.0 ? FARTHEST : min(linearDepth(depth), FARTHEST));
}
