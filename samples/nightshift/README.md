# Night Shift

A small game made with the engine. The power is out in a warehouse and three watchmen walk its aisles. Find three fuses, plug them in the green panel on the west wall and get out through the gate.

Download the model once, then open `NightShift.starproject` in the editor and press play:

```
cmake -P samples/nightshift/fetch_models.cmake
```

| Key | What it does |
|---|---|
| WASD, Shift, Space | Walk, run, jump |
| F | Torch. They see it from far away |
| Right mouse | The glove grabs a thing, or a man, and lets go |
| Left mouse | The glove throws what it holds or blasts what is ahead. The pistol shoots |
| 1, 2, Q | Glove, pistol, the other one |
| R | Reload |
| Esc | Pause |

The watchmen have bodies with muscles: a shot in the leg trips them, a blast knocks them over and they get up again. They hear running, shots and things that fall.
