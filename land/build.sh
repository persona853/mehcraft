#!/bin/bash
export MEH=${MEH:-$(cd "$(dirname "$(readlink -f "${BASH_SOURCE[0]}")")/.." && pwd)}   # this repo, wherever it is
cd "$MEH/land"
I=$MEH/src/jdk24u/build/jit/jdk/include; [ -f "$I/jni.h" ] || I=$(dirname "$(dirname "$(readlink -f "$(command -v javac)")")")/include   # any JDK has these files
gcc -m32 -march=pentium-m -mfpmath=sse -msse2 -mno-sse3 -mstackrealign -O3 -ffast-math -fno-math-errno -shared -fno-pic -Wl,-z,notext $FLG -I$I -I$I/linux -o libmehland.so land.c -ldl -lm "$@"
