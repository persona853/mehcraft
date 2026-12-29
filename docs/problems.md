# Problems

| You see | Do this |
|---|---|
| "certificate is not yet activated", or the year 2001 | Meh lost its date (flat battery). Set today's date and time: `sudo date -s '2026-12-29 16:30'`. `sh full` does it by itself |
| "download failed" | check the wifi, then `sh go` again. It only downloads what is missing |
| "Release file is not valid yet" while installing | the date is right but the time is not. `sh full` sets it |
| "Saving the classes", nothing moves | normal after an update, a few minutes |
| the world looks frozen while opening | normal, about two minutes |
| slow in the first minutes | normal, Java is still compiling |
| the world did not open | `sh err` shows why. Get it with `wget -O err https://github.com/persona853/mehcraft/raw/main/err` |
| the game or the desktop stopped | `sh why` shows why. Get it with `wget -O why https://github.com/persona853/mehcraft/raw/main/why` |
| walking and looking around with the touchpad do not work at the same time | Linux switches the touchpad off while keys are pressed. start.sh turns that off while playing and back on afterwards. It needs `xinput`, which `full` installs |
| a new version is worse | `VER=v1.0 sh full` goes back to version 1.0, the first one that was both the fastest and the most stable on Meh. Worlds stay. Plain `sh full` gets the newest again |
| wrong picture | start with `OLDDRAW=1 sh mehcraft-game/start.sh`. If it is right then, it is our renderer |
| new land appears too late while walking | the picture goes first and land building waits (`share` in start.sh). `EQUAL=1 sh mehcraft-game/start.sh` gives everybody the same again |
| blurry instead of blocky | that is the smoothing, `SMOOTH=0 sh mehcraft-game/start.sh` turns it off |
| a line with SLOW | under 13 FPS the terminal says what took the time: which part used the processor, how long Java cleaned its memory, and how often the disk had to help |
| still broken | `OLDJAVA=1 sh mehcraft-game/start.sh`, or `sh mehcraft-game/start.sh normal` |

Keep the charger in: Meh can switch off suddenly without it.
