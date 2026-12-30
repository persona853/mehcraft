# Mehcraft on 64-bit Windows

To see what the same tricks do on a normal PC. Windows 10 or 11, 64-bit. The demo world, like the first version for Meh.

Get [Mehcraft.zip](https://github.com/persona853/mehcraft/raw/main/win/Mehcraft.zip), open it and double-click `Mehcraft.bat`. Windows may warn, because the file is not signed.

| | |
|---|---|
| `Mehcraft.bat` | our own renderer draws everything on the processor, on one core, without the graphics card |
| `Mehcraft.bat gpu` | the graphics card draws, the other changes stay. To compare |
| `set W=1280`, `set H=720` before it | a bigger window. `set PIXELS=1` draws every pixel instead of a quarter of them |

Everything is in `%LOCALAPPDATA%\Mehcraft`. Delete that folder and it is gone.

## What happens

1. **Mehcraft.bat** gets the newest `mehcraft.ps1`. Without internet it uses the one it has.
2. **mehcraft.ps1** compares `version.txt` with what is installed and gets only the package that changed: `app` (0.1 MB, changes often) or `base` (32 MB: Mesa and the world). Every download is checked with SHA-256 before it is used. Java 25 comes once from adoptium.net.
3. **Mehcraft.java** gets Minecraft from Mojang, checks every file, patches your own copy and starts it. As on Meh, nothing from Mojang is in this repository.

## Differences from Meh

- **Normal Java.** Our own Java exists because nobody makes a fast one for 32-bit processors any more. A PC has the official 64-bit Java 25 with the thorough compiler (C2), which is faster.
- **Mesa comes along.** The renderer takes over from OpenGL and asks it many small questions. With Mesa on the processor these are cheap, with a graphics card each one means waiting. So the normal mode loads Mesa's `opengl32.dll` before the game does.
- **A second thread shows the pictures.** Windows takes longer to accept a picture than we need to make one. So one thread makes pictures and another one stretches and sends them. Always the newest one: if two are finished while Windows is busy with one, the older of the two is never sent.
- **Rounds without drawing.** If nothing has changed, the game skips its whole drawing routine, asks for mouse and keyboard news 1000 times a second instead of every round, and leaves the sound engine alone. What is left is a check that takes less than a microsecond.
- **Two numbers.** The number in the corner counts finished pictures, also the ones that are the same as before because nothing moved. The black window also says how many were really sent: `1181448 FPS`, `sent to Windows: 11 a second`. Standing still, the first number is only a joke. While walking the two are close together.
- **No frame limit**, more memory, no sounds.

`win/build.sh` makes the packages on Linux.
