# Changes to the game

`fast/src/MehPatch.java` reads your own `client.jar` and writes 42 changed classes to a small extra jar, `mehgame.jar`. The original stays as it is. `sh mehcraft-game/start.sh normal` starts without any of this.

If a change doesn't fit exactly (a different Minecraft version, for example), the tool stops. It expects 53 kinds of changes in 109 places.

**Starting**

- The menu loads first. Blocks, items, mobs and sounds wait until a world opens.
- Shaders are compiled when something uses them.
- The start picture is copied in whole rows. Characters outside the game's own fonts (Chinese, for example) show as boxes.
- Tools for converting old worlds are only built when there is an old world.

**Opening a world**

- A ready-made world (made by the normal game) is already there, so Meh doesn't have to create land. An older demo world is moved to `game/run/old-worlds`, never deleted.
- Models, block shapes and the numbers for about 30,000 block states are worked out when somebody needs them.
- Strongholds are only searched far from the middle, where the first ones can be.
- Graphics memory for land comes in blocks of 8 MB instead of 64.

**Playing**

- World and picture share one core. Short world steps (under 35 ms) run right on time. After a longer one the picture gets one and a half times as long, so in a heavy place the world runs slower than normal instead of the picture freezing.
- The game asks for the time dozens of times per picture, through SDL and a slow bridge to C. It gets Java's own clock instead.
- Mobs more than 16 blocks away stand still. No ambient particles.
- All drawing calls go to our renderer first, see [renderer.md](renderer.md).
- With a menu open, the world behind it is drawn twice a second, see [renderer.md](renderer.md).
- A stopwatch prints the frame rate, and about once a minute where the time goes.

**About Java's class-file tools:** two method changes chained with `andThen` melt into one that only fits methods *both* want. `start()` between them keeps them apart.

**Also:** `strip.py` makes a copy of the game without Mojang's signature, because checking it takes very long on Meh. That is why the title screen says "Modded".
