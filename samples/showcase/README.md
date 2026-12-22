# Showcase

One scene for each thing the engine does, plus sets waiting for what comes next.

Download the models once, then open `Showcase.starproject` in the editor:

```
cmake -P samples/showcase/fetch_models.cmake
```

| Scene | What to look at |
|---|---|
| Rendering/Materials | Metallic by roughness, and measured metals |
| Rendering/Textures | Full PBR models, mirrored normal maps, transparency modes |
| Rendering/Sponza | Sun shadows, occlusion and exposure in a large model |
| Rendering/Lights | 16 lights, the most the forward pass takes |
| Rendering/Shadows | Cascades over 150 m, thin rails, contact |
| Rendering/Sky | A low sun. Drag it in the sky |
| Rendering/Night | Stars, bloom and exposure in the dark |
| Rendering/Environment | Light from an HDR image only |
| Rendering/Reflections | Screen space reflections on polished metal |
| Rendering/Cornell Box | Direct light only today. The set for bounced light |
| Rendering/Light Shafts | The set for volumetric light |
| Physics/Playground | Press play: a wall, dominoes, bounciness and friction |
| Performance/Crowd | 1600 objects with no instancing |
| Interface/Hud, Interface/Menu | Screens of a game, seen in the Game panel |
| Characters/Course | Skinned models in their bind pose, with stairs, slopes and jumps |
| Gameplay/Level | A door, coins, a lift and trigger zones waiting for scripts |

What each set still needs:

- **Transparency modes**: the importer ignores the alpha mode of a material
- **Light Shafts**: volumetric light
- **Cornell Box**: global illumination
- **Course**: skeletal animation and a character controller
- **Level**: scripts, and triggers in the physics

## Credits

The models come from [glTF Sample Assets](https://github.com/KhronosGroup/glTF-Sample-Assets), each under its own licence. Sponza belongs to Crytek and is not redistributed here. The studio environment is from [Poly Haven](https://polyhaven.com), CC0.
