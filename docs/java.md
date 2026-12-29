# Meh's own Java

The most important part of Mehcraft. It made the game about 4 times faster in one go.

## The problem

- Minecraft 26.4.1 is made of Java 25 programs. An older Java refuses them.
- A fast Java has compilers: while the game runs, they turn it into real processor code.
- Java 25 removed the 32-bit PC version. What is left there is called *Zero*: it runs everywhere, but it reads the program step by step and never compiles it. See [JEP 503](https://openjdk.org/jeps/503) and its [release note](https://bugs.openjdk.org/browse/JDK-8361098).
- Meh's processor is 32-bit only, so a 64-bit Java is impossible.

So: the Java that understands the game is slow, and the Java that is fast doesn't understand the game.

## The idea

Java 24 still has the 32-bit compilers. And Java 25 programs are not very different: the file carries a version number (69 instead of 68), plus a few new functions. So we take Java 24 and close the gap.

## The changes

All in [`java/java24-32bit.patch`](../java/java24-32bit.patch), seven files:

| Change | Why |
|---|---|
| Highest accepted class version 68 → **69** | Java 24 now opens Java 25 programs |
| "Which Java am I?" for multi-release jars → **25** | libraries carry extra code for newer Javas. The graphics library LWJGL then picks its Java 25 code |
| `Reader.readAllAsString`, `Math.powExact`, `ClassEntry.matches` | three functions that are new in 25 and that the game or its libraries call |
| Pointers in `Utils` and `SharedUtils` are 32 bits on a 32-bit machine | Java 24's way of calling C code always used 64-bit numbers for addresses, which breaks here. Java 25 has this fixed, so we did the same |

This is enough for Minecraft 26.4.1. It is **not** a complete Java 25: another program may miss something.

## Building it

[`java/build.sh`](../java/build.sh) does all of it: it gets the exact source (OpenJDK 24.0.2, commit in `java/SOURCE`), adds the patch, compiles and packs. You need a 64-bit Linux and a normal 64-bit JDK 24 to build with.

The settings that matter:

| Setting | Why |
|---|---|
| `--with-target-bits=32` `--enable-deprecated-ports=yes` | the 32-bit version. Java 24 already calls it deprecated, so it wants to hear it twice |
| `--with-jvm-variants=server` | with both compilers, the quick one (C1) and the thorough one (C2) |
| `-march=pentium-m -msse2 -mno-sse3` | Meh's processor. One SSE3 instruction would crash it |
| **`-mstackrealign`** | see below |
| `--enable-fallback-linker` | lets Java call C libraries through libffi, there is no other way on 32-bit PCs |
| `--enable-headless-only` | no Java windows, the game makes its own |

Then `jlink` keeps only the 24 modules in use. That has to be the 64-bit `jlink` of the same version: the 32-bit one fails here. Result: a 20 MB download, 86 MB unpacked.

## The traps

**Random crashes in the middle of nothing.** SSE instructions want their data at addresses that divide by 16. On 32-bit Linux old code only promises 4. Java's own C++ code, built with SSE2, trusted the stack to be tidy, and when it was called from somewhere untidy, it crashed. `-mstackrealign` makes every function tidy up first.

**The class reader still says no.** The Java itself runs version 69, but its library for *reading and writing* class files refuses that number. The game uses that library once, when it builds new land, and crashed there. `Fast.number` changes the number to 68 just before.

**The patcher needs the other Java.** For the same reason the tool that changes the game runs on the slow Java 25 from Debian. It only runs after an update, so that is fine. This is why both Javas have to be on Meh.

**Two small LWJGL jars.** `mehjit.jar` is LWJGL's own `MemoryBackendUnsafe`, compiled for Java 24. `mehpatch.jar` is LWJGL's older `Upcalls` class, which uses libffi: the newer one had a bug with callbacks on 32-bit Java 25.

## How it is used

- **Saved classes (CDS).** On the first start Java loads about 14,000 classes from a list (`classes24.gz`) and saves them in one file. Every later start just opens that file. After an update it is made again.
- **Only the quick compiler** (`-XX:TieredStopAtLevel=1`). The thorough one makes code that is about 20% faster in the end (308 against 245 FPS on the test machine), but on one slow core it fought with the game for minutes: on Meh it took 24 to 36% of the processor. Without it the world opens sooner and full speed comes sooner.
- **Little memory**: objects start with 64 MB and grow only when needed, up to 320. New objects get 20 MB of room instead of 100. Together that is about 65 MB less in normal play (cloud: 582 instead of 646 MB for the whole game). The simplest memory cleaner (`UseSerialGC`) is used, and two settings (`MetaspaceSize`, `SweeperThreshold`) stop most of its big clean-ups, which could freeze Meh for seconds.

`OLDJAVA=1 sh mehcraft-game/start.sh` uses the slow Java instead, to compare.

## Mehva

The plan for the next version, with a name of its own: Mehva, an OpenJDK for computers that everybody else gave up on.

**The rule:** Mehva has to beat the current one on Meh itself in at least one real number (start time, memory or slowest pictures). If not, the current one stays. All changes to OpenJDK are published in [`java/`](../java), under OpenJDK's own licence.

**Try-out 1: less patience.** Normally a piece of the game has to run about 200 times before the compiler turns it into processor code. On a slow processor those 200 times take long. `MEHVA=1` makes that 40 (`-XX:CompileThresholdScaling=0.2`). This is still only a setting, not a changed source. Cloud at the speed of Meh, two runs each:

| | current | try-out |
|---|---|---|
| 10 to 20 seconds after closing the first message | 17 and 12 FPS | 25 and 20 FPS |
| 20 to 30 seconds after | 22 and 17 | 25 and 24 |
| menu ready after | 42 and 57 s | 47 and 62 s |

**Result on Meh, 29 December: worse.** So the current one stays, as the rule says. The cloud, even slowed down, did not show this. `MEHVA=1` still works, but nothing uses it by itself.

After 14 times 10 seconds in a world, start.sh prints a line with `SCORE`, to compare two starts on Meh.

## Did we check the recipe?

The `jlink` step was repeated on 29 December 2026: the Java engine (`libjvm.so`) came out identical, and so did every file in the class library. The long compile was not repeated from zero with this script.
