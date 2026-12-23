#include "evaluate.sh"

void main()
{
    Pixel pixel;
    pixel.position = vec3_splat(0.0);
    pixel.normal = vec3(0.0, 1.0, 0.0);
    pixel.tangent = vec4(1.0, 0.0, 0.0, 1.0);
    pixel.toEye = vec3(0.0, 1.0, 0.0);
    pixel.uv = v_texcoord0;
    pixel.custom = v_color0;
    pixel.object = v_object.x;
    if (materialAt(pixel).opacity < objectTexel(v_object.x, 5).w)
        discard;
    gl_FragColor = vec4_splat(0.0);
}
