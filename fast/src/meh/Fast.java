/* SPDX-License-Identifier: MIT. Copyright (c) 2026 persona853 */ package meh;

import com.mojang.blaze3d.font.GlyphProvider;
import com.mojang.blaze3d.platform.NativeImage;
import com.mojang.datafixers.DSL;
import com.mojang.datafixers.DataFixer;
import com.mojang.datafixers.schemas.Schema;
import com.mojang.serialization.Dynamic;
import java.util.*;
import java.util.concurrent.*;
import java.util.function.Function;
import net.minecraft.client.Minecraft;
import net.minecraft.core.registries.BuiltInRegistries;
import net.minecraft.server.packs.resources.PreparableReloadListener;
import net.minecraft.util.datafix.DataFixers;
import net.minecraft.world.level.block.Block;
import net.minecraft.world.level.block.state.BlockState;
import net.minecraft.world.level.block.state.properties.Property;
import net.minecraft.world.phys.shapes.VoxelShape;
import org.lwjgl.system.MemoryUtil;

/** Makes Minecraft reach its menu sooner: work that only a world needs waits until a world is opened. */
public final class Fast {
    /** True until the first world or server is opened. */
    public static volatile boolean menu = !Boolean.getBoolean("meh.full");
    private static final boolean FULL = Boolean.getBoolean("meh.full");
    private static boolean rest;

    // ---- block shapes: worked out when somebody asks for them

    public static Function<BlockState, VoxelShape> lazy(Function<BlockState, VoxelShape> make) {
        Map<BlockState, VoxelShape> known = new ConcurrentHashMap<>(4);
        return s -> { VoxelShape v = known.get(s); if (v == null) { v = make.apply(s); VoxelShape o = known.putIfAbsent(s, v); if (o != null) v = o; } return v; };
    }

    /** Same, but these properties do not change the shape. */
    @SuppressWarnings({"unchecked", "rawtypes"})
    public static Function<BlockState, VoxelShape> lazy(Function<BlockState, VoxelShape> make, Property<?>[] ignored) {
        Function<BlockState, VoxelShape> f = lazy(make);
        return s -> { for (Property p : ignored) s = (BlockState) s.setValue(p, (Comparable) p.getPossibleValues().getFirst()); return f.apply(s); };
    }

    /** The per block numbers (solid? how dark? how tall?) that the game normally works out for all 30,000 block states at once.
     *  Now each one is worked out the first time somebody asks. initCache marks the block state as done at its end. */
    private static final Set<Object> BUSY = Collections.newSetFromMap(new IdentityHashMap<>());
    public static void state(net.minecraft.world.level.block.state.BlockBehaviour.BlockStateBase s) {
        synchronized (BUSY) {
            if (!BUSY.add(s)) return;   // it is asking itself while being worked out: same answer as in the normal game
            try { s.initCache(); } finally { BUSY.remove(s); }
        }
    }

    // ---- resources: the menu only needs a few of the loaders

    private static final Set<String> LATER = Set.of("SoundManager", "GrassColorReloadListener", "FoliageColorReloadListener", "DryFoliageColorReloadListener",
        "ModelManager", "EquipmentAssetManager", "EntityRenderDispatcher", "BlockEntityRenderDispatcher", "ParticleResources", "WaypointStyleManager",
        "CloudRenderer", "LevelExtractor", "LevelRenderer");

    public static List<PreparableReloadListener> listeners(List<PreparableReloadListener> all) {
        if (!menu && !rest) return all;
        List<PreparableReloadListener> now = new ArrayList<>(); List<String> later = new ArrayList<>(), names = new ArrayList<>(); boolean client = false;
        for (PreparableReloadListener l : all) {
            String n = l.getClass().getName(); n = n.substring(n.lastIndexOf('.') + 1); int d = n.indexOf('$'); String base = d > 0 ? n.substring(0, d) : n;
            if (base.equals("LanguageManager")) client = true;
            if (LATER.contains(base)) later.add(n); else { now.add(l); names.add(n); }
        }
        if (!client) return all;
        if (rest) {
            rest = false; now.clear();
            for (PreparableReloadListener l : all) { String n = l.getClass().getName(); n = n.substring(n.lastIndexOf('.') + 1); int d = n.indexOf('$'); if (d > 0) n = n.substring(0, d); if (LATER.contains(n) || n.equals("AtlasManager")) now.add(l); }
            System.out.println("[mehfast] world loads the other " + now.size());
            return now;
        }
        System.out.println("[mehfast] menu loads " + names + ", a world also loads " + later);
        return now;
    }

    /** The loading screen is over. */
    public static void ready() {
        // The game asks for the time dozens of times per picture, through SDL and a slow bridge to C. Java's own clock is the same one
        if (!FULL) try { long d = net.minecraft.util.Util.getNanos() - System.nanoTime(); var f = net.minecraft.util.Util.class.getDeclaredField("timeSource"); f.setAccessible(true); net.minecraft.util.TimeSource.NanoTimeSource n = () -> System.nanoTime() + d; f.set(null, n); } catch (Throwable x) { System.out.println("[mehfast] slow clock stays: " + x); }
        System.out.println("[mehfast] TITLE SCREEN"); }

    /** Only the menu's own texture sheet is filled at first. */
    public static boolean skipAtlas(Object id) { return menu && !String.valueOf(id).endsWith(":gui"); }

    public static GlyphProvider noGlyphs() { return FULL ? null : new com.mojang.blaze3d.font.SpaceProvider(Map.of(0x202F, 4f, 0xA0, 4f)); }   // only the two special spaces that times and dates use

    public static void clicked() { System.out.println("[mehfast] OPENING A WORLD"); }

    /** Called before a world or server opens. True: everything is loading first, then "then" opens it. */
    public static boolean before(Minecraft mc, Runnable then) {
        if (!menu) return false;
        menu = false; rest = true;
        System.out.println("[mehfast] WORLD RULES READY");
        mc.reloadResourcePacks().thenRunAsync(then, mc);
        return true;
    }

    /** Shaders are compiled when something draws with them, not all of them up front. */
    public static <T> java.util.stream.Stream<T> shaders(java.util.stream.Stream<T> all) { return menu ? java.util.stream.Stream.empty() : all; }

    /** Copies whole rows of a picture at once, flipped if asked. False: let the game do it its own way. */
    public static boolean copyRect(NativeImage from, NativeImage to, int x, int y, int tx, int ty, int w, int h, boolean mx, boolean my) {
        if (from == to || w <= 0 || h <= 0 || from.format().components() != 4 || to.format().components() != 4) return false;
        if (x < 0 || y < 0 || tx < 0 || ty < 0 || x + w > from.getWidth() || y + h > from.getHeight() || tx + w > to.getWidth() || ty + h > to.getHeight()) return false;
        long a = from.getPointer(), b = to.getPointer(), as = from.getWidth() * 4L, bs = to.getWidth() * 4L;
        int[] row = mx ? new int[w] : null;
        for (int i = 0; i < h; i++) {
            long r = a + (y + i) * as + x * 4L, t = b + (ty + (my ? h - 1 - i : i)) * bs + tx * 4L;
            if (mx) {
                MemoryUtil.memIntBuffer(r, w).get(row);
                for (int l = 0, n = w - 1; l < n; l++, n--) { int c = row[l]; row[l] = row[n]; row[n] = c; }
                MemoryUtil.memIntBuffer(t, w).put(row);
            } else MemoryUtil.memCopy(r, t, w * 4L);
        }
        return true;
    }

    // ---- models: made when something is drawn for the first time

    /** A map whose values are made when somebody asks for one. */
    public static final class Later<K, U, V> extends AbstractMap<K, V> {
        private final Map<K, U> raw; private final java.util.function.BiFunction<K, U, V> make; private final ConcurrentHashMap<K, V> known = new ConcurrentHashMap<>();
        Later(Map<K, U> raw, java.util.function.BiFunction<K, U, V> make) { this.raw = raw; this.make = make; }
        @SuppressWarnings("unchecked") public V get(Object k) {
            V v = known.get(k); if (v != null) return v;
            U u = raw.get(k); if (u == null || (v = make.apply((K) k, u)) == null) return null;
            V o = known.putIfAbsent((K) k, v); return o != null ? o : v;
        }
        public V getOrDefault(Object k, V other) { V v = get(k); return v != null ? v : other; }
        public boolean containsKey(Object k) { return raw.containsKey(k); }
        public int size() { return raw.size(); }
        public Set<Entry<K, V>> entrySet() { Set<Entry<K, V>> s = new HashSet<>(); for (K k : raw.keySet()) { V v = get(k); if (v != null) s.add(new SimpleImmutableEntry<>(k, v)); } return s; }
    }
    public static <K, U, V> CompletableFuture<Map<K, V>> models(Map<K, U> raw, java.util.function.BiFunction<K, U, V> make, Executor who) {
        return FULL ? net.minecraft.util.thread.ParallelMapTransform.schedule(raw, make, who) : CompletableFuture.completedFuture(new Later<>(raw, make));
    }
    public static boolean later(Map<?, ?> m) { return m instanceof Later; }

    /** Strongholds never start closer than 80 chunks to the middle of the world. Finding all 128 of them takes minutes, so only do it out there. */
    public static boolean noStronghold(net.minecraft.world.level.levelgen.structure.placement.ConcentricRingsStructurePlacement p, int x, int z) {
        return !FULL && p.distance() >= 32 && (long) x * x + (long) z * z < 75 * 75;
    }

    // ---- counting: how smooth is it?
    private static long lastFrame, worst; private static String worstWhat = ""; private static final long[] BEFORE = new long[16];
    private static int second, slowest = Integer.MAX_VALUE; private static long secondAt;
    private static int frames, ticks; private static long since;
    private static long tickStart, tickEnd;
    /** The world and the picture share one small processor. Short world steps run right on time, so the world keeps its normal speed.
     *  After a long one the picture gets one and a half times as long as the step took, otherwise the picture would freeze. */
    public static void tick() {
        ticks++; long now = System.nanoTime();
        if (!FULL && tickEnd > tickStart) { long d = tickEnd - tickStart, rest = d < 35_000_000L ? 0 : Math.min(300_000_000L, d * 3 / 2 - (now - tickEnd)); if (rest > 1_000_000) try { Thread.sleep(rest / 1_000_000); } catch (InterruptedException e) { Thread.currentThread().interrupt(); } }
        tickStart = System.nanoTime();
    }
    public static void tickDone() { tickEnd = System.nanoTime(); long d = tickEnd - tickStart; stepSum += d; if (d > stepMax) stepMax = d; }
    private static volatile long stepSum, stepMax;
    /** Animals and monsters far from everybody stand still. */
    public static boolean far(net.minecraft.world.entity.Entity e) {
        if (FULL || !(e instanceof net.minecraft.world.entity.Mob)) return false;
        for (net.minecraft.world.entity.player.Player p : e.level().players()) if (p.distanceToSqr(e) < 16 * 16) return ((e.getId() + ticks) & 1) != 0;
        return true;
    }
    public static byte[] number(byte[] c) { int max = Runtime.version().feature() + 44; if (c[7] > max) c[7] = (byte) max; return c; }
    public static boolean quiet() { return !FULL; }
    // ---- a menu is open: the world behind it stands still and is drawn new only twice a second. The menu itself is drawn every time
    private static final boolean FREEZE = !Boolean.getBoolean("meh.live"); private static boolean frozen, copied; private static long worldAt;
    private static void menuOpen(long t) {
        Minecraft mc = Minecraft.getInstance(); net.minecraft.client.gui.screens.Screen s = mc.gui.screen();
        frozen = FREEZE && SMOOTH && copied && scale == 2 && mc.level != null && s != null && !(s instanceof net.minecraft.client.gui.screens.ChatScreen) && t - worldAt < 500_000_000L;
        still = false; net.minecraft.client.player.LocalPlayer me = mc.player; int age = me == null ? 9 : me.tickCount - drawnTick; boolean sameTick = age >= 0 && age < (alone ? 2 : 1) && t - worldAt < 150_000_000L;   // alone: a new look every second world step is enough
        // no menu: the hotbar, hearts and the rest are drawn new ten times a second and kept as a layer in between
        boolean could = FREEZE && SMOOTH && copied && scale == 2 && mc.level != null && s == null && mc.gui.overlay() == null;
        hudOld = could && hudKept && (t - hudAt < (alone ? 200_000_000L : 100_000_000L) || sameTick); hudNew = could && !hudOld; if (hudNew) hudAt = t; if (!could) hudKept = false;
        // the hand: the same, but only while nothing about it changes. Any turn, swing or other item means drawing it every time again
        net.minecraft.client.player.LocalPlayer p = mc.player; boolean calm = could && p != null && !p.isSwinging() && !p.isUsingItem() && p.hurtTime == 0 && !p.isOnFire() && !p.isUnderWater();
        if (calm) { float x = p.getXRot(), y = p.getYRot(); Object a = p.getMainHandItem(), b = p.getOffhandItem(), c = mc.options.getCameraType(); if (x != rx || y != ry || a != ia || b != ib || c != view) { rx = x; ry = y; ia = a; ib = b; view = c; calm = false; } }
        if (!calm) busyAt = t; calm = t - busyAt > 600_000_000L; handOld = calm && handKept; handNew = calm && !handOld; if (!calm) handKept = false;
        // Nothing moves at all: not you, nobody near you, no rain. The world itself only changes 20 times a second, with its ticks.
        // Until the next one every picture would be exactly the last one again, so the last one is used
        if (p != null) { if (p.tickCount != seenTick) { seenTick = p.tickCount; alone = calm && alone(mc, p); }
            still = calm && alone && handOld && hudOld && sameTick && p.getX() == px && p.getY() == py && p.getZ() == pz && !frozen; }
        if (still) { frozen = true; reused++; }
        if (!frozen) { winW = mc.getWindow().getWidth(); winH = mc.getWindow().getHeight(); worldAt = t; if (p != null) { drawnTick = p.tickCount; px = p.getX(); py = p.getY(); pz = p.getZ(); } }
    }
    private static final boolean REUSE = !Boolean.getBoolean("meh.redraw"); private static boolean still, alone; private static int seenTick = -1, drawnTick = -1, reused; private static double px, py, pz;
    private static boolean alone(Minecraft mc, net.minecraft.client.player.LocalPlayer p) {
        if (!REUSE || !mc.options.getCameraType().isFirstPerson() || p.isPassenger() || p.getX() != p.xo || p.getY() != p.yo || p.getZ() != p.zo || p.isShiftKeyDown() || mc.level.getRainLevel(1) > 0) return false;
        for (net.minecraft.world.entity.Entity e : mc.level.entitiesForRendering()) {   // animals and monsters further away than 16 blocks stand still anyway, see far()
            if (e == p || e instanceof net.minecraft.world.entity.decoration.HangingEntity || e.distanceToSqr(p) > (e instanceof net.minecraft.world.entity.Mob ? 17 * 17 : 64 * 64)) continue;
            if (e instanceof net.minecraft.world.entity.LivingEntity || e instanceof net.minecraft.world.entity.item.ItemEntity || e.getX() != e.xo || e.getY() != e.yo || e.getZ() != e.zo) return false; }
        return true;
    }
    private static boolean handOld, handNew, handKept; private static long busyAt; private static float rx, ry; private static Object ia, ib, view;
    public static boolean handOld() { return handOld; }
    private static boolean hudOld, hudNew, hudKept; private static long hudAt;
    /** True: leave the hotbar layer out this time, the kept one is used. */
    public static boolean hudOld() { return hudOld; }
    /** True: leave the world out this time. */
    public static boolean frozen() { return frozen; }
    /** true: nothing has changed and the last picture is already on its way again, the game does not have to draw at all.
     *  Only without a frame limit, because the limit is part of the drawing. */
    public static boolean frame() { tick0(); if (!still || !SKIP || !own) return false; Minecraft mc = Minecraft.getInstance(); return skipped = mc.options.framerateLimit().get() >= 260 && mc.getWindow().getWidth() == winW && mc.getWindow().getHeight() == winH && same() != 0; }
    /** Asking the system for mouse and keyboard news costs more than everything else in a round without drawing. Mice and keyboards report at most about 1000 times a second, so while nothing changes it asks 1000 times a second too. */
    public static boolean noNews() { idle = false; if (!skipped) return false; skipped = false; long t = System.nanoTime(); if (t - askedAt < 1_000_000L) return idle = true; askedAt = t; return false; }
    /** The game tells the sound engine in every round where you are, and waking its thread is slow. In a round where nothing can have changed there is nothing to tell. */
    public static boolean idle() { return idle; }
    private static boolean idle;
    private static boolean skipped; private static long askedAt;
    private static final boolean SKIP = !Boolean.getBoolean("meh.noskip"); private static int winW, winH; private static native int same();
    private static void tick0() {
        painter = Thread.currentThread(); pixels(); frames++; long t = System.nanoTime(); if (lastFrame != 0 && t - lastFrame > worst) { worst = t - lastFrame; long most = -1; int k = 0; for (int i = 0; i < PART.length; i++) { long x = SPENT[i] - BEFORE[i]; if (x > most) { most = x; k = i; } } worstWhat = PART[k] + " " + most / 1_000_000 + " ms"; }
        System.arraycopy(SPENT, 0, BEFORE, 0, PART.length); lastFrame = t; menuOpen(t); if (since == 0) since = t;
        if (t - secondAt >= 1_000_000_000L) { if (secondAt != 0) slowest = Math.min(slowest, (int) Math.round(second * 1e9 / (t - secondAt))); secondAt = t; second = 0; } second++;
        if (t - since < 10_000_000_000L) return;
        double s = (t - since) / 1e9; Minecraft mc = Minecraft.getInstance();
        if (mc.level != null) System.out.println(String.format(Locale.ROOT, "[mehfast] fps %.2f, world speed %.0f%%", frames / s, ticks / s * 5) + (reused > 0 ? ", " + 100L * reused / frames + "% unchanged" : "") + ", slowest second " + slowest);
        System.out.println(String.format(Locale.ROOT, "[mehfast] world step %.0f ms, longest %.0f ms | slowest picture %.0f ms: %s", stepSum / 1e6 / Math.max(1, ticks), stepMax / 1e6, worst / 1e6, worstWhat)); stepSum = stepMax = worst = 0;
        String w = who(), q = parts(frames); if (mc.level != null) System.out.println("[mehfast] cpu: " + w + "\n[mehfast] ms per picture: " + q);
        frames = ticks = reused = 0; slowest = Integer.MAX_VALUE; since = t;
    }

    // ---- the picture: in a world it is drawn small and then stretched over the window
    private static final int WANT = FULL ? 1 : Integer.getInteger("meh.pixels", 2);
    private static int scale = 1;
    public static int small(int size) { return scale == 1 ? size : Math.max(4, size / scale & ~3); }
    public static int big(int size) { return size * scale; }
    private static void pixels() {
        Minecraft mc = Minecraft.getInstance(); int k = mc.level != null ? WANT : 1;
        if (k == scale) return;
        com.mojang.blaze3d.platform.Window w = mc.getWindow(); com.mojang.blaze3d.platform.Window.FramebufferSize f = w.queryFramebufferSize();
        scale = k; w.setWidth(small(f.width())); w.setHeight(small(f.height())); mc.framebufferSizeChanged();
    }
    /** Land: one plain texture lookup and simple fog for every pixel, instead of the smooth versions. */
    public static String shader(String text, Object id) {
        if (FULL || !String.valueOf(id).equals("minecraft:shaders/core/terrain.fsh")) return text;
        String t = text.replaceFirst("(?m)^(\\s*vec4 color = )\\(UseRgss == 1 \\?.*\\) \\* vertexColor;", "$1texelFetch(Sampler0, ivec2(texCoord0 * TextureSize), 0) * vertexColor;")
            .replaceFirst("fragColor = calculateFinalColor\\(color\\);", "fragColor = vec4(mix(color.rgb, FogColor.rgb, clamp((cylindricalVertexDistance - FogRenderDistanceStart) / (FogRenderDistanceEnd - FogRenderDistanceStart), 0.0, 1.0)), color.a);");
        System.out.println("[mehfast] simple land shader: " + (t.contains("texelFetch(Sampler0") && !t.contains("= calculateFinalColor(color)")));
        return t;
    }

    // ---- stopwatch: where does the time go? Printed once a minute of play, as own time (without the parts inside)
    private static final String[] PART = {"game step", "collect", "land+sky", "hand", "menus+text", "stretch", "show", "rest"};
    private static final long[] SPENT = new long[PART.length]; private static final int[] OPEN = new int[32]; private static int depth; private static long mark = System.nanoTime();
    private static final boolean EXACT = Boolean.getBoolean("meh.exact"); private static Thread painter;
    private static void lap(boolean draw) {
        if (EXACT && draw) org.lwjgl.opengl.GL11C.glFinish();   // the drawing happens later than it is asked for, so wait for it
        long t = System.nanoTime(); SPENT[depth == 0 ? PART.length - 1 : OPEN[depth - 1]] += t - mark; mark = t;
    }
    private static final boolean SMOOTH = Boolean.getBoolean("meh.smooth");
    public static void in(int k) { if (Thread.currentThread() != painter || depth >= 32) return; lap(k > 1); OPEN[depth++] = k; if (k == 4 && SMOOTH && own && DRAW && scale == 2) { int w = world(still ? 17 : frozen ? 1 : (hudOld ? 2 : hudNew ? 3 : 0) + (handOld ? 4 : handNew ? 8 : 0)); copied = w != 0; if (handNew) handKept = (w & 2) != 0; }
        if (k == 3 && handNew) hand(); }
    public static void out(int k) { if (Thread.currentThread() != painter || depth == 0 || OPEN[depth - 1] != k) return; lap(k > 1); depth--; }
    private static Map<String, Long> cpu = new HashMap<>(); private static long total;
    /** Who used the processor: our threads by name, and all other programs. */
    private static String who() {
        Map<String, Long> now = new TreeMap<>(); long all = 0, idle = 0, ours = 0;
        try {
            String[] c = java.nio.file.Files.readString(java.nio.file.Path.of("/proc/stat")).split("\n")[0].trim().split("\\s+");
            for (int i = 1; i < Math.min(9, c.length); i++) { all += Long.parseLong(c[i]); if (i == 4 || i == 5) idle += Long.parseLong(c[i]); }
            for (java.io.File f : new java.io.File("/proc/self/task").listFiles()) try {
                String l = java.nio.file.Files.readString(f.toPath().resolve("stat")); int e = l.lastIndexOf(')'); String n = l.substring(l.indexOf('(') + 1, e); String[] v = l.substring(e + 2).split(" ");
                long u = Long.parseLong(v[11]) + Long.parseLong(v[12]); ours += u;
                String k = n.startsWith("Render") ? "picture" : n.startsWith("llvmpipe") ? "painters" : n.startsWith("Server") ? "world" : n.startsWith("C1 ") || n.startsWith("C2 ") ? "compiler" : n.startsWith("Worker") ? "land builder" : "small things";
                now.merge(k, u, Long::sum);
            } catch (Exception x) { }
        } catch (Exception x) { return "?"; }
        now.put("idle", idle); now.put("other programs", all - idle - ours);
        StringBuilder b = new StringBuilder(); long d = Math.max(1, all - total);
        for (var e : now.entrySet()) { long p = 100 * (e.getValue() - cpu.getOrDefault(e.getKey(), 0L)) / d; if (p > 1) b.append(b.isEmpty() ? "" : ", ").append(e.getKey()).append(' ').append(p).append('%'); }
        cpu = now; total = all; return b.toString();
    }
    private static String parts(int n) {
        StringBuilder b = new StringBuilder(); for (int i = 0; i < PART.length; i++) { b.append(b.isEmpty() ? "" : ", ").append(PART[i]).append(' ').append(SPENT[i] / 100000 / Math.max(1, n) / 10.0); SPENT[i] = 0; } return b.toString();
    }

    // ---- the block renderer (mehland.so, see land.c): draws the land without the drawing library
    private static boolean own = !FULL && !Boolean.getBoolean("meh.gl.all");
    private static final boolean DRAW = !Boolean.getBoolean("meh.gl");
    static { if (own) try { System.load(System.getProperty("meh.land", System.getProperty("org.lwjgl.librarypath") + "/libmehland.so")); } catch (Throwable t) { own = false; System.out.println("[mehfast] no block renderer: " + t); } }
    private static native int land(int type, long offset, int count, int stride);
    /** Hand our picture to OpenGL, because it is about to use it. */
    private static native void sync();
    private static native void touched(int id);
    private static native int clear(int mask);
    private static native void wrote(int buffer, int at, int size);
    public static void landChanged(int buffer, long at, long size) { if (own && DRAW) wrote(buffer, (int) at, (int) size); }
    private static final Map<Object, Long> WATER = new WeakHashMap<>(); private static long lightAt;
    public static boolean sameWater(Object atlas) { if (FULL) return false; long t = System.nanoTime(); Long l = WATER.get(atlas); if (l != null && t - l < 1_500_000_000L) return true; WATER.put(atlas, t); return false; }
    private static final boolean ALLLIGHT = Boolean.getBoolean("meh.alllight"); public static boolean sameLight(boolean needed) { if (FULL || ALLLIGHT) return false; if (!needed) return true;   /* nothing to do: must not use up the turn */ long t = System.nanoTime(); if (lightAt != 0 && t - lightAt < 250_000_000L) return true; lightAt = t; return false; }
    public static void handOver() { if (own && DRAW) sync(); }
    public static void changed(int id) { if (own) touched(id); }
    public static void glClear(int mask) { if (!own || !DRAW || clear(mask) == 0) org.lwjgl.opengl.GL11C.glClear(mask); }
    /** Everything up to now is the world, what comes next is text and menus. */
    private static native int world(int how);
    private static native void hand();
    private static native int show(int texture, int w, int h);
    private static boolean shown;
    /** The finished small picture goes to the window twice as big. True: done, OpenGL has nothing left to show. */
    public static boolean present(int id, com.mojang.renderpearl.api.textures.GpuTextureView v) {
        int how = own && scale == 2 ? show(id, v.getWidth(0), v.getHeight(0)) : 0; shown = how != 0; if (hudNew) hudKept = (how & 2) != 0; if (!shown) hudKept = false;
        if (!shown) handOver();   // the menu is shown by OpenGL, and our part of it has to be in there
        return shown;
    }
    public static boolean shown() { return shown; }
    private static boolean mine(int type, long at, int n, int stride) { boolean ok = own && DRAW && land(type, at, n, stride) != 0; return ok; }
    public static void glMultiDrawElementsIndirect(int mode, int type, long at, int count, int stride) {
        if (!mine(type, at, count, stride)) org.lwjgl.opengl.ARBMultiDrawIndirect.glMultiDrawElementsIndirect(mode, type, at, count, stride);
    }
    public static void glDrawElementsIndirect(int mode, int type, long at) {
        if (!mine(type, at, 1, 0)) org.lwjgl.opengl.ARBDrawIndirect.glDrawElementsIndirect(mode, type, at);
    }

    // ---- everything that is not land: offered to our renderer first too (0 = please use OpenGL)
    private static native int shape(int mode, int count, int type, long first, int instances, int base, int baseInstance);
    private static boolean ours(int mode, int count, int type, long first, int inst, int base, int bi) { if (!own || !DRAW) return false; boolean ok = shape(mode, count, type, first, inst, base, bi) != 0; return ok; }
    public static void glDrawElementsInstancedBaseVertexBaseInstance(int m, int n, int t, long at, int i, int b, int bi) { if (!ours(m, n, t, at, i, b, bi)) { org.lwjgl.opengl.ARBBaseInstance.glDrawElementsInstancedBaseVertexBaseInstance(m, n, t, at, i, b, bi); } }
    public static void glDrawElementsInstancedBaseVertex(int m, int n, int t, long at, int i, int b) { if (!ours(m, n, t, at, i, b, 0)) { org.lwjgl.opengl.GL33C.glDrawElementsInstancedBaseVertex(m, n, t, at, i, b); } }
    public static void glDrawArraysInstancedBaseInstance(int m, int f, int n, int i, int bi) { if (!ours(m, n, 0, f, i, 0, bi)) { org.lwjgl.opengl.ARBBaseInstance.glDrawArraysInstancedBaseInstance(m, f, n, i, bi); } }
    public static void glDrawArraysInstanced(int m, int f, int n, int i) { if (!ours(m, n, 0, f, i, 0, 0)) { org.lwjgl.opengl.GL33C.glDrawArraysInstanced(m, f, n, i); } }
    public static void nglMultiDrawArrays(int m, long f, long c, int n) { if (own) for (int i = 0; i < n; i++) glDrawArraysInstanced(m, MemoryUtil.memGetInt(f + i * 4L), MemoryUtil.memGetInt(c + i * 4L), 1); else org.lwjgl.opengl.GL33C.nglMultiDrawArrays(m, f, c, n); }
    public static void nglMultiDrawElementsBaseVertex(int m, long c, int t, long at, int n, long b) { if (own) for (int i = 0; i < n; i++) glDrawElementsInstancedBaseVertex(m, MemoryUtil.memGetInt(c + i * 4L), t, MemoryUtil.memGetAddress(at + (long) i * org.lwjgl.system.Pointer.POINTER_SIZE), 1, MemoryUtil.memGetInt(b + i * 4L)); else org.lwjgl.opengl.GL33C.nglMultiDrawElementsBaseVertex(m, c, t, at, n, b); }

    // ---- old world formats: only built when an old world is really there

    private static final DataFixer FIXER = new DataFixer() {
        public <T> Dynamic<T> update(DSL.TypeReference type, Dynamic<T> input, int version, int newVersion) {
            return version >= newVersion ? input : DataFixers.getDataFixer().update(type, input, version, newVersion);
        }
        public Schema getSchema(int key) { return DataFixers.getDataFixer().getSchema(key); }
    };
    public static DataFixer fixer() { return FIXER; }
    public static CompletableFuture<?> optimize(Set<DSL.TypeReference> types) { return CompletableFuture.completedFuture(null); }
}
