# The renderer

`land/land.c`, one file, becomes `natives/libmehland.so`. It draws nearly everything in a world: land, water, sky, mobs, hand, menus, text.

## Why

Without a graphics chip, Linux uses Mesa's llvmpipe, which can draw *anything* a graphics chip can. Being ready for anything is expensive. Minecraft's land is always the same thing: flat, four-cornered block faces with small square textures. Code that only knows that can skip most of the work.

## The safe way out

The game still thinks it talks to OpenGL. Every drawing call is offered to our code first. If anything looks unfamiliar, it answers 0 and Mesa draws that part. When they take turns, the picture has to be copied over, which is slow, so the goal is to never need it.

`OLDDRAW=1 sh mehcraft-game/start.sh` turns our renderer off.

## What makes it fast

1. **Half size.** A 640x360 window is drawn at 320x180 and every pixel becomes four. `PIXELS=1` is full size, `PIXELS=3` even coarser.
2. **Sorted faces.** The faces of each cube of land are sorted by direction once, when the land changes. Faces that look away from you are skipped as a whole group.
3. **Near to far, with a rough depth map.** For every 8x8 pixels it remembers the farthest thing drawn. What lies completely behind is skipped before any pixel is touched.
4. **Ready-made shapes.** Thousands of faces share the same size and texture place. That part is prepared once per shape.
5. **Four pixels at a time** with SSE2, and light and fog per face instead of per pixel.
6. **Straight to the screen.** The finished picture is written with SSE2 streaming stores, past the small cache. The finished picture goes to the window through shared memory (XShm), without OpenGL. Two pictures take turns: while the screen copies one, the next is painted.
7. **Remembered land.** Standing still, mining or in a menu, the land is the same as in the last picture. Then only its pixels are put back. Everything the land depends on is compared first: camera, fog, light, textures and the list of cubes. A changed block or a flickering torch means a new drawing.
8. **Remembered water.** Water is see-through and fish swim behind it, so its pixels cannot just be put back. But each one is "a part of what is behind + a colour". Painting the water once on black and once on white gives both numbers, however many layers there are. In the cloud next to a lake: 0.8 → 0.1 ms.
9. **Far water.** Hidden water faces are skipped, and faces of only a few pixels get the average colour of their texture.
10. **Calmer animations.** Moving water changes its look once every 1.5 seconds, light four times per second.

**Smooth stretching.** Just before the hotbar and menus are drawn, a copy of the world alone is kept. When the picture is made twice as big, pixels that are still the same as in the copy are world and get mixed with their neighbours. The rest is text and stays sharp. `SMOOTH=0` turns it off.

**Nothing has changed.** The world of Minecraft moves 20 times a second. If you stand still, touch nothing, nobody is near (mobs within 17 blocks, players within 64, lying items) and it does not rain, the pictures in between would be exactly the same again. Then the last one is shown again, and the world is drawn new every second world step, so about 10 times a second. Whatever you do yourself is drawn at once. The stretched picture is still in memory, so it only has to be sent to the screen once more. Without a frame limit the game then skips its whole drawing routine. The black window says how many pictures that were: `fps 116.10, world speed 100%, 91% unchanged`. **So a high frame rate while standing still is not the same as a high frame rate while walking.** `-Dmeh.redraw=true` turns it off.

**The number in the corner** is the frame rate: green from 20, yellow from 10, red below. `FPS=0` hides it. It counts every picture that goes to the screen, also the unchanged ones from the part above. None are made up in between. With a menu open it counts the pictures of the menu, see the next part.

**Layers.** The hotbar, hearts and crosshair are drawn new 10 times a second. The pixels they changed are kept and put on the pictures in between, over a freshly drawn world. The hand gets the same treatment, but only after it has been still for 0.6 seconds: a turn, a swing, another item or damage, and it is drawn every time again. So these parts can be up to 0.1 seconds late.

**Menus.** With an inventory, a chest or another menu open, the world behind it is only drawn twice a second. In between, the kept copy is the background and only the menu is new. The game itself goes on at normal speed, only the picture behind the menu waits. Not in the chat. `LIVE=1` turns this off.

The land part went from 15.7 million instructions per picture to 5.6 million on 29 December, with 134 of 57,600 pixels slightly different.

## Things gcc does on old 32-bit processors

- `-fno-pic`: normal library code gives up one of the few registers. Without it 2 to 3 times faster in the hot loops.
- `noinline` on the hot functions: merged into one big function, gcc runs out of registers and gets just as slow.
- Corners are rounded to 1/32 pixel, otherwise thin cracks show between blocks.

## Compared with the original

Checked side by side: forest, lake, night, rain, glass, inventory, mobs, map, Nether, End, under water, third person, placing and breaking blocks, odd window sizes, leaving and re-entering a world. Known differences: water moves in steps, land light is per face, distant mobs stand still (that is a game change, not the renderer).

To compare yourself, note that `-Dmeh.gl=true` draws with Mesa but uses a simplified land shader without underwater fog. Our own renderer has that fog, like the real game.

## The same file on Windows

`#ifdef _WIN32` in `land.c` changes four things: where the OpenGL functions come from, the clock, memory, and showing the picture (two GDI pictures instead of XShm). Everything that draws is the same. See [windows.md](windows.md).
