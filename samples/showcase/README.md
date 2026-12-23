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
| Rendering/Sponza | Sun shadows, bounced light and exposure in a large model |
| Rendering/Lights | 16 lights, each with its shadow |
| Rendering/Shadows | Cascades over 150 m, thin rails, soft edges far from the object |
| Rendering/Sky | A low sun. Drag it in the sky |
| Rendering/Night | Lamps in mist, stars, bloom and exposure in the dark |
| Rendering/Environment | Light from an HDR image only |
| Rendering/Reflections | Screen space reflections on polished metal |
| Rendering/Gallery | A reflection probe: polished floor and metal that mirror the room, not the sky |
| Rendering/Cornell Box | Light bounced between the walls and the boxes |
| Rendering/Light Shafts | Sunlight and a spot crossing the air, in a hall lit by what bounces off the floor |
| Rendering/Effects | Particles that live on the graphics card: fire, sparks that bounce, magic, water and snow. Pick one and drag its curves |
| Rendering/Decals | Marks projected on what is there: paint over stairs, a puddle that reflects, a burn, a rune that glows. Press play to shoot at the wall |
| Rendering/Clouds | A sky of volumetric clouds that move with the wind, darken the ground and show in the mirror. Drag the coverage and the sun |
| Rendering/Lens | Depth of field and motion blur, seen in the Game panel. Press play: a script pulls the focus from one ball to the next |
| Rendering/Studio | Area lights: a window, a tube and a panel. Balls of clear, frosted and green glass, velvet, linen, skin and wax |
| Rendering/Image Zones | Press play and walk through the frames: each room has its own color table, exposure and vignette |
| Rendering/Terrain | A valley of 400 m with a lake: four materials painted on it, cliffs that turn to rock by themselves. Pick Valley, choose a brush and drag over the ground. Press play and walk with WASD |
| Rendering/Custom Shaders | Water, jelly, dissolve and hologram materials, with an outline and a film look |
| Physics/Playground | Press play: a wall, bounciness, friction, and dominoes that end in a bomb |
| Physics/Joints | Press play: a door on hinges, a ball on a rope, a spring, a chain, a bridge of planks, a windmill and a lift with motors, and a shelf that breaks |
| Physics/Gravity Gun | Press play and walk with WASD: right click picks things up, left click throws them. Crates and bottles break when they are hit hard, the bodies fall and get up. F6 saves the game and F9 goes back to it |
| Performance/Crowd | 1600 objects in a handful of draws. Press play: one C# system moves them all |
| Performance/City | Press play and walk with WASD: a hundred furnished houses. Far things keep fewer triangles, and what is behind a wall is not drawn. Open Metrics, or see the triangles in View as, Lit and edges |
| Interface/Hud, Interface/Menu | Screens of a game in RML, seen in the Game panel |
| Interface/Stage | A Razor form that changes the scene as you type: `@bind`, a component with a callback, a box that asks before it is ticked |
| Interface/Shop | A shop in Razor: a list with a search, a `GameSystem` through `@inject`, a question answered with `await`, goods that take time to arrive |
| Interface/Radio | A talk over the radio: the keyboard, the focus, and a field that waits for its turn |
| Interface/Photo | A photo mode: filters, glass, blend modes and masks over the running scene, all in CSS |
| Interface/Backpack | A backpack in SCSS: a grid with items of several sizes, cut shapes, layered backgrounds, `:has()` and `::after` |
| Interface/Controls | The input actions of the project, on the keyboard and the gamepad. Click one and press another: it is kept for the next time |
| Characters/Fox | Press play and walk with WASD, run with shift. An animation graph blends the clips by speed, the head follows the ball, and a crate sits on a joint of its back |
| Characters/Course | The fox on stairs, slopes of 20, 35 and 50 degrees, platforms that move and a low passage. Space jumps |
| Characters/Shapes | A mesh with eight shapes. The animation moves them, and so do the sliders of a Razor screen |
| Characters/Ragdoll | Press play: three bodies are hit, fall by the physics and stand up again. The one on the right is alive and tries to stay on its feet |
| Characters/Alive | Press play: bodies of bones and muscles that keep their balance. Each one is pushed in its own way: they give in, stagger, hold where it hurts, put their arms out in a fall and get up |
| Characters/Blend | Press play: three bodies walk while balls are thrown at them. The first shows the animation and turns physical when it is hit, the second is always alive, the third mixes the two in halves |
| Sound/Yard | Press play and walk: a radio, a beacon that moves and crates that thud as hard as they fall, each heard from where it is. The sliders are the volumes of an options menu |
| Sound/Rooms | Press play and walk with WASD: a car goes by with the radio on and its pitch drops, a bell is muffled by the walls until you get in, and a hall echoes every step and every crate you throw |
| Gameplay/Level | A small game in C#: walk with WASD, jump with space, open the door, take the coins, dodge the turret. Coins, crates and bullets are prefabs |
| Gameplay/Chase | Guards that walk their rounds and run after you around walls and through a door that opens. Pick Navigation to see where they can go |
| Gameplay/World | Press play and click where to walk. The scenes at the two ends are added when you get close and taken out when you leave, and the way through them is found again |
| Gameplay/Storm | Dodge the crates, their shadows show where they land. The whole match is one `async` method |

The code is in `Code`, and `Showcase.sln` opens it in your IDE. Change one while the game runs, and it goes on with the new code.

The screens in Razor are in `Code/Screens`, each with its style beside it, such as `Shop.razor` and `Shop.razor.rcss`, or `Backpack.razor.scss` to write it in SCSS. Press play, change one and save. It reloads and keeps what you had done, even in the middle of an `await`.

## Credits

The models come from [glTF Sample Assets](https://github.com/KhronosGroup/glTF-Sample-Assets), each under its own licence. Sponza belongs to Crytek and is not redistributed here. The studio environment and the textures of the terrain are from [Poly Haven](https://polyhaven.com), CC0. The sounds are CC0 too: the effects by [Kenney](https://kenney.nl), and the guitar by [florianreichelt](https://freesound.org/people/florianreichelt/sounds/412429/).
