# Mehcraft Full

Two versions, same speed, same Java and renderer:

| | Demo | Full |
|---|---|---|
| Start | `sh go` or the icon Mehcraft | `sh full` once, then the icon Mehcraft Full |
| Account | none | your own Microsoft account that owns Minecraft Java Edition |
| Time | the normal demo limit | no limit |
| Worlds | the demo world | as many as you like, the demo world is in the list too |
| Servers | no | the menu is there, not tested on Meh yet |

The demo limit is Mojang's and stays as it is. Without an account that owns the game, Full plays the demo too.

## Install

Start the demo at least once first, then:

```
wget -O full https://github.com/persona853/mehcraft/raw/main/full
sh full
```

It adds Debian's "backports" package list (file `/etc/apt/sources.list.d/mehcraft-prism.list`) and installs [Prism Launcher](https://prismlauncher.org) from it.

## Thanks to Prism Launcher

The sign-in is not ours: it is the work of the Prism Launcher project (GPL-3.0), used unchanged as Debian packages it. A launcher needs its own approved registration at Microsoft and Minecraft, and Prism has one. Mehcraft is not part of Prism and not endorsed by it.

## How it works

1. `full.sh` writes ready-made settings into `mehcraft-game/prism`, so that Prism only shows the sign-in. Its other first-start windows are taller than Meh's screen. For the same reason everything is drawn at 80% size.
2. You sign in on Microsoft's own page. Prism keeps the sign-in for next time in `mehcraft-game/prism/accounts.json`. **That file is like a password: never share or upload it.**
3. Prism thinks it starts Minecraft, but its "wrapper command" is our `handover.sh`. Prism tells it line by line who is playing.
4. `handover.sh` starts `start.sh` with that name and key, and closes Prism to free its memory (about 60 MB). The key is not written to any log.

Change the account: `sh mehcraft-game/full.sh menu`.

## Checked

On a copy of Meh's system (Debian trixie, 32-bit): Prism runs on an emulated processor without SSE3, the hand-over works, name and demo mode arrive correctly, old and new worlds open in the full game. Not checked there: a real sign-in, because that needs a real account.
