/* SPDX-License-Identifier: MIT. Copyright (c) 2026 persona853 */
import java.io.*; import java.net.URI; import java.net.http.*; import java.nio.file.*; import java.security.MessageDigest; import java.util.*; import java.util.concurrent.*; import java.util.regex.*; import java.util.zip.*;

/** Mehcraft for Windows, 64-bit. First run: gets Minecraft from Mojang, changes your own copy, starts it.
 *  Runs as: java -cp mehwin.jar Mehcraft FOLDER [gpu]. Inside the game's own process it is started as "Mehcraft in-game ...". */
public class Mehcraft {
    static final String ID = "26.4.1", SHA = "2e78ccd27d8b41f8450ba452a9d47689ee544578", LIST = "https://piston-meta.mojang.com/v1/packages/" + SHA + "/" + ID + ".json";
    static final HttpClient WEB = HttpClient.newBuilder().followRedirects(HttpClient.Redirect.NORMAL).build();

    public static void main(String[] a) throws Exception {
        if (a.length > 0 && a[0].equals("in-game")) { inGame(Arrays.copyOfRange(a, 1, a.length)); return; }
        Path app = Path.of(Mehcraft.class.getProtectionDomain().getCodeSource().getLocation().toURI()).getParent(), home = Path.of(a[0]).toAbsolutePath(), game = home.resolve("game"), run = game.resolve("run");
        boolean gpu = a.length > 1 && a[1].equalsIgnoreCase("gpu"); Files.createDirectories(run.resolve("saves"));
        try { System.exit(play(app, home, game, run, gpu)); }
        catch (Stop s) { System.out.println("\n" + s.getMessage()); System.exit(1); }
    }
    static class Stop extends Exception { Stop(String s) { super(s); } }

    /** The game's process. Loading Mesa first makes Windows use it for everybody who asks for "opengl32.dll" later. */
    static void inGame(String[] a) throws Exception {
        String m = System.getProperty("meh.mesa"); if (m != null) { System.load(m + "/libgallium_wgl.dll"); System.load(m + "/opengl32.dll"); }
        Class.forName("net.minecraft.client.main.Main").getMethod("main", String[].class).invoke(null, (Object) a);
    }

    static int play(Path app, Path home, Path game, Path run, boolean gpu) throws Exception {
        Path cpFile = game.resolve("cp.txt"), client = game.resolve("client-meh.jar"), mine = game.resolve("mehgame.jar"), id = game.resolve("mehgame.id");
        if (!Files.exists(game.resolve("ready"))) {
            System.out.println("[1] Getting Minecraft from Mojang (about 200 MB, only the first time)"); download(game, cpFile);
            System.out.println("[2] Preparing it"); strip(game.resolve("client.jar"), client); Files.writeString(game.resolve("ready"), "");
        }
        StringBuilder cp = new StringBuilder(); for (String s : Files.readString(cpFile).split("\n")) cp.append(cp.isEmpty() ? "" : ";").append(game.resolve(s));
        String java = Path.of(System.getProperty("java.home"), "bin", "java.exe").toString(), want = sum(app.resolve("mehtool.jar"), "SHA-256") + sum(app.resolve("mehfast.jar"), "SHA-256");
        if (!Files.exists(mine) || !Files.exists(id) || !Files.readString(id).equals(want)) {
            System.out.println("[3] Teaching your copy of the game to be fast"); Files.deleteIfExists(id);
            Path args = game.resolve("patch.args"); Files.writeString(args, "-cp\n" + q(app.resolve("mehtool.jar") + "") + "\nMehPatch\n" + q(client + "") + "\n" + q(mine + "") + "\n" + q(cp + "") + "\n");
            if (new ProcessBuilder(java, "@" + args).inheritIO().start().waitFor() != 0 || !Files.exists(mine)) throw new Stop("That did not work. The reason is above.");
            Files.writeString(id, want); Files.deleteIfExists(game.resolve("fast.jsa"));
        }
        if (!Files.exists(run.resolve("options.txt"))) Files.copy(app.resolve("options.txt"), run.resolve("options.txt"));
        Path world = run.resolve("saves/Demo_World"); if (!Files.exists(world)) unzip(home.resolve("base/world.zip"), run.resolve("saves"));

        List<String> o = new ArrayList<>(List.of("-Xms1g", "-Xmx2g", "-Xmn600m", "-Xss1M", "-XX:+UseSerialGC", "-XX:+AlwaysPreTouch", "-XX:+UseCompactObjectHeaders", "-XX:+AutoCreateSharedArchive", "-XX:SharedArchiveFile=" + game.resolve("fast.jsa"),
            "--enable-native-access=ALL-UNNAMED", "--sun-misc-unsafe-memory-access=allow", "--add-exports", "java.base/jdk.internal.misc=ALL-UNNAMED", "-Dorg.lwjgl.util.NoChecks=true", "-Dmeh.smooth=true", "-Dmeh.land=" + app.resolve("mehland.dll")));
        String px = System.getenv("PIXELS"); o.add("-Dmeh.pixels=" + (px == null ? "2" : px));
        if (gpu) o.add("-Dmeh.gl=true"); else o.add("-Dmeh.mesa=" + home.resolve("base"));
        o.addAll(List.of("-cp", app.resolve("mehwin.jar") + ";" + app.resolve("mehfast.jar") + ";" + mine + ";" + cp, "Mehcraft", "in-game", "--username", "Meh", "--uuid", "00000000000000000000000000000000", "--accessToken", "0", "--demo",
            "--version", ID, "--gameDir", run + "", "--assetsDir", game.resolve("assets") + "", "--assetIndex", "36", "--versionType", "release", "--width", env("W", "640"), "--height", env("H", "360")));
        StringBuilder b = new StringBuilder(); for (String s : o) b.append(q(s)).append('\n'); Path args = game.resolve("start.args"); Files.writeString(args, b);
        System.out.println(gpu ? "[4] Starting, the graphics card draws" : "[4] Starting, Mehcraft draws everything on the processor"); long t = System.nanoTime(); Path log = run.resolve("out.log");
        ProcessBuilder p = new ProcessBuilder(java, "@" + args).directory(run.toFile()).redirectErrorStream(true); if (!gpu) p.environment().put("GALLIUM_DRIVER", "llvmpipe"); Process g = p.start(); g.getOutputStream().close();
        double best = 0;
        try (BufferedReader r = g.inputReader(); PrintWriter w = new PrintWriter(Files.newBufferedWriter(log), true)) {
            for (String l; (l = r.readLine()) != null; ) { w.println(l);
                if (l.contains("TITLE SCREEN")) System.out.printf("    Title screen after %.0f s%n", (System.nanoTime() - t) / 1e9);
                Matcher m = Pattern.compile("\\[mehfast\\] fps ([0-9.]+)").matcher(l); if (m.find()) { double f = Double.parseDouble(m.group(1)); if (f > best) best = f; System.out.printf(Locale.ROOT, "    %.0f FPS   (best 10 seconds so far: %.0f)%n", f, best); }
                else if (l.contains("sent to Windows") || l.contains("ms per picture") || l.contains("no block renderer") || l.contains("cannot draw straight")) System.out.println("      " + l.replaceFirst(".*\\[mehfast\\] ", "")); } }
        int c = g.waitFor(); System.out.println("Game closed, code " + c);
        if (c != 0) { List<String> all = Files.readAllLines(log); System.out.println("=== what went wrong (all of it: " + log + ") ==="); all.stream().filter(l -> !l.startsWith("\tat ")).skip(Math.max(0, all.stream().filter(l -> !l.startsWith("\tat ")).count() - 15)).forEach(System.out::println); }
        return c;
    }
    static String env(String k, String d) { String v = System.getenv(k); return v == null || !v.matches("[0-9]{2,4}") ? d : v; }
    /** Java's own argument files: in quotes, and with / because \ has a meaning there. */
    static String q(String s) { return "\"" + s.replace('\\', '/').replace("\"", "\\\"") + "\""; }

    // ---- downloads: only from Mojang, every file is checked
    record Job(String url, Path to, String sha) {}
    static String sum(Path p, String kind) throws Exception { return HexFormat.of().formatHex(MessageDigest.getInstance(kind).digest(Files.readAllBytes(p))); }
    static void get(Job j) throws Exception {
        if (Files.exists(j.to) && sum(j.to, "SHA-1").equals(j.sha)) return;
        Files.createDirectories(j.to.getParent()); Path part = Path.of(j.to + ".part"); String why = "";
        for (int i = 0; i < 5; i++) try {
            var r = WEB.send(HttpRequest.newBuilder(URI.create(j.url)).timeout(java.time.Duration.ofMinutes(5)).build(), HttpResponse.BodyHandlers.ofFile(part)); if (r.statusCode() != 200) { why = "answer " + r.statusCode(); continue; }
            if (sum(part, "SHA-1").equals(j.sha)) { Files.move(part, j.to, StandardCopyOption.REPLACE_EXISTING); return; } why = "wrong checksum";
        } catch (IOException e) { why = e + ""; Thread.sleep(500); }
        throw new Stop("Could not get " + j.url + " (" + why + "). Is the internet on? Just start it again.");
    }
    static void download(Path g, Path cpFile) throws Exception {
        Path list = g.resolve(ID + ".json"); get(new Job(LIST, list, SHA)); Map<?, ?> v = (Map<?, ?>) new Json(Files.readString(list)).value(); List<Job> jobs = new ArrayList<>(); List<String> cp = new ArrayList<>();
        for (Object x : (List<?>) v.get("libraries")) { Map<?, ?> l = (Map<?, ?>) x, d = (Map<?, ?>) l.get("downloads"), f = d == null ? null : (Map<?, ?>) d.get("artifact"); String n = "" + l.get("name"); if (f == null || !allowed((List<?>) l.get("rules")) || n.matches(".*natives-(windows-(arm64|x86)|linux.*|macos.*)$")) continue;
            String p = "libraries/" + f.get("path"); jobs.add(new Job("" + f.get("url"), safe(g, p), "" + f.get("sha1"))); cp.add(p); }
        Map<?, ?> c = (Map<?, ?>) ((Map<?, ?>) v.get("downloads")).get("client"), ai = (Map<?, ?>) v.get("assetIndex"); jobs.add(new Job("" + c.get("url"), g.resolve("client.jar"), "" + c.get("sha1"))); cp.add("client-meh.jar");
        Path ip = safe(g, "assets/indexes/" + ai.get("id") + ".json"); get(new Job("" + ai.get("url"), ip, "" + ai.get("sha1")));
        for (var e : ((Map<?, ?>) ((Map<?, ?>) new Json(Files.readString(ip)).value()).get("objects")).entrySet()) { if ((e.getKey() + "").endsWith(".ogg")) continue;   // 366 MB of sounds, Mehcraft stays silent
            String h = "" + ((Map<?, ?>) e.getValue()).get("hash"), s = h.substring(0, 2) + "/" + h; jobs.add(new Job("https://resources.download.minecraft.net/" + s, safe(g, "assets/objects/" + s), h)); }
        try (ExecutorService ex = Executors.newFixedThreadPool(12)) { List<Future<?>> all = new ArrayList<>(); for (Job j : jobs) all.add(ex.submit(() -> { get(j); return null; })); int i = 0;
            for (Future<?> f : all) { try { f.get(); } catch (ExecutionException e) { ex.shutdownNow(); throw e.getCause() instanceof Exception x ? x : e; } if (++i % 25 == 0 || i == all.size()) System.out.print("\r    file " + i + " of " + all.size() + " "); } }
        System.out.println(); Files.writeString(cpFile, String.join("\n", cp));
    }
    static Path safe(Path g, String p) throws Stop { Path r = g.resolve(p).normalize(); if (!r.startsWith(g.normalize())) throw new Stop("strange file name: " + p); return r; }
    static boolean allowed(List<?> rules) {
        if (rules == null) return true; boolean ok = false;
        for (Object x : rules) { Map<?, ?> r = (Map<?, ?>) x, os = (Map<?, ?>) r.get("os"); if (os == null || (os.get("name") == null || os.get("name").equals("windows")) && (os.get("arch") == null || os.get("arch").equals("x86_64"))) ok = "allow".equals(r.get("action")); } return ok;
    }
    /** A copy of the game without Mojang's signature, because the changed classes would not fit it any more. Everything else stays as it is. */
    static void strip(Path from, Path to) throws IOException {
        Path tmp = Path.of(to + ".tmp");
        try (ZipFile i = new ZipFile(from.toFile()); ZipOutputStream o = new ZipOutputStream(new BufferedOutputStream(Files.newOutputStream(tmp)))) {
            for (var e : Collections.list(i.entries())) { String n = e.getName(); if (n.matches("META-INF/[^/]+\\.(SF|RSA|DSA|EC)")) continue; byte[] d = i.getInputStream(e).readAllBytes();
                if (n.equals("META-INF/MANIFEST.MF")) d = (new String(d, "UTF-8").split("\r?\n\r?\n")[0] + "\r\n\r\n").getBytes("UTF-8"); o.putNextEntry(new ZipEntry(n)); o.write(d); o.closeEntry(); } }
        Files.move(tmp, to, StandardCopyOption.REPLACE_EXISTING);
    }
    static void unzip(Path zip, Path to) throws Exception {
        try (ZipInputStream z = new ZipInputStream(new BufferedInputStream(Files.newInputStream(zip)))) { for (ZipEntry e; (e = z.getNextEntry()) != null; ) { Path p = safe(to, e.getName()); if (e.isDirectory()) Files.createDirectories(p); else { Files.createDirectories(p.getParent()); Files.copy(z, p, StandardCopyOption.REPLACE_EXISTING); } } }
    }
    /** Just enough JSON for Mojang's two lists. */
    static class Json { final String s; int i; Json(String s) { this.s = s; }
        char next() { while (Character.isWhitespace(s.charAt(i))) i++; return s.charAt(i); }
        Object value() { char c = next();
            if (c == '{') { Map<String, Object> m = new LinkedHashMap<>(); i++; if (next() == '}') { i++; return m; } for (;;) { next(); String k = text(); next(); i++; m.put(k, value()); if (next() == ',') { i++; continue; } i++; return m; } }
            if (c == '[') { List<Object> l = new ArrayList<>(); i++; if (next() == ']') { i++; return l; } for (;;) { l.add(value()); if (next() == ',') { i++; continue; } i++; return l; } }
            if (c == '"') return text(); int a = i; while (i < s.length() && ",]} \r\n\t".indexOf(s.charAt(i)) < 0) i++; return s.substring(a, i); }
        String text() { StringBuilder b = new StringBuilder(); for (i++; s.charAt(i) != '"'; i++) { char c = s.charAt(i); if (c == '\\') { c = s.charAt(++i); if (c == 'u') { c = (char) Integer.parseInt(s.substring(i + 1, i + 5), 16); i += 4; } else c = c == 'n' ? '\n' : c == 't' ? '\t' : c == 'r' ? '\r' : c == 'b' ? '\b' : c == 'f' ? '\f' : c; } b.append(c); } i++; return b.toString(); }
    }
}
