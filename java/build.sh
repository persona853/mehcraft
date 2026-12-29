#!/bin/bash
# Builds Meh's Java: OpenJDK 24.0.2 for 32-bit x86, with its compilers, able to run Java 25 programs. See docs/java.md.
#   bash java/build.sh FOLDER BOOT      FOLDER: where to work (the source and the build take a few GB). BOOT: a normal 64-bit JDK 24
# On 64-bit Ubuntu/Debian it needs gcc-multilib, g++-multilib, autoconf, make, zip, unzip and some 32-bit development files. "configure" says which ones are missing.
set -e; unset JAVA_TOOL_OPTIONS _JAVA_OPTIONS; HERE=$(cd "$(dirname "$0")" && pwd); D=${1:?folder}; BOOT=$(cd "${2:?JDK 24 to build with}" && pwd); mkdir -p "$D"; cd "$D"
[ -d jdk24u ] || { mkdir jdk24u; cd jdk24u; git init -q; git fetch -q --depth 1 https://github.com/openjdk/jdk24u "$(cat "$HERE/SOURCE")"; git checkout -q FETCH_HEAD; git apply "$HERE/java24-32bit.patch"; cd ..; }
cd jdk24u; F="-march=pentium-m -mtune=pentium-m -msse2 -mno-sse3 -mstackrealign"
bash configure --with-conf-name=jit --with-boot-jdk="$BOOT" --with-jvm-variants=server --with-jvm-features=-shenandoahgc,-parallelgc,-epsilongc \
  --with-target-bits=32 --enable-headless-only --with-debug-level=release --with-native-debug-symbols=none --disable-warnings-as-errors \
  --with-extra-cflags="$F" --with-extra-cxxflags="$F" --with-version-pre= --with-version-build=1 --with-version-opt=meh \
  --enable-deprecated-ports=yes --enable-fallback-linker
make CONF_NAME=jit JAVA_WARNINGS_ARE_ERRORS= legacy-jre-image
# Only the parts Minecraft uses. The 32-bit jlink fails here, the 64-bit one of the same version works fine.
M=java.base,java.compiler,java.datatransfer,java.xml,java.prefs,java.desktop,java.logging,java.management,java.security.sasl,java.naming,java.net.http,java.scripting,java.security.jgss,java.transaction.xa,java.sql,jdk.crypto.ec,jdk.httpserver,jdk.jfr,jdk.management,jdk.naming.dns,jdk.net,jdk.security.auth,jdk.unsupported,jdk.zipfs
rm -rf ../jre-mini; "$BOOT/bin/jlink" --module-path build/jit/images/jmods --add-modules $M --no-header-files --no-man-pages --strip-java-debug-attributes --output ../jre-mini
cd ..; tar cJf java.txz --owner=0 --group=0 jre-mini; sha256sum java.txz | cut -c1-16 > java.sum; ls -l java.txz; cat java.sum
