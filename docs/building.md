# Building and testing

Everything is built on a normal 64-bit Linux PC (Ubuntu 24.04, gcc 13 with multilib), never on Meh.

**The folder.** The scripts expect this repo at `/home/claude/meh`. If yours is somewhere else:

```
sudo mkdir -p /home/claude
sudo ln -s "$PWD" /home/claude/meh
```

**Order**

| Step | Command | Makes |
|---|---|---|
| 1 | `python3 pkg2/mehcraft-game/get.py game` | Minecraft from Mojang, in `game/` |
| 2 | `python3 pkg2/mehcraft-game/strip.py game/client.jar game/client-meh.jar` | the copy without signature |
| 3 | `bash java/build.sh src /path/to/jdk-24` | Meh's Java (slow, often not needed). The test scripts want it as `jre-mini/` in the repo folder: `tar xJf java.txz` |
| 4 | `tools/build-deps.sh`, `tools/build-lwjgl.sh`, `tools/link-shaderc.sh` | the 32-bit libraries (often not needed: they are in `mehcraft.tgz`) |
| 5 | `cd land && bash build.sh` | the renderer. Needs the JDK's header files, path at the top of the script |
| 6 | `bash tools/build-fast.sh` | `mehfast.jar`, the patcher, and your own `mehgame.jar` |
| 7 | `bash tools/record-classes.sh NAME` | the list of classes to save, in `/tmp/cl24.txt`. Zip it to `classes24.gz` |
| 8 | `bash tools/pack.sh` | `mehcraft.tgz` and `sum` |

The test scripts also want `mehjit.jar` and `mehpatch.jar` in the repo folder: copy them from `pkg2/mehcraft-game`.

Checked on 29 December 2026: steps 5, 6 and 8 give exactly the published files. The other steps are the scripts that were really used, but nobody has run them all in a row on a clean PC yet.

After changing `MehPatch.java`, update the two numbers in its safety check (47 and 102).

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
