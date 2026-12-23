$input v_object

#include <bgfx_shader.sh>

void main()
{
    float id = v_object.x + 1.0;
    vec3 digits = floor(vec3(id, id / 256.0, id / 65536.0));
    gl_FragColor = vec4(mod(digits, vec3_splat(256.0)) / 255.0, 1.0);
}
