# Mehcraft

## The story of Meh

Meh spent years in a drawer. His battery is nearly dead, his speakers don't work, and he turns off if you touch the plug.

He runs his own Java, his own renderer and the latest Minecraft.

**Please don't touch the plug.**

### Official TNT results

Measured on Meh himself, 29 December 2026.

| Test | Lowest | After |
|---|---|---|
| 1 TNT (his first ever) | 8 FPS | recovered |
| 10 TNT | 10 FPS | recovered |
| A whole snake of TNT and 20 slimes | 5 FPS | back to 30 |

**Certificate: Sir Meh is bomb-proof.** Known weaknesses: spiders and one plug.

## On a normal PC

There is a version for 64-bit Windows too, that updates itself: get [Mehcraft.zip](https://github.com/persona853/mehcraft/raw/main/win/Mehcraft.zip), open it, double-click `Mehcraft.bat`. More in [docs/windows.md](docs/windows.md).

## What is this?

Minecraft Java 26.4.1 on **Meh**, a netbook from 2008 that should not be able to run it.

| Meh | |
|---|---|
| Model | Asus Eee PC 1000HD |
| Processor | Intel Celeron M 353, 900 MHz, one core, 32-bit only, SSE2 but no SSE3 |
| Memory | 1 GB |
| Graphics | nothing usable: every pixel is drawn by the processor |
| System | antiX 26.1, 32-bit (next to its old Windows XP, which stays untouched) |

**Best so far: 34 frames per second in his own world, standing still in a flat place. 10 to 18 while exploring (29 December 2026).** Two days earlier it was 1.48.

## Start

Java 25 and Python 3 come first:

```
sudo apt install openjdk-25-jre-headless python3
```

Then:

```
wget -O go https://github.com/persona853/mehcraft/raw/main/go
sh go
```

The first start downloads Minecraft from Mojang (about 200 MB) and prepares it, which takes a while. `sh go` again gets the newest version. To play without updating, use the icon (`wget -O icon https://github.com/persona853/mehcraft/raw/main/icon`, then `sh icon`) or `sh mehcraft-game/start.sh`.

Something wrong? See [docs/problems.md](docs/problems.md).

**You own Minecraft?** Then there is [Mehcraft Full](docs/full.md): your own account, no time limit, all worlds. The sign-in is done by [Prism Launcher](https://prismlauncher.org), thank you!

## How can this work?

Three things were in the way, and each got its own answer:

1. **Java 25 has no compiler for 32-bit PCs any more**, and Minecraft 26.4.1 needs Java 25. So we built our own Java: version 24, the last one with that compiler, taught to run Java 25 programs. [docs/java.md](docs/java.md)
2. **There is no graphics chip to use.** So we wrote our own renderer in C, only for what Minecraft draws. [docs/renderer.md](docs/renderer.md)
3. **The game prepares far more than Meh needs.** So a small tool changes your own copy: the menu loads first, the rest when it is needed. [docs/game-changes.md](docs/game-changes.md)

The whole story with all numbers: [docs/history.md](docs/history.md). Building and testing everything yourself: [docs/building.md](docs/building.md).

## No Minecraft files in here

The game comes from Mojang's own servers, onto your own computer, and runs in demo mode. The changes are made there, to your own copy. Never upload `mehgame.jar`, `client*.jar`, `*.jsa` or the `game` folder. Not an official Minecraft product, not connected to Mojang or Microsoft.

## What is where

| | |
|---|---|
| `go` `full` `icon` `why` `err` | small scripts for Meh: update and start, install the Full version, desktop icon, why did it stop, why did the world not open |
| `mehcraft.tgz` `sum` | the package that `go` installs, and its checksum |
| `java.txz` | Meh's own Java, ready to use |
| `java/` | the changes to Java and the script that builds it |
| `land/` | the renderer |
| `fast/src/` | the tool that changes the game (`MehPatch.java`) and the code it adds (`meh/`) |
| `pkg2/mehcraft-game/` | the rest of the package: `start.sh`, the downloader, settings |
| `tools/` | build, test and measuring scripts |

## Licence

- **Our own code: MIT**, see [LICENSE](LICENSE). That is the renderer (`land/`), the game patcher and helper (`fast/src/`), the tools and all scripts.
- **The Java changes: GPLv2 with the Classpath Exception**, like OpenJDK itself, see [java/LICENSE](java/LICENSE). That is `java/java24-32bit.patch`, and the finished Java in `java.txz`.
- **Libraries of others** (LWJGL, SDL, OpenAL Soft and more) keep their own licences, in `pkg2/mehcraft-game/licenses`. `mehjit.jar` and `mehpatch.jar` are parts of LWJGL.
- **Minecraft is not included** and belongs to Mojang. MIT does not cover it, nor your changed copy of it.
