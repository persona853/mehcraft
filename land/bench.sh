I=/home/claude/meh/src/jdk24u/build/jit/jdk/include
gcc -g -m32 -march=pentium-m -mfpmath=sse -msse2 -mno-sse3 -O3 -ffast-math -fno-math-errno -I$I -I$I/linux -w -o /tmp/bench /home/claude/meh/land/bench.c -ldl -lm && taskset -c 0 /tmp/bench $1
