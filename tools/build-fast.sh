#!/bin/bash
cd /home/claude/meh/fast; unset JAVA_TOOL_OPTIONS _JAVA_OPTIONS; J=/usr/lib/jvm/java-25-openjdk-amd64/bin; CP=$(sed 's,/client.jar,/client-meh.jar,' ../game/cp.txt); rm -rf cls tool; mkdir -p cls tool
$J/javac -nowarn -proc:none -cp "$CP" -d cls src/meh/*.java 2>&1 | grep -E "error|\^" ; $J/javac -nowarn -d tool src/MehPatch.java 2>&1 | grep error; $J/jar --create --file mehfast.jar -C cls . 2>/dev/null; rm -f mehgame.jar; $J/java -cp tool MehPatch ../game/client-meh.jar mehgame.jar "$CP" 2>&1 | head -12
