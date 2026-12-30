# How it went

All numbers on Meh unless it says "cloud". Times in UTC.

| When | What | Result |
|---|---|---|
| 26 Dec 22:32 | first test: a 32-bit window | works |
| 26 Dec 23:46 | start script and all libraries built for 32-bit | the game starts, very slowly |
| 27 Dec 10:01 | menu first, everything else later | start about 9 times faster (cloud) |
| 27 Dec | menu after an update | 1 min 38 s |
| 27 Dec 12:17 | ready-made world, models on demand | world opens in about 2 minutes |
| 27 Dec | first steps in a world | **1.48 FPS**, a slideshow |
| 27 Dec 14:21 | own Java with a compiler | about 4 times faster (cloud), **5 to 6 FPS** |
| 27 Dec 15:42 | own renderer for land | **7 FPS** |
| 27 Dec 17:03 | own renderer for everything | **9.5 to 11.3 FPS**, first monster killed |
| 29 Dec 11:21 | new land renderer, quick compiler only, two pictures in turn | **25 FPS** at its best, **10 to 15** while exploring and swimming |
| 29 Dec | memory: start small, grow when needed | about 65 MB less (cloud), fewer long pauses |
| 29 Dec | Mehcraft Full: own account through Prism Launcher | **real sign-in on Meh, full menu: Singleplayer, Multiplayer, Realms** (15:26). 415 of 989 MB of memory in use at the menu |
| 29 Dec | first time on a server, by accident before it was planned | "it runs smooth as hell" |
| 29 Dec | remembered land, smooth stretching, frame rate in the corner | land 1.16 → 0.40 ms per picture while standing still (cloud) |
| 29 Dec 17:28 | after remembered land and the menu trick | **34 FPS** in his own world, standing still in a flat place |
| 29 Dec | world behind menus drawn twice a second | inventory near water 245 → 400 FPS (cloud) |
| 29 Dec 17:44 | hand and hotbar as layers, writing past the cache, limit 60 | cloud: standing still 400 → 1129 FPS. **Meh: worse in the forest**, dips to 5 FPS instead of a steady 22. Taken back the same evening |
| 29 Dec 19:35 | the picture goes first, inventing new land gets what is left | walking in new land, cloud slowed down to the speed of Meh: average 6.8 → 12.4 FPS, worst 5.9 → 9.9. Loading and joining unchanged. Not measured on Meh yet |
| 29 Dec 20:50 | first real server test: Donut SMP | 15 to 24.5 FPS while playing, 29 with a chest open, 35 on the death screen (a creeper) |
| 29 Dec | the layers from 17:44 are back, plus remembered water | they were not the reason for the dips, new land was. Cloud at the speed of Meh: standing 22 → 26 FPS, walking in new land 12.7 → 16.5. Not measured on Meh yet |
| 29 Dec | green edges of grass blocks | lost while standing still, because they are exactly as far away as the dirt behind them. Fixed |
| 29 Dec 20:45 | Mehcraft for 64-bit Windows | runs in Wine in the cloud: menu after 9 s, 904 FPS. Not tried on a real PC yet |
| 29 Dec 20:54 | Windows version on a real PC without a graphics card | **2502 FPS** standing still, best 10 seconds 2143 |
| 29 Dec 21:32 | layers, water and "the picture goes first" together on Meh | "the fastest and stablest build". No numbers written down yet |
| 29 Dec 21:41 | Mehva try-out 1, compile sooner | faster in the cloud, **worse on Meh**. Not used |
| 29 Dec 21:45 | version 1.0 saved | `VER=1.0 sh full` goes back to it |
| 29 Dec 23:00 | unchanged pictures are shown again, world steps on time, small windows allowed (`SIXTY=1`, `SIXTY=2`) | cloud at the speed of Meh, standing in a flat peaceful place: 50 to 121 FPS, small window 92 to 167, world speed 99 to 101%, about 90% of the pictures unchanged. Walking there: about 20 to 50. Not measured on Meh yet |
| 29 Dec | two bugs of version 1.0 | land stayed bright at night, and blocks in the creative inventory were blank. Both fixed |
| 30 Dec | Windows: unchanged pictures are not stretched again, a second thread shows them | Wine in the cloud: standing still 1735 → 19220 finished pictures a second, but only about 11 of them are new and sent. Walking about 420 to 565 before, about 585 after, on a machine with only two cores |
| 30 Dec 11:45 | rounds in which nothing changed skip the drawing routine, the events and the sound engine | Wine in the cloud, standing still: 19220 → **1181448** a second. A joke number: about 11 new pictures a second are sent. Walking is the same as before, about 460 to 611 |

Goals reached: title screen, menu, world, crafting, killing a monster, own account, 10 FPS, 20 FPS (not everywhere yet).

## Where the time goes

Milliseconds per picture on Meh. 20 FPS means 50 ms in total.

| | 27 Dec | 29 Dec |
|---|---|---|
| game step | 4.3 | 3.8 |
| collecting what to draw | 7.2 | 3.4 |
| land and sky | 45.5 | 24.0 |
| menus and text | 11.8 | 3.9 |
| stretching to the window | 4 to 6 | 3.9 |

The 29 December numbers are from a night scene.

## Open

- **20 FPS everywhere.** Exploring is slower because new land is built all the time, and water still uses the older drawing code.
- **World speed 100%.** With 25 FPS standing still, time in the world runs at about 67%.
- **Full speed within one minute.** It takes about two minutes or more now, while the compiler is busy.
- **1000 FPS on the cloud test machine.** At 375.
- Smoother walking, and servers: needs a mode with normal timing first. Big servers may not allow changed games.
- One crash while closing the game, and one data pack error, both never explained and not seen again.

## Tried and dropped

- A hard lower memory limit: 184 MB is fine at the start, but far travel, Nether and End need up to 315 MB, so the game would crash.
- Building the slow Java 25 with better compiler settings: the own Java 24 made it pointless.
- The thorough compiler (C2): faster in the end, but it takes too long to get there on one core.
- Rewriting the renderer in Rust: the language is not the limit, the processor is.
- Compiling code after 40 runs instead of 200 (`MEHVA=1`): warmer sooner in the cloud, worse on Meh.
- A limit of 60 to get a steady 60: gives about 42. Each world step needs one slow picture, and with a limit the quick ones cannot make up for it.
