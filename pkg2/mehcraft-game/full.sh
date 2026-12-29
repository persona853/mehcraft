#!/bin/sh
# MEHCRAFT FULL: the whole game with your own Microsoft account. Prism Launcher (prismlauncher.org) does the sign-in,
# then our own Mehcraft starts, with our Java and our renderer. Prism closes itself as soon as the game takes over.
#   sh full.sh          play. The first time it asks you to sign in
#   sh full.sh menu     open Prism itself, for example to change the account
cd "$(dirname "$0")" || exit 1
HERE=$PWD; D=$HERE/prism; J=/usr/lib/jvm/java-25-openjdk-i386/bin/java
export QT_SCALE_FACTOR=${QT_SCALE_FACTOR:-0.8}   # so that every button fits on 1024x600
command -v prismlauncher >/dev/null || { echo "Prism Launcher is missing, see docs/full.md"; exit 1; }
[ -f game/ready ] || { echo "Start the demo once first: sh $HERE/start.sh"; exit 1; }
if [ ! -f "$D/ours-1" ]; then
  mkdir -p "$D/instances/mehcraft/patches" "$D/instances/mehcraft/minecraft"
  # everything decided already, so Prism doesn't ask: its question windows are taller than Meh's screen
  [ -f "$D/prismlauncher.cfg" ] || cat > "$D/prismlauncher.cfg" <<C
[General]
ConfigVersion=1.3
Language=en_US
ApplicationTheme=system
IconTheme=flat
JavaPath=$J
IgnoreJavaWizard=true
IgnoreJavaCompatibility=true
AutomaticJavaDownload=false
AutomaticJavaSwitch=false
UserAskedAboutAutomaticJavaDownload=true
LowMemWarning=false
MinMemAlloc=64
MaxMemAlloc=320
ShowConsole=false
ShowConsoleOnError=true
TheCat=false
CloseAfterLaunch=true
QuitAfterGameStop=true
C
  cat > "$D/instances/mehcraft/instance.cfg" <<C
[General]
ConfigVersion=1.3
InstanceType=OneSix
name=Mehcraft
iconKey=default
OverrideCommands=true
WrapperCommand=sh "$HERE/handover.sh"
C
  cat > "$D/instances/mehcraft/mmc-pack.json" <<'C'
{ "formatVersion": 1, "components": [ { "uid": "net.minecraft", "version": "26.4.1", "important": true, "cachedName": "Minecraft", "cachedVersion": "26.4.1" } ] }
C
  # Prism only needs to know what to pass on. The game's own files are already here.
  cat > "$D/instances/mehcraft/patches/net.minecraft.json" <<'C'
{ "formatVersion": 1, "name": "Minecraft", "uid": "net.minecraft", "version": "26.4.1", "type": "release", "releaseTime": "2026-12-17T14:36:40+00:00",
  "mainClass": "net.minecraft.client.main.Main", "libraries": [],
  "mainJar": { "name": "com.mojang:minecraft:26.4.1:client", "MMC-hint": "local" }, "compatibleJavaMajors": [25],
  "assetIndex": { "id": "none", "sha1": "6bba695cb75a2567cbe04d6f1522e00dcafde175", "size": 18, "totalSize": 0, "url": "https://raw.githubusercontent.com/persona853/mehcraft/main/pkg2/mehcraft-game/no-files.json" },
  "minecraftArguments": "--username ${auth_player_name} --uuid ${auth_uuid} --accessToken ${auth_access_token}" }
C
  mkdir -p "$D/instances/mehcraft/libraries"; ln -sf "$HERE/game/client.jar" "$D/instances/mehcraft/libraries/minecraft-26.4.1-client.jar"
  # an empty list, otherwise Prism downloads 400 MB of music and languages that Mehcraft leaves out
  touch "$D/ours-1"
fi
[ "$1" = menu ] && exec prismlauncher -d "$D"
L=$D/play.log; : > "$L"; echo "Opening Prism..."
prismlauncher -d "$D" -l mehcraft > "$D/prism.log" 2>&1
[ -s "$L" ] || { echo "The game did not start. Prism says:"; grep -E "Critical|Fatal|Warning" "$D/prism.log" | tail -5 | cut -c1-150; exit 1; }
tail -n +1 -f "$L" & T=$!; while ! grep -q "^DONE" "$L"; do sleep 2; done; sleep 1; kill $T
