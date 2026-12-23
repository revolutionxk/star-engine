#ifndef STAR_OBJECTS_SH
#define STAR_OBJECTS_SH

#define TABLE_BITS 10
#define OBJECT_TEXELS 9

SAMPLER2D(s_objects, 12);

ivec2 tableCell(int index)
{
    return ivec2(index & ((1 << TABLE_BITS) - 1), index >> TABLE_BITS);
}

vec4 tableTexel(int index)
{
    return texelFetch(s_objects, tableCell(index), 0);
}

vec4 objectTexel(float object, int part)
{
    return tableTexel(int(object) * OBJECT_TEXELS + part);
}

bool receivesShadows(float object)
{
    return (int(objectTexel(object, 6).z) & 1) != 0;
}

bool receivesDecals(float object)
{
    return int(objectTexel(object, 6).z) > 1;
}

#endif
