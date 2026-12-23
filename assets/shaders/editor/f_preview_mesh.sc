$input v_normal

#include <bgfx_shader.sh>

void main()
{
    vec3 normal = normalize(v_normal);
    float light = saturate(dot(normal, normalize(vec3(-0.45, 0.75, 0.6))));
    gl_FragColor = vec4(vec3(0.62, 0.66, 0.74) * (0.3 + 0.7 * light), 1.0);
}
