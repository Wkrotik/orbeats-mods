// Songs that are installed while the game runs. The game loads its list again, and its song menu asks for the songs of the tab again.
// After Quest SongCore (MIT, LICENSE.upstream), src/SongLoader/NavigationControllerUpdater.cpp.
// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "orbeats_live.h"

#define SONG_MENU "LevelFilteringNavigationController"
static void *g_model;  // The game's list of songs.
static BsMethod *m_reload, *m_update_menu, *m_every;
static int f_custom_packs, f_all_packs;
static bool g_live;
static unsigned g_times;

static bool live_ready(void) {
    return (m_reload = bs_method("BeatmapLevelsModel", "ReloadAllBeatmapLevelPacks", 0)) && (m_update_menu = bs_method(SONG_MENU, "UpdateCustomSongs", 0))
        && (m_every = bs_method("UnityEngine.Resources", "FindObjectsOfTypeAll", 1)) && (f_custom_packs = bs_field(SONG_MENU, "_customLevelPacks")) >= 0 && (f_all_packs = bs_field(SONG_MENU, "_allOfficialBeatmapLevelPacks")) >= 0 && bs_class(SONG_MENU);
}
static bool refresh(void) {
    if (!g_live || !g_model || !songs_changed()) return false;
    g_times++;  // First: mods look at it when the game shows its lists again.
    BS_CODE(m_reload, void, void *)(g_model, m_reload);  // OrBeats' hook in there calls loaded().
    void *menus = songs_in_tab() ? BS_CODE(m_every, void *, void *)(il2cpp_type_get_object(il2cpp_class_get_type(bs_class(SONG_MENU))), m_every) : NULL;
    for (uint64_t i = 0; menus && i < BS_FIELD(uint64_t, menus, 0x18); i++) {
        void *menu = BS_FIELD(void *, menus, 0x20 + 8 * i);
        if (!bs_alive(menu) || !BS_FIELD(void *, menu, f_all_packs)) continue;  // One that was not opened yet asks for all of them then.
        BS_SET(menu, f_custom_packs, NULL);
        BS_CODE(m_update_menu, void, void *)(menu, m_update_menu);
    }
    bs_log("the list of songs was loaded again");
    return true;
}
static unsigned times(void) { return g_times; }
static unsigned works_now(void) { return g_works; }
__attribute__((visibility("default"))) const struct orb_live orbeats_live_songs_v1 = { ORB_LIVE_MARK, refresh, songs_has, times, works_now };
