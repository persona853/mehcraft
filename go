#!/bin/sh
# gets the newest mehcraft, unpacks it and starts it. your downloaded minecraft files and worlds stay
cd "$HOME" || exit 1
R=https://github.com/persona853/mehcraft/raw/${VER:-main}   # VER=v1.0 gets a saved version instead of the newest
# Meh forgets the date when its battery runs flat. With a wrong date every safe download fails.
[ "$(date +%Y)" -ge 2026 ] || { echo "Meh thinks it is $(date +%Y)! Set today's date first, for example:"; echo "    sudo date -s '2026-12-29 16:30'"; exit 1; }
get() { for i in 1 2 3; do wget -O "$1" "$R/$2" && return; echo "that did not work, trying again..."; sleep 3; done; echo "download failed. is the wifi on? the reason is above"; exit 1; }
get mehcraft.sum sum
[ "$(sha256sum mehcraft.tgz 2>/dev/null | cut -c1-16)" = "$(cat mehcraft.sum)" ] || get mehcraft.tgz mehcraft.tgz
[ "$(sha256sum mehcraft.tgz | cut -c1-16)" = "$(cat mehcraft.sum)" ] || { echo "the file is damaged, try again"; exit 1; }
tar xzf mehcraft.tgz 2>/dev/null || { echo "could not unpack"; exit 1; }
sync
[ -n "$NOSTART" ] || exec sh mehcraft-game/start.sh
