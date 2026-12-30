// The common part of the mods Noodle Extensions, Mapping Extensions and Chroma: #define MAP_MOD as one of them, then include this.
// Each contains all of the code, so each works alone. The first one that starts runs it, and the others only tell it that they are there.
// SPDX-License-Identifier: GPL-3.0-only
#pragma clang diagnostic ignored "-Wunused-function"
#pragma clang diagnostic ignored "-Wunused-variable"
#pragma clang diagnostic ignored "-Wunused-but-set-variable"
#pragma clang diagnostic ignored "-Wunused-parameter"
#pragma clang diagnostic ignored "-Wsign-compare"
#define ORB_UNLOADED() mods_remove()
#include "engine.c"

__attribute__((visibility("default"))) struct map_mods orbeats_map_mods_v1 = { MAP_MODS_MARK, 0, mods_allow };

static bool start(void) {
    for (int h = 0; h < 1024; h++) {
        struct map_mods *other = NULL;
        if (sceKernelDlsym(h, MAP_MODS_SYMBOL, (void **)&other) != 0 || !other || memcmp(other->mark, MAP_MODS_MARK, sizeof(MAP_MODS_MARK)) || !other->works) continue;
        other->allow(MAP_MOD);
        other->works |= MAP_MOD;
        return true;
    }
    OrbisKernelModule all[256];
    size_t count = 0;
    if (sceKernelGetModuleList(all, 256, &count) < 0 || count > 256) return false;
    for (size_t i = 0; i < count; i++) {
        OrbisKernelModuleInfo info = { .size = sizeof(info) };
        if (sceKernelGetModuleInfo(all[i], &info) != 0 || strncmp(info.name, "Il2CppUserAssemblies.prx", sizeof(info.name))) continue;
        if (!mods_install((uint64_t)info.segmentInfo[0].address, info.segmentInfo[0].size, orb->runtime, orb_log)) return false;
        if (!mods_verify()) { mods_remove(); orb_log("off: this version of the game has other names"); return false; }
        // Optional: without them only the reflections in the floor are wrong.
        f_mr_tr = orb->field("MirroredObstacleController", "_transform"), f_mr_followed = orb->field("MirroredObstacleController", "_followedTransform");
        if (f_mr_tr < 0 || f_mr_followed < 0 || !orb->hook("MirroredObstacleController", "Mirror", 1, (void *)hk_WallMirror, (void **)&o_WallMirror)
            || !orb->hook("MirroredObstacleController", "Update", 0, (void *)hk_WallMirrorUpdate, (void **)&o_WallMirrorUpdate)) orb_log("reflections of walls unavailable");
        if (!orb->hook("MirroredGameNoteController", "Mirror", 1, (void *)hk_NoteMirror, (void **)&o_NoteMirror)) orb_log("reflections of notes unavailable");
        // Also optional: without one of these, only what it is for is missing.
        g_cut_event = orb->method("NoteController", "SendNoteWasCutEvent", 1);
        if (!g_cut_event || !orb->hook("NoteController", "SendNoteWasCutEvent", 1, (void *)hk_CutEvent, (void **)&o_CutEvent)) g_cut_event = NULL, orb_log("linked notes unavailable");
        g_cut_info = orb->method("NoteBasicCutInfoHelper", "GetBasicCutInfo", 12);
        if (!g_cut_info || !orb->hook("GameNoteController", "HandleCut", 5, (void *)hk_HandleCut, (void **)&o_HandleCut)) orb_log("ignored bad cuts unavailable");
        if (!orb->hook("NoteDebrisSpawner", "SpawnDebris", 11, (void *)hk_Debris, (void **)&o_Debris) || !orb->hook("BombExplosionEffect", "SpawnExplosion", 1, (void *)hk_Explosion, (void **)&o_Explosion) ||
            !orb->hook("NoteCutCoreEffectsSpawner", "HandleNoteWasCut", 2, (void *)hk_CutEffects, (void **)&o_CutEffects)) orb_log("cuts without debris unavailable");
        if (!orb->hook("LightSwitchEventEffect", "HandleColorBoostBeatmapEvent", 1, (void *)hk_LightBoost, (void **)&o_LightBoost)) orb_log("boost colours of single lights unavailable");
        g_level_end = orb->hook("PauseController", "OnDestroy", 0, (void *)hk_LevelGone, (void **)&o_LevelGone);
        if (orb->method("MultiplayerConnectedPlayerBeatmapObjectManager", ".ctor", 8) && !orb->hook("MultiplayerConnectedPlayerBeatmapObjectManager", ".ctor", 8, (void *)hk_OtherNotes, (void **)&o_OtherNotes))
            orb_log("the notes of other players in a room are not told apart");
        if (!orb->hook("AudioTimeSyncController", "OnDestroy", 0, (void *)hk_ClockGone, (void **)&o_ClockGone)) orb_log("the end of a song with others is not seen");
        if (!orb->hook("PauseController", "HandlePauseMenuManagerDidFinishResumeAnimation", 0, (void *)hk_Resumed, (void **)&o_Resumed) ||
            !orb->hook("PauseController", "Pause", 0, (void *)hk_Pause, (void **)&o_Pause)) orb_log("pause not seen: moved hands stay moved");
        if (!orb->hook("FlyingObjectEffect", "InitAndPresent", 4, (void *)hk_Fly, (void **)&o_Fly)) orb_log("scores and miss signs stay behind when a map moves the player");
        mods_allow(MAP_MOD);
        orbeats_map_mods_v1.works = MAP_MOD;
        return true;
    }
    return false;
}
