void main()
{
    vec3 color = colorAt(v_texcoord0);
#ifdef HAS_EFFECT
    effect(color, v_texcoord0);
#endif
#ifdef HAS_GRADE
    grade(color, v_texcoord0);
#endif
    gl_FragColor = vec4(color, 1.0);
}
