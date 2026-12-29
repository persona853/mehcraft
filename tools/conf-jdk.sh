#!/bin/bash
export MEH=${MEH:-$(cd "$(dirname "$(readlink -f "${BASH_SOURCE[0]}")")/.." && pwd)}   # this repo, wherever it is
# conf-jdk.sh "extra compile flags" "extra link flags"
cd $MEH/src/jdk25u; unset JAVA_TOOL_OPTIONS _JAVA_OPTIONS; F="-march=pentium-m -mtune=pentium-m -msse2 -mno-sse3 $1"
PKG_CONFIG_LIBDIR=/usr/lib/i386-linux-gnu/pkgconfig:/usr/share/pkgconfig bash configure --with-conf-name=meh --with-boot-jdk=/usr/lib/jvm/java-25-openjdk-amd64 --with-jvm-variants=zero --with-target-bits=32 --enable-headless-only --with-debug-level=release --with-native-debug-symbols=none --disable-warnings-as-errors --with-extra-cflags="$F" --with-extra-cxxflags="$F" --with-extra-ldflags="$2" --with-version-pre= --with-version-build=2 --with-version-opt=1-meh --with-jobs=2 --disable-precompiled-headers > /tmp/conf.log 2>&1; echo conf $?
