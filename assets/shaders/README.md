# Shaders

| Folder | What is in it |
| --- | --- |
| `star/` | The library. Everything a project shader can include |
| `star/pass/` | The `main()` of each pass. They call the functions a project shader defines |
| `scene/` | Objects: color, geometry prepass and shadows |
| `screen/` | Ambient occlusion and reflections |
| `sky/`, `environment/` | Atmosphere, sky and the light baked from it |
| `post/` | Temporal smoothing, exposure, bloom and tone mapping |
| `editor/`, `ui/` | Grid, debug lines, picking and the interface |

Files start with `v_`, `f_` or `c_` for vertex, fragment and compute. They are written in the
bgfx dialect of GLSL and compiled for Metal, SPIR-V, GLSL and HLSL.

## Project shaders

Create a `.starshader` file in the project and write one or more of these functions. The engine
builds every pass from them, so a cutout or a displaced vertex also changes the shadow.

```glsl
void vertex(inout Vertex vertex)
void surface(inout Material material, Pixel pixel)
void effect(inout vec3 color, vec2 uv)
void grade(inout vec3 color, vec2 uv)
```

`vertex` and `surface` make a material shader. Drop the file on the Shader field of a material.
`effect` changes the image in linear light, before bloom and tone mapping. `grade` changes the
final image. Drop those on Image shaders, in the Rendering panel.

```glsl
uniform vec4 u_glow;  // color 1.0, 0.4, 0.1, 1
uniform vec4 u_speed; // 2.0
SAMPLER2D(s_noise, 15);

void surface(inout Material material, Pixel pixel)
{
    float grain = texture2D(s_noise, pixel.uv).x;
    material.emissive = u_glow.rgb * step(0.5, fract(grain + u_time.x * u_speed.x));
}
```

Uniforms and samplers become fields in the editor. The comment holds the starting values, one field
for each number, and `color` shows a color picker. Saving the file reloads it.

### Vertex

`position` and `normal` are in the space of the object. Use `vertex.time` for movement, since the
function also runs with the time of the last frame to find the velocity. `custom` reaches the pixel.

### Pixel

`position` (world), `normal`, `tangent`, `toEye`, `uv`, `custom`.

### Material

`baseColor`, `opacity`, `metallic`, `roughness`, `occlusion`, `clearcoat`, `clearcoatRoughness`,
`normal` (world), `emissive`, `sheen` (the glow of cloth), `subsurface` (light that comes out around
it), `transmission` and `refraction` of glass. It arrives filled from the textures and numbers of the
material.

### Image

`colorAt(uv)`, `distanceAt(uv)` in meters, `normalAt(uv)`, `placeAt(uv)` in the world and
`isSky(uv)`.

Distances and normals can be smaller than the image. Compare neighbors `sceneTexel()` apart instead
of `u_screen.zw`.

### Everywhere

`u_time.x` seconds, `u_time.z` seconds since the last frame, `u_eye.xyz`, `u_screen` with the size
and one over the size, `interleavedNoise(pixel)`.

### Quality

`quality()` is the level the player chose for project shaders: `QUALITY_LOW`, `QUALITY_MEDIUM`,
`QUALITY_HIGH` or `QUALITY_ULTRA`. Do less work on the lower ones:

```glsl
int steps = quality() >= QUALITY_HIGH ? 24 : 8;
```

Players can also draw at a lower resolution. `texture2DBias(s_albedo, uv, u_detail.x)` keeps a
texture sharp there.

### Samplers

Material shaders can use 15. The five standard textures (0 to 4) can hold anything the shader
wants, but `s_normal` keeps only red and green. Image shaders can use 3 to 15.
