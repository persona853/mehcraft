# Which licence is for what

| Part | Licence |
|---|---|
| Our own code: `land/`, `fast/src/`, `tools/`, `java/build.sh`, `pkg2/mehcraft-game/*.sh` and `*.py`, `go`, `full`, `icon`, `why`, `err`, the docs | MIT, see `LICENSE` |
| Changes to Java: `java/java24-32bit.patch` | GPL version 2 with the Classpath Exception, see `java/LICENSE` |
| The finished Java: `java.txz` | GPL version 2 with the Classpath Exception. Texts of all its parts are inside, in `jre-mini/legal` |
| `mehjit.jar`, `mehpatch.jar`, LWJGL's libraries | BSD, see `pkg2/mehcraft-game/licenses/LWJGL.md` |
| The other libraries in `mehcraft.tgz` | their own, see `pkg2/mehcraft-game/licenses` |
| Minecraft | not in here. It belongs to Mojang, and so does everything the tools make out of your copy |

The complete source of the Java is OpenJDK 24.0.2 at the commit in `java/SOURCE` (https://github.com/openjdk/jdk24u) plus the patch. `java/build.sh` builds it.
