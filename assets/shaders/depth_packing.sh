#ifndef DEPTH_PACKING_SH
#define DEPTH_PACKING_SH

vec3 packDepth(float depth)
{
    float whole = floor(min(depth, 0.9999999) * 16777216.0);
    float high = floor(whole / 65536.0);
    float middle = floor((whole - high * 65536.0) / 256.0);
    return vec3(high, middle, whole - high * 65536.0 - middle * 256.0) / 255.0;
}

float unpackDepth(vec3 bytes)
{
    return dot(bytes, vec3(65536.0, 256.0, 1.0) * (255.0 / 16777216.0));
}

#endif
