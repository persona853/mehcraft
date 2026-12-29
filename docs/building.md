# Building and testing

Everything is built on a normal 64-bit Linux PC (Ubuntu 24.04, gcc 13 with multilib), never on Meh.

**The folder.** The repo can be anywhere, the scripts work out where they are. Everything they download or build goes into the repo folder too (`game/`, `src/`, `obj/`, `out/`, `jre-mini/`), and git ignores it.

**Order**

| Step | Command | Makes |
|---|---|---|
| 1 | `bash tools/get-game.sh` | your own Minecraft from Mojang, in `game/`, and a copy without signature |
| 2 | `bash java/build.sh src /path/to/jdk-24` | Meh's Java (slow, often not needed). The test scripts want it as `jre-mini/` in the repo folder: `tar xJf java.txz` |
| 3 | `tools/build-deps.sh`, `tools/build-lwjgl.sh`, `tools/link-shaderc.sh` | the 32-bit libraries (often not needed: they are in `mehcraft.tgz`) |
| 4 | `bash land/build.sh` | the renderer. Uses the header files of step 2 or of any installed JDK |
| 5 | `bash tools/build-fast.sh` | `mehfast.jar`, the patcher, and your own `mehgame.jar` |
| 6 | `bash tools/record-classes.sh NAME` | the list of classes to save, in `/tmp/cl24.txt`. Zip it to `classes24.gz` |
| 7 | `bash tools/pack.sh` | `mehcraft.tgz` and `sum` |

The test scripts also want `mehjit.jar` and `mehpatch.jar` in the repo folder (copy them from `pkg2/mehcraft-game`) and the 32-bit libraries in `out/natives` (from step 3, or the folder `natives` in `mehcraft.tgz`).

Checked on 29 December 2026 with a fresh copy in another folder: steps 1, 4, 5 and 7 give exactly the published programs, and the test scripts run from there. For steps 2 and 3 the finished files were used: they take long, and nobody has run them all in a row on a clean PC yet.

After changing `MehPatch.java`, update the two numbers in its safety check (49 and 104).

**Library versions:** LWJGL 3.4.3, SDL 3.4.14, OpenAL Soft 1.25.2, FreeType 2.15.0, jemalloc 5.3.1, libffi 3.8.0, shaderc 2026.3, SPIRV-Cross 1.4.363.0.

**The test machine ("twin")** is the same 32-bit game on one core of a cloud PC, with an invisible screen (Xvfb). The scripts use a copy of the ready-made world in `/tmp/rw/Demo_World`, and one with commands allowed in `/tmp/cw/Demo_World`.

| Script | What it does |
|---|---|
| `tools/lt.sh NAME` | enters the world, measures FPS, takes a picture. `CAP=10` limits the FPS like Meh |
| `tools/fps.sh` | the same with every setting open, used by the others |
| `tools/scenes.sh NAME` | visits every place in `/tmp/scenes.txt` (example: `tools/scenes.txt`) and takes pictures |
| `tools/resize.sh`, `tools/reenter.sh` | window sizes, leaving and entering again |
| `tools/pk.sh` | runs the real package from `/tmp/pk`, exactly like Meh |
| `tools/memory.sh NAME "java settings"` | walks around and measures memory and clean-up pauses. `tools/big-blocks.c` lists big blocks outside Java |
| `tools/cg.sh`, `tools/cmpb.sh`, `land/bench.sh` | counts instructions for one picture on a simulated Pentium M |
| `tools/Jf.java`, `tools/profile.jfc` | reads Java's own recorder: which methods take the time |

A cloud PC is noisy, its speed changes by up to 60%. Counting instructions is more honest. Rule of thumb: Java is about 10 times slower on Meh, drawing 15 to 20 times.

**Publishing:** run `tools/pk.sh` first, then commit `mehcraft.tgz` and `sum` together. `pack.sh` refuses to pack game files.

## Testing at the speed of Meh

A fast machine hides stutter. Two things are needed to see it:

- **A brake.** Linux can limit a group of programs: `cpu.cfs_period_us` 10000 and `cpu.cfs_quota_us` 1250 on one core gives about the frame rate of Meh. Slow it down from the first second, not only inside the world. Pausing the game with signals is too coarse and makes stutter of its own.
- **Land that does not exist yet.** The ready-made world hides the most expensive part of walking, because its land is already there. `tools/newworld.py FOLDER` keeps the land around the player and removes the rest, so it has to be invented while walking.
