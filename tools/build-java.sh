#!/bin/bash
export MEH=${MEH:-$(cd "$(dirname "$(readlink -f "${BASH_SOURCE[0]}")")/.." && pwd)}   # this repo, wherever it is
# Compiles LWJGL 3.4.3's Java side (for testing the 32-bit natives) into one multi-release jar.
set -e; unset JAVA_TOOL_OPTIONS _JAVA_OPTIONS
S=$MEH/src; M=$S/lwjgl3/modules/lwjgl; W=$MEH/obj/java; J=/usr/lib/jvm/java-25-openjdk-amd64/bin
rm -rf $W; mkdir -p $W/js $W/c $W/v11 $W/v25
find $S/jspecify/src/main/java/org -name '*.java' > $W/js.txt; $J/javac -nowarn -d $W/js @$W/js.txt
for m in core sdl opengl stb openal freetype jemalloc spvc shaderc vma vulkan; do find $M/$m/src/main/java $M/$m/src/generated/java -name '*.java' ! -name module-info.java 2>/dev/null || true; done > $W/base.txt
X="--add-exports java.base/jdk.internal.misc=ALL-UNNAMED --add-exports java.base/jdk.internal.access=ALL-UNNAMED --add-exports java.base/jdk.internal.vm.annotation=ALL-UNNAMED"
$J/javac -J-Xmx3g -nowarn -proc:none -XDignore.symbol.file -encoding UTF-8 $X -cp $W/js -d $W/c @$W/base.txt 2>&1 | grep -v "^Note\|warning" | head -20
find $M/core11/src/main/java -name '*.java' > $W/v11.txt; $J/javac -nowarn -proc:none -XDignore.symbol.file $X -cp $W/js:$W/c -d $W/v11 @$W/v11.txt 2>&1 | grep -v "^Note\|warning" | head
find $M/core25/src/main/java $M/core25/src/generated/java -name '*.java' ! -name '*26*' ! -name '*27*' > $W/v25.txt
$J/javac -nowarn -proc:none -XDignore.symbol.file $X -cp $W/js:$W/v11:$W/c -d $W/v25 @$W/v25.txt 2>&1 | grep -v "^Note\|warning" | head -30
printf 'Multi-Release: true\nEnable-Native-Access: ALL-UNNAMED\n' > $W/mf.txt
$J/jar --create --file $MEH/obj/lwjgl-test.jar --manifest $W/mf.txt -C $W/c . -C $W/js . --release 11 -C $W/v11 . --release 25 -C $W/v25 . 2>&1 | grep -v -i warning | head -5
ls -l $MEH/obj/lwjgl-test.jar
