#!/bin/bash
export MEH=${MEH:-$(cd "$(dirname "$(readlink -f "${BASH_SOURCE[0]}")")/.." && pwd)}   # this repo, wherever it is
# Builds LWJGL 3.4.3's own native libraries for 32-bit x86 Linux (SSE2 only, no SSE3).
# Flags follow config/linux/build.xml from the LWJGL source.
set -e
R=${1:?lwjgl3 source}; OUT=${2:?out dir}; OBJ=${3:?obj dir}
M=$(cd "$R" && pwd)/modules/lwjgl; JH=/usr/lib/jvm/java-25-openjdk-amd64/include
VS=$(cd "$R" && pwd)/config/linux/version.script
C="-m32 -march=pentium-m -mfpmath=sse -msse -msse2 -mno-sse3 -O2 -fPIC -pthread -DNDEBUG -DLWJGL_LINUX -DLWJGL_x86 -U_FORTIFY_SOURCE -D_FORTIFY_SOURCE=0 -D_GNU_SOURCE -D_FILE_OFFSET_BITS=64 -I$JH -I$JH/linux -I$M/core/src/main/c -I$M/core/src/main/c/linux"
mkdir -p "$OUT" "$OBJ"
cc1() { # module lang flags files...
  local mod=$1 lang=$2 fl=$3; shift 3; mkdir -p "$OBJ/$mod"
  local cmd="gcc -std=gnu11"; [ "$lang" = cpp ] && cmd="g++ -std=gnu++2a"
  printf '%s\n' "$@" | xargs -P 2 -I{} sh -c "$cmd -c $C $fl {} -o $OBJ/$mod/\$(basename {} | sed 's/\.[a-z]*\$//').o"
}
ln1() { local mod=$1 name=$2 ld=$3; shift 3
  $ld -shared -m32 -z noexecstack -O2 -fPIC -pthread -o "$OUT/lib$name.so" -Wl,--no-undefined -Wl,--version-script,"$VS" "$OBJ/$mod"/*.o "$@"; strip "$OUT/lib$name.so"; }
U=$M/core/src/main/c/linux/liburing
cc1 core c "-I$U -I$U/include -DCONFIG_HAVE_MEMFD_CREATE" $U/*.c
cc1 core c "-I$M/core/src/main/c/libffi -I$M/core/src/main/c/libffi/x86 -I$U -I$U/include" $M/core/src/main/c/*.c $M/core/src/generated/c/*.c $M/core/src/generated/c/linux/*.c
ln1 core lwjgl gcc ${LIBFFI:-$MEH/obj/libffi/.libs/libffi.a} -ldl
cc1 opengl c "-I$M/opengl/src/main/c" $(ls $M/opengl/src/generated/c/*.c | grep -v WGL)
ln1 opengl lwjgl_opengl gcc
cc1 stb c "-isystem$M/stb/src/main/c" $M/stb/src/generated/c/*.c
ln1 stb lwjgl_stb gcc -lm
cc1 vma cpp "-I$M/vma/src/main/c -I$M/vulkan/src/main/c" $M/vma/src/generated/c/*.cpp
ln1 vma lwjgl_vma g++ 
ls -l "$OUT"
