/* SPDX-License-Identifier: MIT. Copyright (c) 2026 persona853 */ package meh;

import java.util.Optional;
import net.minecraft.client.Minecraft;
import net.minecraft.client.gui.screens.ConnectScreen;
import net.minecraft.client.gui.screens.Screen;
import net.minecraft.client.multiplayer.*;
import net.minecraft.client.multiplayer.resolver.ServerAddress;
import net.minecraft.server.WorldStem;
import net.minecraft.server.packs.repository.PackRepository;
import net.minecraft.world.level.gamerules.GameRules;
import net.minecraft.world.level.storage.LevelStorageSource;

/** The two doors out of the menu. */
public final class World {
    public static boolean open(Minecraft mc, LevelStorageSource.LevelStorageAccess a, PackRepository p, WorldStem w, Optional<GameRules> g, boolean n) {
        return Fast.before(mc, () -> mc.doWorldLoad(a, p, w, g, n));
    }
    public static boolean join(Screen s, Minecraft mc, ServerAddress a, ServerData d, boolean q, TransferState t) {
        return Fast.before(mc, () -> ConnectScreen.startConnecting(s, mc, a, d, q, t));
    }
}
