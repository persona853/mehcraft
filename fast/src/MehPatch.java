/* SPDX-License-Identifier: MIT. Copyright (c) 2026 persona853 */ import java.io.*;
import java.lang.classfile.*;
import java.lang.classfile.instruction.*;
import java.lang.constant.*;
import java.nio.file.*;
import java.util.*;
import java.util.zip.*;

/** Reads your own Minecraft jar and writes a few changed classes to a small extra jar. The game jar itself stays as it is.
 *  java MehPatch.java client.jar out.jar libraries */
public class MehPatch {
    static final ClassDesc FAST = ClassDesc.of("meh.Fast"), WORLD = ClassDesc.of("meh.World"), FN = ClassDesc.of("java.util.function.Function"), LIST = ClassDesc.of("java.util.List");
    static final String MC = "net.minecraft.";
    static ClassDesc mc(String n) { return ClassDesc.of(MC + n); }
    static final Map<String, Integer> done = new LinkedHashMap<>();
    static void hit(String s) { done.merge(s, 1, Integer::sum); }
    interface Edit { void accept(CodeBuilder b, CodeElement e); }

    static ClassTransform code(java.util.function.Predicate<MethodModel> which, Edit ed) {
        return ClassTransform.transformingMethodBodies(which, (b, e) -> ed.accept(b, e));
    }
    /** Runs our code first, then the method as it was. */
    static ClassTransform first(String name, java.util.function.Consumer<CodeBuilder> c) {
        return ClassTransform.transformingMethodBodies(m -> m.methodName().equalsString(name) && m.code().isPresent(), new CodeTransform() {
            public void atStart(CodeBuilder b) { c.accept(b); hit(name); }
            public void accept(CodeBuilder b, CodeElement e) { b.with(e); }
        });
    }
    static boolean call(CodeElement e, String owner, String name) {
        return e instanceof InvokeInstruction i && i.owner().asInternalName().equals(owner) && i.name().equalsString(name);
    }
    static final String DF = "net/minecraft/util/datafix/DataFixers";
    static ClassTransform fixers() {
        return code(m -> true, (b, e) -> {
            if (call(e, DF, "getDataFixer")) { hit("getDataFixer"); b.invokestatic(FAST, "fixer", ((InvokeInstruction) e).typeSymbol()); }
            else if (call(e, "net/minecraft/CrashReport", "preload")) hit("preload");
            else if (call(e, DF, "optimize")) { hit("optimize"); b.invokestatic(FAST, "optimize", ((InvokeInstruction) e).typeSymbol()); }
            else if (e instanceof FieldInstruction f && f.opcode() == Opcode.GETSTATIC && f.name().equalsString("CHECK_DATA_FIXER_SCHEMA")) { hit("CHECK_DATA_FIXER_SCHEMA"); b.iconst_0(); }
            else b.with(e);
        });
    }

    /** The game's own last step of drawing the hand: no fog for everything after it. Without this the pictures of blocks in menus are painted in fog. */
    static CodeBuilder noFog(CodeBuilder b) {
        ClassDesc fr = mc("client.renderer.fog.FogRenderer"), mode = ClassDesc.of("net.minecraft.client.renderer.fog.FogRenderer$FogMode"), slice = ClassDesc.of("com.mojang.renderpearl.api.buffers.GpuBufferSlice");
        return b.aload(0).getfield(mc("client.renderer.GameRenderer"), "fogRenderer", fr).getstatic(mode, "NONE", mode).invokevirtual(fr, "getBuffer", MethodTypeDesc.of(slice, mode))
            .invokestatic(ClassDesc.of("com.mojang.blaze3d.systems.RenderSystem"), "setShaderFog", MethodTypeDesc.of(ConstantDescs.CD_void, slice));
    }

    public static void main(String[] a) throws Exception {
        Map<String, ClassTransform> t = new LinkedHashMap<>();
        String BL = "net/minecraft/world/level/block/";
        t.put(BL + "Blocks", code(m -> m.methodName().stringValue().startsWith("lambda$static$"), (b, e) -> {
            if (call(e, BL + "state/BlockState", "initCache")) { hit("initCache later"); b.pop(); } else b.with(e); }));
        t.put(BL + "Block", (cb, ce) -> {
            if (ce instanceof MethodModel m && m.methodName().equalsString("getShapeForEachState")) {
                hit("lazy shapes"); boolean two = m.methodTypeSymbol().parameterCount() == 2;
                cb.withMethodBody(m.methodName().stringValue(), m.methodTypeSymbol(), m.flags().flagsMask(), b -> {
                    b.aload(1); if (two) b.aload(2);
                    b.invokestatic(FAST, "lazy", two ? MethodTypeDesc.of(FN, FN, mc("world.level.block.state.properties.Property").arrayType()) : MethodTypeDesc.of(FN, FN)).areturn(); });
            } else cb.with(ce); });
        t.put(BL + "state/BlockBehaviour$BlockStateBase", states());
        t.put("net/minecraft/server/MinecraftServer", start().andThen(first("tickServer", b -> b.invokestatic(FAST, "tick", MethodTypeDesc.of(ConstantDescs.CD_void)))).andThen(code(m -> m.methodName().equalsString("tickServer"), (b, e) -> {
            if (e instanceof ReturnInstruction) { hit("tick done"); b.invokestatic(FAST, "tickDone", MethodTypeDesc.of(ConstantDescs.CD_void)); } b.with(e); })).andThen(fixers()));
        t.put("net/minecraft/server/WorldLoader", first("load", b -> b.invokestatic(FAST, "clicked", MethodTypeDesc.of(ConstantDescs.CD_void))));
        // The terrain's graphics memory comes in blocks of 64 MB. Meh has 1 GB in total: blocks of 8 MB, more only when they are full.
        t.put("net/minecraft/client/renderer/chunk/SectionRenderDispatcher", code(m -> true, (b, e) -> {
            if (e instanceof ConstantInstruction c && c.constantValue() instanceof Integer i && (i == 1 << 26 || i == 1 << 25)) { hit("small terrain blocks"); b.loadConstant(i / 8); } else b.with(e); }));
        MethodTypeDesc II = MethodTypeDesc.of(ConstantDescs.CD_int, ConstantDescs.CD_int);
        t.put("com/mojang/blaze3d/platform/Window", code(m -> m.methodName().equalsString("onFramebufferResize") || m.methodName().equalsString("refreshFramebufferSize"), (b, e) -> {
            if (e instanceof FieldInstruction f && f.opcode() == Opcode.PUTFIELD && f.name().stringValue().startsWith("framebuffer")) { hit("small picture"); b.invokestatic(FAST, "small", II); } b.with(e); }));
        t.put("com/mojang/renderpearl/backend/opengl/GlCommandEncoder", code(m -> m.methodName().equalsString("presentTexture"), (b, e) -> {
            if (e instanceof ConstantInstruction c && Integer.valueOf(16384).equals(c.constantValue())) { hit("stretch"); b.pop2().pop2().iconst_0().iconst_0().iload(7).invokestatic(FAST, "big", II).iload(8).invokestatic(FAST, "big", II); } b.with(e); }));
        ClassDesc MAP = ClassDesc.of("java.util.Map"), RINGS = mc("world.level.levelgen.structure.placement.ConcentricRingsStructurePlacement");
        t.put("net/minecraft/client/resources/model/ModelBakery", code(m -> m.methodName().equalsString("bakeModels"), (b, e) -> {
            if (call(e, "net/minecraft/util/thread/ParallelMapTransform", "schedule")) { hit("models on demand"); b.invokestatic(FAST, "models", ((InvokeInstruction) e).typeSymbol()); } else b.with(e); }));
        t.put("net/minecraft/client/resources/model/ModelManager", first("createBlockStateToModelDispatch", b -> b.aload(0).invokestatic(FAST, "later", MethodTypeDesc.of(ConstantDescs.CD_boolean, MAP)).ifThen(x -> x.aload(0).areturn())));
        t.put("net/minecraft/server/level/ServerLevel", start().andThen(code(m -> m.methodName().equalsString("<init>"), (b, e) -> {
            if (call(e, "net/minecraft/world/level/chunk/ChunkGeneratorStructureState", "ensureStructuresGenerated")) { hit("strongholds later"); b.pop(); } else b.with(e); })).andThen(far()));
        t.put("net/minecraft/client/multiplayer/ClientLevel", start().andThen(far()).andThen(first("animateTick", b -> b.invokestatic(FAST, "quiet", MethodTypeDesc.of(ConstantDescs.CD_boolean)).ifThen(CodeBuilder::return_))));
        t.put("net/minecraft/world/level/levelgen/structure/placement/ConcentricRingsStructurePlacement", first("isPlacementChunk", b -> b.aload(0).iload(2).iload(3)
            .invokestatic(FAST, "noStronghold", MethodTypeDesc.of(ConstantDescs.CD_boolean, RINGS, ConstantDescs.CD_int, ConstantDescs.CD_int)).ifThen(x -> x.iconst_0().ireturn())));
        t.put("net/minecraft/server/packs/resources/ReloadableResourceManager", code(m -> m.methodName().equalsString("createReload"), (b, e) -> {
            b.with(e); if (e instanceof FieldInstruction f && f.opcode() == Opcode.GETFIELD && f.name().equalsString("listeners")) { hit("listeners"); b.invokestatic(FAST, "listeners", MethodTypeDesc.of(LIST, LIST)); } }));
        ClassDesc ssl = mc("client.renderer.texture.atlas.SpriteSourceList");
        t.put("net/minecraft/client/renderer/texture/atlas/SpriteSourceList", first("load", b -> b.aload(1).invokestatic(FAST, "skipAtlas", MethodTypeDesc.of(ConstantDescs.CD_boolean, ConstantDescs.CD_Object))
            .ifThen(x -> x.new_(ssl).dup().invokestatic(LIST, "of", MethodTypeDesc.of(LIST), true).invokespecial(ssl, "<init>", MethodTypeDesc.of(ConstantDescs.CD_void, LIST)).areturn())));
        ClassDesc gp = ClassDesc.of("com.mojang.blaze3d.font.GlyphProvider");
        t.put("net/minecraft/client/gui/font/providers/UnihexProvider$Definition", ClassTransform.transformingMethodBodies(m -> m.methodName().equalsString("load") && m.methodTypeSymbol().returnType().equals(gp), new CodeTransform() {
            public void atStart(CodeBuilder b) { hit("unifont"); b.invokestatic(FAST, "noGlyphs", MethodTypeDesc.of(gp)).dup().ifThen(Opcode.IFNONNULL, CodeBuilder::areturn).pop(); }
            public void accept(CodeBuilder b, CodeElement e) { b.with(e); } }));
        ClassDesc MCC = mc("client.Minecraft");
        t.put("com/mojang/blaze3d/systems/RenderSystem", first("pollEvents", b -> b.invokestatic(FAST, "noNews", MethodTypeDesc.of(ConstantDescs.CD_boolean)).ifThen(CodeBuilder::return_)));
        t.put("net/minecraft/client/sounds/SoundManager", first("updateSource", b -> b.invokestatic(FAST, "idle", MethodTypeDesc.of(ConstantDescs.CD_boolean)).ifThen(CodeBuilder::return_)));
        t.put("net/minecraft/client/Minecraft", door("doWorldLoad", "open", MCC, true).andThen(code(m -> m.methodName().equalsString("runTick"), (b, e) -> {
            if (e instanceof ConstantInstruction c && Integer.valueOf(10).equals(c.constantValue())) { hit("catch-up steps"); b.iconst_2(); } else b.with(e); })).andThen(first("renderFrame", b -> b.invokestatic(FAST, "frame", MethodTypeDesc.of(ConstantDescs.CD_boolean)).ifThen(CodeBuilder::return_))).andThen(first("onGameLoadFinished", b -> b.invokestatic(FAST, "ready", MethodTypeDesc.of(ConstantDescs.CD_void)))).andThen(fixers()));
        t.put("net/minecraft/client/gui/screens/ConnectScreen", door("startConnecting", "join", MCC, false));
        ClassDesc ST = ClassDesc.of("java.util.stream.Stream"), NI = ClassDesc.of("com.mojang.blaze3d.platform.NativeImage"), I = ConstantDescs.CD_int, Z = ConstantDescs.CD_boolean;
        t.put("net/minecraft/client/renderer/ShaderManager", start().andThen(code(m -> m.methodName().equalsString("loadShader"), (b, e) -> { b.with(e);
            if (call(e, "net/minecraft/server/packs/resources/Resource", "readAllAsString")) { hit("simple shader"); b.aload(0).invokestatic(FAST, "shader", MethodTypeDesc.of(ConstantDescs.CD_String, ConstantDescs.CD_String, ConstantDescs.CD_Object)); } })).andThen(code(m -> true, (b, e) -> { b.with(e);
            if (e instanceof InvokeInstruction i && i.name().stringValue().endsWith("PipelinesToPrecompile")) { hit("shaders"); b.invokestatic(FAST, "shaders", MethodTypeDesc.of(ST, ST)); } })));
        t.put("com/mojang/blaze3d/platform/NativeImage", ClassTransform.transformingMethodBodies(m -> m.methodName().equalsString("copyRect") && m.methodTypeSymbol().parameterCount() == 9, new CodeTransform() {
            public void atStart(CodeBuilder b) { hit("copyRect"); b.aload(0).aload(1); for (int i = 2; i < 10; i++) b.iload(i);
                b.invokestatic(FAST, "copyRect", MethodTypeDesc.of(Z, NI, NI, I, I, I, I, I, I, Z, Z)).ifThen(CodeBuilder::return_); }
            public void accept(CodeBuilder b, CodeElement e) { b.with(e); } }));
        // A menu is open: leave the world behind it as it was
        t.put("net/minecraft/client/renderer/extract/LevelExtractor", first("extract", b -> b.invokestatic(FAST, "frozen", MethodTypeDesc.of(Z)).ifThen(CodeBuilder::return_)));
        // The hotbar layer: built and drawn ten times a second
        t.put("net/minecraft/client/gui/Gui", first("extractRenderState", b -> b.invokestatic(FAST, "hudOld", MethodTypeDesc.of(Z)).ifThen(CodeBuilder::return_)));
        t.put("net/minecraft/client/gui/render/GuiRenderer", first("render", b -> b.invokestatic(FAST, "hudOld", MethodTypeDesc.of(Z)).ifThen(CodeBuilder::return_)));
        t.put("net/minecraft/client/renderer/GameRenderer", first("renderLevel", b -> b.invokestatic(FAST, "frozen", MethodTypeDesc.of(Z)).ifThen(CodeBuilder::return_)));
        t.merge("net/minecraft/client/renderer/GameRenderer", start().andThen(first("render3dHud", b -> b.invokestatic(FAST, "handOld", MethodTypeDesc.of(Z)).ifThen(x -> noFog(x).return_()))), (x, y) -> x.andThen(y));
        time(t, "net/minecraft/client/Minecraft", "tick", "()V", 0);
        time(t, "net/minecraft/client/renderer/GameRenderer", "extract", null, 1);
        time(t, "net/minecraft/client/renderer/LevelRenderer", "render", null, 2);
        time(t, "net/minecraft/client/renderer/GameRenderer", "render3dHud", null, 3);
        time(t, "net/minecraft/client/gui/render/GuiRenderer", "render", null, 4);
        // Land goes to our own block renderer first; the normal way only if it says no.
        t.merge("com/mojang/renderpearl/backend/opengl/GlCommandEncoder", start().andThen(code(m -> m.methodName().equalsString("executeDrawIndirect"), (b, e) -> {
            if (e instanceof InvokeInstruction i && (i.name().equalsString("glMultiDrawElementsIndirect") || i.name().equalsString("glDrawElementsIndirect"))) { hit("own renderer"); b.invokestatic(FAST, i.name().stringValue(), i.typeSymbol()); } else b.with(e); })), (x, y) -> x.andThen(y));
        t.merge("com/mojang/renderpearl/backend/opengl/GlCommandEncoder", start().andThen(code(m -> m.methodName().equalsString("executeDraw") || m.methodName().equalsString("executeDraws"), (b, e) -> {
            if (e instanceof InvokeInstruction i && i.owner().asInternalName().startsWith("org/lwjgl/opengl/") && i.name().stringValue().matches("n?gl(Multi)?Draw.*")) { hit("own shapes"); b.invokestatic(FAST, i.name().stringValue(), i.typeSymbol()); } else b.with(e); })), (x, y) -> x.andThen(y));
        ClassDesc GT = ClassDesc.of("com.mojang.renderpearl.backend.opengl.GlTexture"); MethodTypeDesc VO = MethodTypeDesc.of(ConstantDescs.CD_void);
        // Building new land makes new classes from old ones. Our Java 24 can run Java 25 classes, but its class reader refuses the number 69.
        t.put("net/minecraft/util/monomorphizer/MonomorphicDelegateTemplate", code(m -> true, (b, e) -> { if (call(e, "java/lang/classfile/ClassFile", "parse")) { hit("class number"); b.invokestatic(FAST, "number", MethodTypeDesc.of(ConstantDescs.CD_byte.arrayType(), ConstantDescs.CD_byte.arrayType())); } b.with(e); }));
        String enc = "com/mojang/renderpearl/backend/opengl/GlCommandEncoder";
        for (String m : new String[]{"copyTextureToBuffer", "copyTextureToTexture", "clearStencilTexture"}) t.merge(enc, start().andThen(first(m, b -> b.invokestatic(FAST, "handOver", VO))), (x, y) -> x.andThen(y));
        for (Object[] m : new Object[][]{{"writeToTexture", 1}, {"copyBufferToTexture", 6}, {"copyTextureToTexture", 2}}) t.merge(enc, start().andThen(first((String) m[0], b -> b.aload((int) m[1]).checkcast(GT).invokevirtual(GT, "glId", MethodTypeDesc.of(ConstantDescs.CD_int)).invokestatic(FAST, "changed", MethodTypeDesc.of(ConstantDescs.CD_void, ConstantDescs.CD_int)))), (x, y) -> x.andThen(y));
        for (String c : new String[]{"GlCommandEncoder", "GlStateManager"}) t.merge("com/mojang/renderpearl/backend/opengl/" + c, start().andThen(code(m -> true, (b, e) -> {
            if (e instanceof InvokeInstruction i && i.owner().asInternalName().startsWith("org/lwjgl/opengl/") && i.name().equalsString("glClear")) { hit("own clear"); b.invokestatic(FAST, "glClear", i.typeSymbol()); } else b.with(e); })), (x, y) -> x.andThen(y));
        for (String c : new String[]{"DirectStateAccess$Core", "DirectStateAccess$Emulated"}) t.put("com/mojang/renderpearl/backend/opengl/" + c, code(m -> true, (b, e) -> {
            if (e instanceof InvokeInstruction i && i.name().stringValue().matches("gl(Named)?BufferStorage")) { hit("readable"); b.iconst_1().ior(); } b.with(e); }).andThen(start()).andThen(start()));
        for (String c : new String[]{"DirectStateAccess$Core", "DirectStateAccess$Emulated"}) { MethodTypeDesc WR = MethodTypeDesc.of(ConstantDescs.CD_void, ConstantDescs.CD_int, ConstantDescs.CD_long, ConstantDescs.CD_long); ClassDesc BB = ClassDesc.of("java.nio.ByteBuffer");
            t.merge("com/mojang/renderpearl/backend/opengl/" + c, start().andThen(first("copyBufferSubData", b -> b.iload(2).lload(5).lload(7).invokestatic(FAST, "landChanged", WR))), (x, y) -> x.andThen(y));
            t.merge("com/mojang/renderpearl/backend/opengl/" + c, start().andThen(first("bufferSubData", b -> b.iload(1).lload(2).aload(4).invokevirtual(BB, "remaining", MethodTypeDesc.of(ConstantDescs.CD_int)).i2l().invokestatic(FAST, "landChanged", WR))), (x, y) -> x.andThen(y)); }
        // Moving water and light changes: a picture of them now and then is enough, not 20 times a second
        MethodTypeDesc YN = MethodTypeDesc.of(ConstantDescs.CD_boolean);
        t.put("net/minecraft/client/renderer/texture/TextureAtlas", first("uploadAnimationFrames", b -> b.aload(0).invokestatic(FAST, "sameWater", MethodTypeDesc.of(ConstantDescs.CD_boolean, ConstantDescs.CD_Object)).ifThen(CodeBuilder::return_)));
        t.put("net/minecraft/client/renderer/Lightmap", first("render", b -> b.aload(1).getfield(mc("client.renderer.state.LightmapRenderState"), "needsUpdate", Z).invokestatic(FAST, "sameLight", MethodTypeDesc.of(Z, Z)).ifThen(CodeBuilder::return_)));
        t.merge("com/mojang/renderpearl/backend/opengl/GlCommandEncoder", start().andThen(first("presentTexture", b -> b.aload(3).invokeinterface(ClassDesc.of("com.mojang.renderpearl.api.textures.GpuTextureView"), "texture", MethodTypeDesc.of(ClassDesc.of("com.mojang.renderpearl.api.textures.GpuTexture"))).checkcast(ClassDesc.of("com.mojang.renderpearl.backend.opengl.GlTexture")).invokevirtual(ClassDesc.of("com.mojang.renderpearl.backend.opengl.GlTexture"), "glId", MethodTypeDesc.of(ConstantDescs.CD_int)).aload(3).invokestatic(FAST, "present", MethodTypeDesc.of(ConstantDescs.CD_boolean, ConstantDescs.CD_int, ClassDesc.of("com.mojang.renderpearl.api.textures.GpuTextureView"))).ifThen(CodeBuilder::return_))), (x, y) -> x.andThen(y));
        t.put("com/mojang/renderpearl/backend/opengl/GlSurface", first("present", b -> b.invokestatic(FAST, "shown", MethodTypeDesc.of(ConstantDescs.CD_boolean)).ifThen(CodeBuilder::return_)));
        time(t, "com/mojang/renderpearl/backend/opengl/GlCommandEncoder", "presentTexture", null, 5);
        time(t, "com/mojang/renderpearl/backend/opengl/GlSurface", "present", null, 6);
        for (String s : "server/Main util/Util world/level/storage/LevelSummary world/level/storage/LevelStorageSource world/level/chunk/storage/IOWorker client/gui/screens/worldselection/WorldOpenFlows client/gui/screens/worldselection/OptimizeWorldScreen client/main/Main".split(" "))
            t.put("net/minecraft/" + s, fixers());

        ClassFile cf = ClassFile.of(ClassFile.StackMapsOption.STACK_MAPS_WHEN_REQUIRED, ClassFile.ClassHierarchyResolverOption.of(resolver(a[2])));
        Path out = Path.of(a[1]), tmp = Path.of(a[1] + ".tmp");
        try (ZipFile z = new ZipFile(a[0]); ZipOutputStream o = new ZipOutputStream(new BufferedOutputStream(Files.newOutputStream(tmp)))) {
            for (var e : t.entrySet()) {
                ZipEntry ze = z.getEntry(e.getKey() + ".class");
                if (ze == null) throw new IOException("this is not Minecraft 26.4.1, missing " + e.getKey());
                byte[] n = cf.transformClass(cf.parse(z.getInputStream(ze).readAllBytes()), e.getValue());
                o.putNextEntry(new ZipEntry(e.getKey() + ".class")); o.write(n); o.closeEntry();
            }
        }
        if (done.size() != 53 || done.values().stream().mapToInt(x -> x).sum() != 109) throw new IOException("some changes did not fit: " + done);
        Files.move(tmp, out, StandardCopyOption.REPLACE_EXISTING);
        System.out.println("    changed " + t.size() + " classes: " + done);
    }
    /** Block numbers on demand: every method that reads them first checks that they are there. */
    static final Set<String> NUM = Set.of("fluidState", "isRandomlyTicking", "cache", "legacySolid", "occlusionShape", "solidRender", "occlusionShapesByFace", "propagatesSkylightDown", "lightDampening");
    static ClassTransform states() {
        ClassDesc BS = mc("world.level.block.state.BlockBehaviour$BlockStateBase"), Z = ConstantDescs.CD_boolean;
        return new ClassTransform() {
            public void atStart(ClassBuilder cb) { cb.withField("meh$ok", Z, ClassFile.ACC_PUBLIC | ClassFile.ACC_VOLATILE); }
            public void accept(ClassBuilder cb, ClassElement ce) {
                if (!(ce instanceof MethodModel m) || m.code().isEmpty()) { cb.with(ce); return; }
                String n = m.methodName().stringValue();
                if (n.equals("initCache")) { cb.transformMethod(m, MethodTransform.transformingCode((b, e) -> {
                    if (e instanceof ReturnInstruction) { hit("mark"); b.aload(0).iconst_1().putfield(BS, "meh$ok", Z); } b.with(e); })); return; }
                boolean reads = false; for (CodeElement e : m.code().get()) if (e instanceof FieldInstruction f && f.opcode() == Opcode.GETFIELD && NUM.contains(f.name().stringValue()) && f.owner().asSymbol().equals(BS)) reads = true;
                if (!reads || n.equals("calculateSolid") || n.equals("<init>")) { cb.with(ce); return; }
                if (m.flags().has(java.lang.reflect.AccessFlag.STATIC)) throw new IllegalStateException(n);
                hit("numbers on demand");
                cb.transformMethod(m, MethodTransform.transformingCode(new CodeTransform() {
                    public void atStart(CodeBuilder b) { b.aload(0).getfield(BS, "meh$ok", Z).ifThen(Opcode.IFEQ, x -> x.aload(0).invokestatic(FAST, "state", MethodTypeDesc.of(ConstantDescs.CD_void, BS))); }
                    public void accept(CodeBuilder b, CodeElement e) { b.with(e); } }));
            }
        };
    }
    /** Java joins two method patches in a row into one that only fits methods both want. Starting with this keeps them apart. */
    static ClassTransform start() { return (b, e) -> b.with(e); }
    static void time(Map<String, ClassTransform> t, String owner, String name, String desc, int k) {
        MethodTypeDesc I = MethodTypeDesc.of(ConstantDescs.CD_void, ConstantDescs.CD_int);
        ClassTransform w = ClassTransform.transformingMethodBodies(m -> m.methodName().equalsString(name) && (desc == null || m.methodType().equalsString(desc)), CodeTransform.ofStateful(() -> new CodeTransform() {
            public void atStart(CodeBuilder b) { hit("stopwatch"); b.loadConstant(k).invokestatic(FAST, "in", I); }
            public void accept(CodeBuilder b, CodeElement e) { if (e instanceof ReturnInstruction) b.loadConstant(k).invokestatic(FAST, "out", I); b.with(e); } }));
        t.merge(owner, start().andThen(w), (x, y) -> x.andThen(y));
    }
    static ClassTransform far() {
        ClassDesc E = mc("world.entity.Entity");
        return first("tickNonPassenger", b -> b.aload(1).invokestatic(FAST, "far", MethodTypeDesc.of(ConstantDescs.CD_boolean, E)).ifThen(CodeBuilder::return_));
    }
    static ClassTransform door(String method, String ours, ClassDesc mc, boolean inst) {
        return (cb, ce) -> {
            if (!(ce instanceof MethodModel m) || !m.methodName().equalsString(method)) { cb.with(ce); return; }
            hit(method); MethodTypeDesc d = m.methodTypeSymbol(); MethodTypeDesc od = (inst ? d.insertParameterTypes(0, mc) : d).changeReturnType(ConstantDescs.CD_boolean);
            cb.transformMethod(m, MethodTransform.transformingCode(new CodeTransform() {
                public void atStart(CodeBuilder b) { int s = 0; for (ClassDesc p : od.parameterList()) { TypeKind k = TypeKind.from(p); b.loadLocal(k, s); s += k.slotSize(); }
                    b.invokestatic(WORLD, ours, od).ifThen(CodeBuilder::return_); }
                public void accept(CodeBuilder b, CodeElement e) { b.with(e); } }));
        };
    }
    /** Class families, read from the jar itself, so nothing of the game has to start for this. */
    static ClassHierarchyResolver resolver(String jars) {
        return new ClassHierarchyResolver() {
            final Map<ClassDesc, ClassHierarchyInfo> seen = new HashMap<>(); final List<ZipFile> zs = new ArrayList<>();
            public ClassHierarchyInfo getClassInfo(ClassDesc c) {
                return seen.computeIfAbsent(c, k -> { try {
                    if (zs.isEmpty()) for (String j : jars.split(java.io.File.pathSeparator)) if (Files.exists(Path.of(j))) zs.add(new ZipFile(j));
                    String n = k.descriptorString(); n = n.substring(1, n.length() - 1) + ".class"; if (n.startsWith("java/")) return null;
                    ZipFile z = null; ZipEntry e = null; for (ZipFile x : zs) if ((e = x.getEntry(n)) != null) { z = x; break; }
                    if (e == null) return null;
                    ClassModel m = ClassFile.of().parse(z.getInputStream(e).readAllBytes());
                    return m.flags().has(java.lang.reflect.AccessFlag.INTERFACE) ? ClassHierarchyInfo.ofInterface() : ClassHierarchyInfo.ofClass(m.superclass().get().asSymbol());
                } catch (IOException x) { return null; } });
            }
        }.orElse(ClassHierarchyResolver.defaultResolver());
    }
}
