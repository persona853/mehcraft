#!/bin/bash
# win/build.sh MESA_FOLDER: makes app.zip, base.zip and version.txt for Windows, on Linux. Needs gcc-mingw-w64-x86-64, a JDK 25, zip,
# and the x64 folder of a mesa-dist-win "release-msvc" package (github.com/pal1000/mesa-dist-win). Build first: tools/build-fast.sh
# Without MESA_FOLDER the old base.zip stays.
set -e; cd "$(dirname "$0")/.."; W=$(mktemp -d); J=$(dirname "$(dirname "$(readlink -f "$(command -v javac)")")"); unset JAVA_TOOL_OPTIONS _JAVA_OPTIONS
mkdir -p "$W/inc/GL" "$W/inc/KHR" "$W/app/licenses" "$W/cls" "$W/base"; cp /usr/include/GL/glcorearb.h "$W/inc/GL/"; cp /usr/include/KHR/khrplatform.h "$W/inc/KHR/"
printf '#define JNIEXPORT __declspec(dllexport)\n#define JNIIMPORT __declspec(dllimport)\n#define JNICALL __stdcall\ntypedef int jint; typedef long long jlong; typedef signed char jbyte;\n' > "$W/inc/jni_md.h"
x86_64-w64-mingw32-gcc -O3 -march=x86-64-v2 -ffast-math -fno-math-errno -shared -static -s -I"$W/inc" -I"$J/include" -o "$W/app/mehland.dll" land/land.c -lgdi32
"$J/bin/javac" -nowarn -d "$W/cls" win/src/Mehcraft.java; "$J/bin/jar" --create --file "$W/app/mehwin.jar" -C "$W/cls" .
[ -f fast/mehfast.jar ] && [ -d fast/tool ] || { echo "run tools/build-fast.sh first"; exit 1; }
cp fast/mehfast.jar "$W/app/"; "$J/bin/jar" --create --file "$W/app/mehtool.jar" --main-class MehPatch -C fast/tool .
sed -e 's/^maxFps:.*/maxFps:260/' pkg2/mehcraft-game/options-low.txt > "$W/app/options.txt"; echo 'inactivityFpsLimit:"minimized"' >> "$W/app/options.txt"
cp LICENSE NOTICE.md "$W/app/licenses/"; rm -f win/app.zip; (cd "$W/app" && zip -q -X -r - .) > win/app.zip
if [ -n "$1" ]; then cp "$1/opengl32.dll" "$1/libgallium_wgl.dll" "$W/base/"; cp win/MESA-LICENSE.txt "$W/base/"; mkdir "$W/t"; tar xzf mehcraft.tgz -C "$W/t" mehcraft-game/world.tgz; tar xzf "$W/t/mehcraft-game/world.tgz" -C "$W/t"; (cd "$W/t" && zip -q -X -r - Demo_World) > "$W/base/world.zip"; (cd "$W/base" && zip -q -X -r - .) > win/base.zip; fi
if unzip -l win/app.zip | grep -Ei 'mehgame|client.*\.jar|\.jsa'; then echo "STOP: game files in the package"; rm win/app.zip; exit 1; fi
for n in app base; do echo "$n $(sha256sum win/$n.zip | cut -d' ' -f1)"; done > win/version.txt; cat win/version.txt; rm -rf "$W"
