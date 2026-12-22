#ifndef STAR_OBJECTS_SH
#define STAR_OBJECTS_SH

#define TABLE_WIDTH 1024
#define OBJECT_TEXELS 7

SAMPLER2D(s_objects, 12);

ivec2 tableCell(int index)
{
    return ivec2(index % TABLE_WIDTH, index / TABLE_WIDTH);
}

vec4 objectTexel(float object, int part)
{
    return texelFetch(s_objects, tableCell(int(object) * OBJECT_TEXELS + part), 0);
}

#endif
