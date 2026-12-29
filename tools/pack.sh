#!/bin/bash
# pack.sh: makes mehcraft.tgz and sum from the sources in this folder. Build first: land/build.sh and tools/build-fast.sh
# Ready-made things that are not in git as files (32-bit libraries, world) come out of the mehcraft.tgz that is already here.
set -e; cd "$(dirname "$0")/.."; unset JAVA_TOOL_OPTIONS _JAVA_OPTIONS; N=pkg2/mehcraft-game; W=$(mktemp -d)
tar xzf mehcraft.tgz -C "$W"; O=$W/mehcraft-game; rm -rf "$O/build-scripts"
cp -r $N/. "$O/"; mkdir -p "$O/build-scripts/mehfast"
if [ -f land/libmehland.so ]; then cp land/libmehland.so "$O/natives/"; strip "$O/natives/libmehland.so"; fi
if [ -d fast/tool ] && [ -f fast/mehfast.jar ] && [ -f fast/mehgame.jar ]; then   # mehgame.jar is only made when everything else worked
  cp fast/mehfast.jar "$O/"; jar --create --file "$O/mehtool.jar" --main-class MehPatch -C fast/tool .; fi
cp -r land java tools "$O/build-scripts/"; rm -f "$O"/build-scripts/land/*.so; cp -r fast/src/. "$O/build-scripts/mehfast/"; cp LICENSE NOTICE.md "$O/"
if find "$O" | grep -Ei 'mehgame|client.*\.jar|\.jsa|/assets/'; then echo "STOP: game files in the package"; exit 1; fi
tar czf mehcraft.tgz --owner=0 --group=0 -C "$W" mehcraft-game; sha256sum mehcraft.tgz | cut -c1-16 > sum; rm -rf "$W"; ls -l mehcraft.tgz; cat sum
