#ifndef STAR_VERTEX_SH
#define STAR_VERTEX_SH

vec3 placed(vec4 rowX, vec4 rowY, vec4 rowZ, vec3 position)
{
    vec4 at = vec4(position, 1.0);
    return vec3(dot(rowX, at), dot(rowY, at), dot(rowZ, at));
}

struct Skin
{
    vec4 rowX;
    vec4 rowY;
    vec4 rowZ;
};

void addJoint(inout Skin skin, float first, float joint, float weight)
{
    int texel = int(first) + int(joint * 32767.0 + 0.5) * 3;
    skin.rowX += tableTexel(texel) * weight;
    skin.rowY += tableTexel(texel + 1) * weight;
    skin.rowZ += tableTexel(texel + 2) * weight;
}

Skin skinAt(float first, vec4 joints, vec4 weights)
{
    Skin skin;
    skin.rowX = vec4_splat(0.0);
    skin.rowY = vec4_splat(0.0);
    skin.rowZ = vec4_splat(0.0);
    addJoint(skin, first, joints.x, weights.x);
    addJoint(skin, first, joints.y, weights.y);
    addJoint(skin, first, joints.z, weights.z);
    addJoint(skin, first, joints.w, weights.w);
    return skin;
}

vec3 turned(Skin skin, vec3 direction)
{
    return vec3(dot(skin.rowX.xyz, direction), dot(skin.rowY.xyz, direction), dot(skin.rowZ.xyz, direction));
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
