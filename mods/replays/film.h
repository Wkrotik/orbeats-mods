// Saves what the TV shows as a video in the PS4's Capture Gallery, with the console's own recorder. Everything slow happens on a thread of its own.
// The recorder writes an MP4 file to content_tmp, and libSceContentExport copies it to the gallery. Every function is looked up when it is needed: when
// one is missing or says no, the replay plays on without a video, and the log has the answer.
//
// These functions are not in any public documentation of Sony. Signatures and structures: fpPS4 (src/ps4_libscevideorecording.pas), Orbital
// (tools/ida/db_types.json), shadPS4 (video_recording.h, content_export.h); no code is taken from them. HyperNfs' own replay plugin saved videos the same
// way, and the numbers for the recorder are the ones it used. On PS4 both loads returned 0 but the export symbols were missing.
// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <stdatomic.h>
#include <stdlib.h>
#include "orbeats_helpers.h"

#define FILM_FILE "/av_contents/content_tmp/orbeats-replay.mp4"  // Apps may write to this folder. It is on the drive of the gallery.
enum { FILM_SECONDS = 1800, FILM_WAIT = 180 };  // The recorder keeps the last half hour. How long a level may take to load.

struct film_param { uint64_t size, cores; int32_t priority, seconds, mode, output; };                          // Older versions end after `seconds`.
struct film_memory { void *(*take)(size_t size, void *user); void (*give)(void *at, void *user); void *user; };
struct film_about { char title[257], comment[257], type[65]; };                                               // The comment has to stay empty.
struct film_message { int32_t type, number, priority, id, target, user, unknown[2], app, error, unknown2; uint8_t own_icon; char text[1024], icon[1024], rest[1024]; };

static atomic_bool g_film_busy, g_film_go, g_film_stop, g_film_drop;
static bool g_recorder_loaded, g_gallery_loaded, g_film_blocked;
static OrbisPthread g_worker;
static bool g_joinable;

struct gallery {
    int (*init)(const struct film_memory *), (*term)(void), (*begin)(void), (*finish)(int);
    int (*copy)(int, const struct film_about *, const char *, char *, size_t);
};

// Loaded modules can have handles beyond the low range. Ask again after each
// load; retain the low-handle fallback for modules omitted by the system list.
static void *film_find(const char *name) {
    OrbisKernelModule handles[256];
    size_t count = 0;
    if (!sceKernelGetModuleList(handles, 256, &count) && count <= 256) {
        for (size_t i = 0; i < count; ++i) {
            void *at = NULL;
            if (!sceKernelDlsym(handles[i], name, &at) && at) return at;
        }
    }
    for (int h = 0; h < 1024; h++) {
        void *at = NULL;
        if (sceKernelDlsym(h, name, &at) == 0 && at) return at;
    }
    bs_log("video: could not resolve %s", name);
    return NULL;
}
// A successful load isn't proof the expected library is visible to this game.
// On failure report only the two relevant modules, not the whole process list.
static void film_diagnose(void) {
    OrbisKernelModule handles[256];
    size_t count = 0, unreadable = 0;
    int rc = sceKernelGetModuleList(handles, 256, &count);
    if (rc || count > 256) {
        bs_log("video: module list failed: %#x, count %zu", (unsigned)rc, count);
        return;
    }
    bool gallery = false, recorder = false;
    for (size_t i = 0; i < count; i++) {
        OrbisKernelModuleInfo info = { .size = sizeof(info) };
        if (sceKernelGetModuleInfo(handles[i], &info)) { ++unreadable; continue; }
        info.name[sizeof(info.name) - 1] = 0;
        if (strstr(info.name, "ContentExport")) gallery = true;
        else if (strstr(info.name, "VideoRecording")) recorder = true;
    }
    bs_log("video: visible modules: ContentExport=%d VideoRecording=%d unreadable=%zu/%zu", gallery, recorder, unreadable, count);
}
static bool film_ok(const char *what, int code) {
    bs_log("video: %s: %#x", what, (unsigned)code);
    return code >= 0;
}
static void film_tell(const char *text) {
    static struct film_message m;  // Only the thread of the video uses it, and there is only one.
    int (*send)(int, struct film_message *, size_t, int) = film_find("sceKernelSendNotificationRequest");
    memset(&m, 0, sizeof(m));
    m.target = -1;
    snprintf(m.text, sizeof(m.text), "%s", text);
    if (send) send(0, &m, sizeof(m), 0);
}

// Records until film_end(). True when there is a finished file.
static bool film_record(struct gallery *gallery) {
    // Keep one reference per module, not one per song.
    int (*load)(uint32_t) = film_find("sceSysmoduleLoadModule");
    if (!load) return false;
    if (!g_recorder_loaded) g_recorder_loaded = film_ok("recorder loaded", load(0x85));
    if (!g_recorder_loaded) return false;
    if (!g_gallery_loaded) g_gallery_loaded = film_ok("gallery loaded", load(0xA6));
    if (!g_gallery_loaded) return false;
    *gallery = (struct gallery){ film_find("sceContentExportInit"), film_find("sceContentExportTerm"), film_find("sceContentExportStart"),
                                 film_find("sceContentExportFinish"), film_find("sceContentExportFromFile") };
    if (!gallery->init || !gallery->term || !gallery->begin || !gallery->finish || !gallery->copy) {
        film_diagnose();
        return false;
    }
    int (*need)(const struct film_param *) = film_find("sceVideoRecordingQueryMemSize2");
    int (*open)(const char *, const struct film_param *, void *, int) = film_find("sceVideoRecordingOpen2");
    int (*begin)(void) = film_find("sceVideoRecordingStart"), (*stop)(void) = film_find("sceVideoRecordingStop"), (*close)(int) = film_find("sceVideoRecordingClose");
    if (!need || !open || !begin || !stop || !close || g_film_stop) return false;

    // The second form is the shortest that the recorder takes. It leaves out what only HyperNfs' plugin is known to use.
    const struct film_param form[2] = { { 0x20, 0x3F, 700, FILM_SECONDS, 0, 1 }, { 0x18, 0x3F, 700, FILM_SECONDS, 0, 0 } };
    void *memory = NULL;
    size_t size = 0;
    bool opened = false, done = false;
    for (int i = 0; i < 2 && !opened; i++) {
        const int bytes = need(&form[i]);
        if (!film_ok("recorder needs bytes", bytes) || !bytes || bytes > 64 << 20) continue;
        const size_t pages = ((size_t)bytes + 0x3FFF) & ~(size_t)0x3FFF;
        if (sceKernelMmap(0, pages, 3, 0x1000 | 0x2, -1, 0, &memory) < 0 || !memory) { bs_log("video: no memory"); return false; }
        size = pages;
        sceKernelUnlink(FILM_FILE);
        opened = film_ok("recorder opened", open(FILM_FILE, &form[i], memory, (int)size));
        if (!opened) sceKernelMunmap(memory, size), memory = NULL;
    }
    if (!opened) return false;

    uint64_t since = sceKernelGetProcessTime();
    while (!g_film_go && !g_film_stop && sceKernelGetProcessTime() - since < FILM_WAIT * 1000000ull) sceKernelUsleep(5000);
    if (g_film_go && !g_film_stop && film_ok("recording", begin())) {
        since = sceKernelGetProcessTime();
        while (!g_film_stop && sceKernelGetProcessTime() - since < (FILM_SECONDS - 10) * 1000000ull) sceKernelUsleep(20000);
        done = film_ok("recording ended", stop()) && !g_film_drop;
    }
    if (!film_ok(done ? "file closed" : "thrown away", close(!done))) {
        // The recorder may still be using its buffer. Leave it mapped until process exit and never open a second one.
        g_film_blocked = true;
        return false;
    }
    sceKernelMunmap(memory, size);
    return done;
}

static void *film_take(size_t size, void *user) { (void)user; return malloc(size); }
static void film_give(void *at, void *user) { (void)user; free(at); }

static bool film_export(const struct gallery *gallery) {
    static const struct film_memory memory = { film_take, film_give, NULL };
    static const struct film_about about = { "Beat Saber replay", "", "video/mp4" };
    static char path[1024];
    const int ready = gallery->init(&memory);
    if (!film_ok("gallery opened", ready) && (unsigned)ready != 0x809D3005) return false;  // That one: the game has opened it already, then it is not ours to close.
    const int job = gallery->begin();
    bool ok = film_ok("gallery ready", job);
    if (ok) {
        path[0] = 0;
        ok = film_ok("copied to the gallery", gallery->copy(job, &about, FILM_FILE, path, sizeof(path)));
        path[sizeof(path) - 1] = 0;
        ok = film_ok("gallery finished", gallery->finish(job)) && ok;
        if (ok) bs_log("video: it is %s", path);
    }
    if (ready >= 0) film_ok("gallery closed", gallery->term());
    return ok;
}

static void *film_thread(void *unused) {
    (void)unused;
    struct gallery gallery;
    const bool saved = film_record(&gallery) && !g_film_drop && film_export(&gallery);
    sceKernelUnlink(FILM_FILE);
    if (saved) film_tell("The replay is in the Capture Gallery.");
    else if (!g_film_drop) film_tell("The replay could not be saved as a video. Replays go on as usual.");
    g_film_busy = false;
    return NULL;
}

// ---- For the game's thread. Only module_stop may wait for an active recording.

static void film_join(void) {
    if (g_joinable && scePthreadJoin(g_worker, NULL) == 0) g_joinable = false;
}

// Gets the recorder ready, which takes a moment, while the level loads.
static void film_open(void) {
    if (atomic_exchange(&g_film_busy, true)) { bs_log("video: the last one is still being saved, this replay is not recorded"); return; }
    film_join();
    if (g_joinable || g_film_blocked) { bs_log("video: recorder did not close; restart the game"); g_film_busy = false; return; }
    g_film_go = g_film_stop = g_film_drop = false;
    g_joinable = scePthreadCreate(&g_worker, NULL, film_thread, NULL, "OrBeatsVideo") == 0;
    if (!g_joinable) bs_log("video: no thread"), g_film_busy = false;
}
static void film_go(void) { if (g_film_busy && !g_film_stop) g_film_go = true; }
static void film_end(bool keep) {
    if (!g_film_busy || g_film_stop) return;
    if (!keep || !g_film_go) g_film_drop = true;
    g_film_stop = true;
}
static void film_unload(void) {
    film_end(false);
    film_join();
}
