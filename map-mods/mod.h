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
        mods_allow(MAP_MOD);
        orbeats_map_mods_v1.works = MAP_MOD;
        return true;
    }
    return false;
}
