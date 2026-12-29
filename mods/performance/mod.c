// Performance: the game's own quality settings, which the PS4 version doesn't show, and the frame rate of every song in the log.
// SPDX-License-Identifier: GPL-3.0-only
#include <orbis/libkernel.h>
#include <stdio.h>
#include "orbeats_mod.h"

// Seven rows in the v1 SDK. Keep all seven saved resolution indices as Custom,
// and append presets so old profiles retain their exact manual settings.
enum { STOCK = 7, BALANCED, FAST };
ORB_CHOICE(resolution, "Preset / resolution", 0, "Custom 100%", "Custom 90%", "Custom 80%", "Custom 70%", "Custom 60%", "Custom 110%", "Custom 120%", "Game default", "Balanced", "Performance")
ORB_CHOICE(mirror, "Floor reflections", 0, "Default", "Off", "Low", "Medium", "High")
ORB_CHOICE(smoothing, "Anti-aliasing", 0, "Default", "Off", "2x", "4x")
ORB_CHOICE(walls, "Walls", 0, "Default", "Simple", "Medium", "High")
ORB_SWITCH(glow, "Glow", true)
ORB_SWITCH(smoke, "Smoke", true)
ORB_SWITCH(distortion, "Distortion by bombs and walls", true)

// ---------------------------------------------------------------- the frame rate

enum { BINS = 200 };  // of half a millisecond
static uint32_t g_bin[BINS], g_frames;
static uint64_t g_last, g_sum;

static void report(void) {
    if (g_frames > 600) {
        uint32_t slow = g_frames / 100, seen = 0, late = 0;
        int worst = BINS - 1;
        const float mean = (float)g_sum / (float)g_frames / 1000;
        for (; worst > 0 && (seen += g_bin[worst]) < slow; worst--) {}
        for (int i = 0; i < BINS; i++) if ((float)i / 2 > mean * 1.5f) late += g_bin[i];
        char line[200];
        snprintf(line, sizeof(line), "%u frames, %.2f ms each (%.1f per second). The slowest 1 %% took %.1f ms or more, %u were late", g_frames, (double)mean, 1000 / (double)mean, worst / 2.0, late);
        orb_log(line);
    }
    memset(g_bin, 0, sizeof(g_bin));
    g_frames = 0, g_last = g_sum = 0;
}

static void (*o_update)(void *self, const void *method);
static void hk_update(void *self, const void *method) {  // Once per frame while a song is loaded.
    const uint64_t now = sceKernelGetProcessTime();
    const uint64_t took = now - g_last;
    if (g_last && took < 500000) {  // Longer is loading, not playing.
        const uint64_t bin = took / 500;
        g_bin[bin < BINS ? bin : BINS - 1]++, g_frames++, g_sum += took;
    }
    g_last = now;
    o_update(self, method);
}

// ---------------------------------------------------------------- the settings

// Offsets in the settings themselves, which start 16 bytes earlier than an object of the same kind would.
static int f_scale, f_smoothing, f_effect, f_mirror, f_walls, f_distortion, f_smoke, f_waves, f_burn, f_quality;
enum { SIZE = 0x38 };

static void (*o_apply)(void *self, char *settings, int scene, const void *method);
static void hk_apply(void *self, char *settings, int scene, const void *method) {
    static const float SCALE[] = { 1, 0.9f, 0.8f, 0.7f, 0.6f, 1.1f, 1.2f };
    static const int SAMPLES[] = { 0, 0, 2, 4 };
    char *q = settings + f_quality, before[SIZE];
    report();
    memcpy(before, q, SIZE);
    char line[200];
    snprintf(line, sizeof(line), "scene %d. The game's own: resolution %.2f, reflections %d, anti-aliasing %d, walls %d, glow %d, smoke %d, distortion %d", scene, (double)ORB_FIELD(float, q, f_scale),
             ORB_FIELD(int, q, f_mirror), ORB_FIELD(int, q, f_smoothing), ORB_FIELD(int, q, f_walls), ORB_FIELD(int, q, f_effect), ORB_FIELD(char, q, f_smoke), ORB_FIELD(char, q, f_distortion));
    orb_log(line);
    const int mode = resolution.now;
    if (mode == BALANCED || mode == FAST) {
        // Only reduce work; don't raise a lower scene-specific setting.
        ORB_FIELD(float, q, f_scale) *= mode == FAST ? 0.8f : 0.9f;
        ORB_FIELD(int, q, f_mirror) = 0;
        ORB_FIELD(char, q, f_smoke) = 0;
        if (mode == FAST) {
            ORB_FIELD(int, q, f_smoothing) = ORB_FIELD(int, q, f_walls) = ORB_FIELD(int, q, f_effect) = 0;
            ORB_FIELD(char, q, f_distortion) = ORB_FIELD(char, q, f_burn) = 0;
            ORB_FIELD(int, q, f_waves) = 0;
        }
    } else if (mode >= 0 && mode < STOCK) {
        ORB_FIELD(float, q, f_scale) *= SCALE[mode];
        if (mirror.now) ORB_FIELD(int, q, f_mirror) = mirror.now - 1;
        if (smoothing.now) ORB_FIELD(int, q, f_smoothing) = SAMPLES[smoothing.now];
        if (walls.now) ORB_FIELD(int, q, f_walls) = walls.now - 1;
        if (!orb_on(&glow)) ORB_FIELD(int, q, f_effect) = 0;
        if (!orb_on(&smoke)) ORB_FIELD(char, q, f_smoke) = 0;
        if (!orb_on(&distortion)) ORB_FIELD(char, q, f_distortion) = 0;
    }
    snprintf(line, sizeof(line), "scene %d, mode %d sent to game: resolution %.2f, reflections %d, anti-aliasing %d, walls %d, glow %d, smoke %d, distortion %d", scene, mode,
             (double)ORB_FIELD(float, q, f_scale), ORB_FIELD(int, q, f_mirror), ORB_FIELD(int, q, f_smoothing), ORB_FIELD(int, q, f_walls), ORB_FIELD(int, q, f_effect),
             ORB_FIELD(char, q, f_smoke), ORB_FIELD(char, q, f_distortion));
    orb_log(line);
    o_apply(self, settings, scene, method);
    memcpy(q, before, SIZE);  // The game must not save these as its own.
}

static bool start(void) {
#define QUALITY "BeatSaber.Settings.QualitySettings"
    const struct { int *to; const char *cls, *name; } want[] = {
        { &f_quality, "BeatSaber.Settings.Settings", "quality" }, { &f_scale, QUALITY, "vrResolutionScale" }, { &f_smoothing, QUALITY, "antiAliasingLevel" }, { &f_effect, QUALITY, "mainEffect" },
        { &f_mirror, QUALITY, "mirror" }, { &f_walls, QUALITY, "obstacles" }, { &f_distortion, QUALITY, "screenDisplacementEffects" }, { &f_smoke, QUALITY, "smokeGraphics" },
        { &f_waves, QUALITY, "maxShockwaveParticles" }, { &f_burn, QUALITY, "burnMarkTrails" } };
    for (size_t i = 0; i < sizeof(want) / sizeof(*want); i++) {
        const int at = orb->field(want[i].cls, want[i].name) - 16;
        if (at < 0 || (i && at >= SIZE)) return false;
        *want[i].to = at;
    }
    return orb->hook("SettingsApplicatorSO", "ApplyGraphicSettings", 2, (void *)hk_apply, (void **)&o_apply)
        && orb->hook("AudioTimeSyncController", "Update", 0, (void *)hk_update, (void **)&o_update);
}
ORB_MOD("Performance", start, &resolution, &mirror, &smoothing, &walls, &glow, &smoke, &distortion)
