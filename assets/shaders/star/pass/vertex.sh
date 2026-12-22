#ifndef STAR_VERTEX_SH
#define STAR_VERTEX_SH

vec3 placed(vec4 rowX, vec4 rowY, vec4 rowZ, vec3 position)
{
    vec4 at = vec4(position, 1.0);
    return vec3(dot(rowX, at), dot(rowY, at), dot(rowZ, at));
}

Vertex vertexAt(vec3 position, vec3 normal, vec2 uv, float time)
{
    Vertex result;
    result.position = position;
    result.normal = normal;
    result.uv = uv;
    result.custom = vec4_splat(0.0);
    result.time = time;
#ifdef HAS_VERTEX
    vertex(result);
#endif
    return result;
}

#endif
