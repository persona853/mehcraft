# 32-bit x86, tuned for Meh's Celeron M (Pentium M family): SSE2 yes, SSE3 no
export M32="-m32 -march=pentium-m -mfpmath=sse -msse2 -mno-sse3 -D_FILE_OFFSET_BITS=64"
export PKG_CONFIG_LIBDIR=/usr/lib/i386-linux-gnu/pkgconfig:/usr/share/pkgconfig
export CMK="-G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_SYSTEM_NAME=Linux -DCMAKE_SYSTEM_PROCESSOR=i686 -DCMAKE_LIBRARY_ARCHITECTURE=i386-linux-gnu -DCMAKE_FIND_LIBRARY_CUSTOM_LIB_SUFFIX= -DCMAKE_PREFIX_PATH=/usr/lib/i386-linux-gnu -DCMAKE_POSITION_INDEPENDENT_CODE=ON"
