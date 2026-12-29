#!/bin/bash
I=/home/claude/meh/src/jdk24u/build/jit/jdk/include
gcc -m32 -march=pentium-m -mfpmath=sse -msse2 -mno-sse3 -mstackrealign -O3 -ffast-math -fno-math-errno -shared -fno-pic -Wl,-z,notext $FLG -I$I -I$I/linux -o libmehland.so land.c -ldl -lm "$@"
