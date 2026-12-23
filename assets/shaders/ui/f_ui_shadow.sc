$input v_color0, v_texcoord0

#include <bgfx_shader.sh>

#define ROWS 8

uniform vec4 u_shadowBox;
uniform vec4 u_shadowCorners;
uniform vec4 u_shadowEdge;
uniform vec4 u_shadowEdgeCorners;
uniform vec4 u_shadow;

float cornerAt(vec2 place, vec4 corners)
{
    vec2 rows = place.x < 0.0 ? corners.xw : corners.yz;
    return place.y < 0.0 ? rows.x : rows.y;
}

float covered(vec2 place, vec2 half_size, vec4 corners)
{
    float corner = cornerAt(place, corners);
    vec2 away = abs(place) - half_size + vec2_splat(corner);
    float dist = length(max(away, vec2_splat(0.0))) + min(max(away.x, away.y), 0.0) - corner;
    return saturate(0.5 - dist);
}

vec2 errorFunction(vec2 x)
{
    vec2 s = sign(x);
    vec2 a = abs(x);
    vec2 r = vec2_splat(1.0) + (vec2_splat(0.278393) + (vec2_splat(0.230389) + 0.078108 * a * a) * a) * a;
    r *= r;
    return s - s / (r * r);
}

float reachAt(float y, float corner, vec2 half_size)
{
    float inner = max(abs(y) - half_size.y + corner, 0.0);
    return half_size.x - corner + sqrt(max(corner * corner - inner * inner, 0.0));
}

float blurredRow(vec2 place, float sigma, vec2 half_size, vec4 corners)
{
    vec2 sides = place.y < 0.0 ? corners.xy : corners.wz;
    vec2 ends = vec2(-reachAt(place.y, sides.x, half_size), reachAt(place.y, sides.y, half_size));
    vec2 edges = vec2_splat(0.5) + 0.5 * errorFunction((vec2_splat(place.x) - ends) * (0.70710678 / sigma));
    return edges.x - edges.y;
}

float blurred(vec2 place, float sigma, vec2 half_size, vec4 corners)
{
    float low = clamp(-3.0 * sigma, place.y - half_size.y, place.y + half_size.y);
    float high = clamp(3.0 * sigma, place.y - half_size.y, place.y + half_size.y);
    float rowHeight = (high - low) / float(ROWS);
    float total = 0.0;
    for (int i = 0; i < ROWS; ++i)
    {
        float y = low + (float(i) + 0.5) * rowHeight;
        float weight = exp(-y * y / (2.0 * sigma * sigma)) / (2.50662827 * sigma);
        total += blurredRow(vec2(place.x, place.y - y), sigma, half_size, corners) * weight * rowHeight;
    }
    return saturate(total);
}

void main()
{
    float sigma = u_shadow.x;
    vec2 place = v_texcoord0 - u_shadowBox.xy;
    float shadow = sigma < 0.25 ? covered(place, u_shadowBox.zw, u_shadowCorners)
                                : blurred(place, sigma, u_shadowBox.zw, u_shadowCorners);
    float inside = covered(v_texcoord0 - u_shadowEdge.xy, u_shadowEdge.zw, u_shadowEdgeCorners);
    gl_FragColor = v_color0 * (u_shadow.y > 0.5 ? (1.0 - shadow) * inside : shadow * (1.0 - inside));
}
