#!/bin/bash
export MEH=${MEH:-$(cd "$(dirname "$(readlink -f "${BASH_SOURCE[0]}")")/.." && pwd)}   # this repo, wherever it is
I=$MEH/src/jdk24u/build/jit/jdk/include; [ -f "$I/jni.h" ] || I=$(dirname "$(dirname "$(readlink -f "$(command -v javac)")")")/include
gcc -g -m32 -march=pentium-m -mfpmath=sse -msse2 -mno-sse3 -O3 -ffast-math -fno-math-errno -I$I -I$I/linux -w -o /tmp/bench $MEH/land/bench.c -ldl -lm && taskset -c 0 /tmp/bench $1
