#!/bin/bash
export MEH=${MEH:-$(cd "$(dirname "$(readlink -f "${BASH_SOURCE[0]}")")/.." && pwd)}   # this repo, wherever it is
# Builds the third-party libraries LWJGL loads, for 32-bit x86 (SSE2 only).
. "$MEH/tools/env32.sh"
S=$MEH/src; B=$MEH/obj; O=$MEH/out/natives; L=/tmp/deps; mkdir -p $L
FL=(-DCMAKE_C_FLAGS="$M32" -DCMAKE_CXX_FLAGS="$M32" -DCMAKE_ASM_FLAGS="-m32")
SL="-static-libgcc -static-libstdc++"
one() { local n=$1; shift; if "$@" > $L/$n.log 2>&1; then echo "$n OK"; else echo "$n FAILED"; grep -iE "error|not found" $L/$n.log | head -8; tail -5 $L/$n.log; fi; }
put() { cp -L "$1" "$O/$2" && strip --strip-unneeded "$O/$2"; }
sdl() { cmake -S $S/SDL -B $B/sdl $CMK "${FL[@]}" -DSDL_SHARED=ON -DSDL_STATIC=OFF -DSDL_TESTS=OFF -DSDL_EXAMPLES=OFF -DSDL_INSTALL=OFF -DSDL_X11=ON -DSDL_WAYLAND=OFF -DSDL_SSE3=OFF -DSDL_SSE4_1=OFF -DSDL_SSE4_2=OFF -DSDL_AVX=OFF -DSDL_AVX2=OFF -DSDL_AVX512F=OFF -DSDL_CAMERA=OFF -DSDL_KMSDRM=OFF && cmake --build $B/sdl -j2 && put $B/sdl/libSDL3.so.0 libSDL3.so; }
openal() { cmake -S $S/openal-soft -B $B/openal $CMK "${FL[@]}" -DCMAKE_SHARED_LINKER_FLAGS="$SL" -DALSOFT_UTILS=OFF -DALSOFT_EXAMPLES=OFF -DALSOFT_TESTS=OFF -DALSOFT_INSTALL=OFF -DALSOFT_REQUIRE_ALSA=ON -DALSOFT_BACKEND_PIPEWIRE=OFF -DALSOFT_BACKEND_PULSEAUDIO=OFF -DALSOFT_BACKEND_JACK=OFF -DALSOFT_CPUEXT_SSE3=OFF -DALSOFT_CPUEXT_SSE4_1=OFF && cmake --build $B/openal -j2 && put $B/openal/libopenal.so.1 libopenal.so; }
freetype() { cmake -S $S/freetype -B $B/freetype $CMK "${FL[@]}" -DBUILD_SHARED_LIBS=ON -DFT_DISABLE_ZLIB=ON -DFT_DISABLE_BZIP2=ON -DFT_DISABLE_PNG=ON -DFT_DISABLE_HARFBUZZ=ON -DFT_DISABLE_BROTLI=ON && cmake --build $B/freetype -j2 && put $B/freetype/libfreetype.so.6 libfreetype.so; }
jemalloc() { cd $S/jemalloc && autoconf && rm -rf $B/jemalloc && mkdir -p $B/jemalloc && cd $B/jemalloc && $S/jemalloc/configure --host=i686-pc-linux-gnu --srcdir=$S/jemalloc CC="gcc -m32" CXX="g++ -m32" CFLAGS="-O2 $M32" --disable-cxx --disable-stats --disable-prof --disable-initial-exec-tls --with-jemalloc-prefix=je_ && make -j2 build_lib_shared && put lib/libjemalloc.so.2 libjemalloc.so; }
spvc() { cmake -S $S/SPIRV-Cross -B $B/spvc $CMK "${FL[@]}" -DCMAKE_SHARED_LINKER_FLAGS="$SL" -DSPIRV_CROSS_SHARED=ON -DSPIRV_CROSS_STATIC=ON -DSPIRV_CROSS_CLI=OFF -DSPIRV_CROSS_ENABLE_TESTS=OFF && cmake --build $B/spvc -j2 && put $(ls $B/spvc/libspirv-cross-c-shared.so.0) libspirv-cross.so; }
shaderc() { cmake -S $S/shaderc -B $B/shaderc $CMK "${FL[@]}" -DCMAKE_SHARED_LINKER_FLAGS="$SL" -DSHADERC_SKIP_TESTS=ON -DSHADERC_SKIP_EXAMPLES=ON -DSHADERC_SKIP_COPYRIGHT_CHECK=ON -DSPIRV_SKIP_TESTS=ON -DSPIRV_SKIP_EXECUTABLES=ON -DENABLE_GLSLANG_BINARIES=OFF -DSPIRV_WERROR=OFF && cmake --build $B/shaderc -j2 --target shaderc_shared && put $(ls $B/shaderc/libshaderc/libshaderc_shared.so.1) libshaderc.so; }
for n in ${@:-freetype jemalloc sdl openal spvc}; do one $n $n; done
