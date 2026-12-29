// BSNightcore: a faster song sounds higher and a slower one deeper, as if the tape ran at another speed.
// After BSNightcoreQuest by Tatenshi (GPL-3.0, LICENSE.upstream), b54d1c60411889da29566407752c5d64b2dae872: src/main.cpp. Previews keep their usual length here.
// SPDX-License-Identifier: GPL-3.0-only
#include "orbeats_helpers.h"

ORB_SWITCH(practice, "Also in practice", true)
ORB_SWITCH(slower, "Also when a song is slower", true)
ORB_SWITCH(preview, "Also for the preview in the menu", true)

#define SETUP "GameplayCoreSceneSetupData"
#define PANEL "GameplayModifiersPanelController"
#define PAGE "GameplaySetupViewController"
#define FIELDS(X) \
    X(data, "GameplayCoreInstaller", "_sceneSetupData") X(audio, "GameplayCoreInstaller", "_audioManager") X(modifiers, SETUP, "gameplayModifiers") X(practising, SETUP, "practiceSettings") \
    X(practice_speed, "PracticeSettings", "_songSpeedMul") X(chosen, PANEL, "_gameplayModifiers") X(panel, PAGE, "_gameplayModifiersPanelController") X(menu_audio, "SongPreviewPlayer", "_audioManager")
#define METHODS(X) X(speed, "GameplayModifiers", "get_songSpeedMul", 0) X(set_pitch, "AudioManagerSO", "set_musicPitch", 1) X(set_speed, "AudioManagerSO", "set_musicSpeed", 1)
#define X(id, cls, name) static int f_##id;
FIELDS(X)
#undef X
#define X(id, cls, name, argc) static const void *m_##id;
METHODS(X)
#undef X
static void *g_audio;  // An asset of the game that is always there.
static bool g_changed;
static void set(const void *method, void *audio, float value) { ORB_CODE(method, void, void *, float)(audio, value, method); }

// The game plays the music faster and brings its pitch back with an effect. Without that effect the pitch follows the speed.
static void (*o_install)(void *, const void *);
static void hk_install(void *self, const void *method) {
    o_install(self, method);
    void *data = ORB_FIELD(void *, self, f_data), *audio = ORB_FIELD(void *, self, f_audio), *practising = data ? ORB_FIELD(void *, data, f_practising) : NULL, *modifiers = data ? ORB_FIELD(void *, data, f_modifiers) : NULL;
    if (!audio || (!practising && !modifiers) || (practising && !orb_on(&practice))) return;
    const float speed = practising ? ORB_FIELD(float, practising, f_practice_speed) : ORB_CODE(m_speed, float, void *)(modifiers, m_speed);
    if (speed > 1 || (speed < 1 && orb_on(&slower))) set(m_set_pitch, audio, 1);
}

static void follow(void *panel) {  // The preview plays as fast as the song will.
    void *modifiers = panel ? ORB_FIELD(void *, panel, f_chosen) : NULL;
    if (!g_audio || !modifiers || !orb_on(&preview)) return;
    float speed = ORB_CODE(m_speed, float, void *)(modifiers, m_speed);
    if (speed < 1 && !orb_on(&slower)) speed = 1;
    set(m_set_speed, g_audio, speed), set(m_set_pitch, g_audio, 1);
    g_changed = true;
}
static void (*o_player)(void *, const void *), (*o_panel)(void *, const void *), (*o_page)(void *, bool, bool, bool, const void *), (*o_gone)(void *, const void *);
static void hk_player(void *self, const void *method) { o_player(self, method), g_audio = ORB_FIELD(void *, self, f_menu_audio), BS_KEEP(g_audio); }
static void hk_panel(void *self, const void *method) { o_panel(self, method), follow(self); }
static void hk_page(void *self, bool first, bool added, bool enabling, const void *method) { o_page(self, first, added, enabling, method), follow(ORB_FIELD(void *, self, f_panel)); }
static void hk_gone(void *self, const void *method) {
    o_gone(self, method);
    if (g_changed && g_audio) set(m_set_speed, g_audio, 1);
    g_changed = false;
}

static bool start(void) {
    if (!bs_runtime_ready()) return false;
#define X(id, cls, name) if ((f_##id = orb->field(cls, name)) < 0) return false;
    FIELDS(X)
#undef X
#define X(id, cls, name, argc) if (!(m_##id = orb->method(cls, name, argc))) return false;
    METHODS(X)
#undef X
    return orb->hook("GameplayCoreInstaller", "InstallBindings", 0, (void *)hk_install, (void **)&o_install) && orb->hook("SongPreviewPlayer", "OnEnable", 0, (void *)hk_player, (void **)&o_player)
        && orb->hook(PANEL, "RefreshTotalMultiplierAndRankUI", 0, (void *)hk_panel, (void **)&o_panel) && orb->hook(PAGE, "DidActivate", 3, (void *)hk_page, (void **)&o_page)
        && orb->hook(PAGE, "OnDisable", 0, (void *)hk_gone, (void **)&o_gone);
}
ORB_MOD("BSNightcore", start, &practice, &slower, &preview)
