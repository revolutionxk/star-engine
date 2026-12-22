#include <bgfx_compute.sh>
#include <star/fog.sh>

SAMPLER3D(s_fogLit, 0);
IMAGE3D_WO(i_fogSum, rgba16f, 1);

NUM_THREADS(8, 8, 1)
void main()
{
    ivec2 column = ivec2(gl_GlobalInvocationID.xy);
    vec2 uv = (vec2(column) + 0.5) / u_fogSize.xy;
    float stretch = length(vec3((uv * 2.0 - 1.0) * u_lens.xy, 1.0));

    vec3 sum = vec3_splat(0.0);
    float through = 1.0;
    float start = 0.0;
    for (int slice = 0; slice < int(u_fogSize.z); ++slice)
    {
        float end = fogDistance((float(slice) + 1.0) / u_fogSize.z);
        vec4 lit = texture3DLod(s_fogLit, vec3(uv, (float(slice) + 0.5) / u_fogSize.z), 0.0);
        float extinction = max(lit.a, 1e-6);
        float passed = exp(-extinction * (end - start) * stretch);
        sum += through * (lit.rgb - lit.rgb * passed) / extinction;
        through *= passed;
        start = end;
        imageStore(i_fogSum, ivec3(column, slice), vec4(sum, through));
    }
}
