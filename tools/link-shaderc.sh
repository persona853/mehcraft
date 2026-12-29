#!/bin/bash
export MEH=${MEH:-$(cd "$(dirname "$(readlink -f "${BASH_SOURCE[0]}")")/.." && pwd)}   # this repo, wherever it is
# Links libshaderc with the SPIRV-Tools and glslang C functions exposed, as LWJGL expects.
B=$MEH/obj/shaderc; O=${1:-$MEH/out/natives/libshaderc.so}; D=/usr/lib
echo '{ global: shaderc_*; spv*; glslang_*; local: *; };' > /tmp/sc.map
A=$(find $B/libshaderc $B/libshaderc_util $B/third_party -name '*.a' ! -name '*combined*' ! -name '*gtest*' ! -name '*gmock*' ! -name '*absl*' ! -name 'libshaderc.a' ! -name '*SPIRV-Tools-shared*')
S=$(find $B/libshaderc/CMakeFiles/shaderc_shared.dir -name '*.o')
g++ -m32 -shared $S -o $O -Wl,--version-script,/tmp/sc.map -Wl,--no-undefined -static-libgcc -static-libstdc++ -Wl,--whole-archive $A -Wl,--no-whole-archive -lpthread -lm && strip --strip-unneeded $O
