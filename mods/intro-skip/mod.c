// Intro Skip: a trigger jumps over the quiet part before the first note and after the last one. The times are those of the PC mod by Loloppe (MIT);
// the code is written for the PS4. SPDX-License-Identifier: GPL-3.0-only
#include <stdio.h>
#include "orbeats_room.h"

ORB_SWITCH(intro, "Skip the intro with a trigger", true)
ORB_SWITCH(outro, "Skip the end with a trigger", true)
ORB_CHOICE(gesture, "Skip gesture", 0, "Either trigger", "Both triggers")

#define FIELDS(X) \
    X(data, "BeatmapObjectSpawnController", "_beatmapData") X(time, "BeatmapDataItem", "<time>k__BackingField") X(color, "NoteData", "<colorType>k__BackingField") \
    X(audio, "AudioTimeSyncController", "_audioSource") X(song_time, "AudioTimeSyncController", "_songTime") X(state, "AudioTimeSyncController", "_state")
#define X(id, cls, name) static int f_##id;
FIELDS(X)
#undef X
static const void *m_items, *m_length, *m_trigger, *m_seek;
static void *k_map, *k_note;

// ---- When the notes begin and end. A LinkedList is a ring: its head comes after its last node. These classes are .NET's and have no names to ask for.
struct node { void *cls, *lock; void *list; struct node *next, *prev; void *item; };
struct list { void *cls, *lock; struct node *head; int count; };
static float g_first = -1, g_last = -1;
static bool is_note(const void *item) { return item && ORB_FIELD(void *, item, 0) == k_note && ORB_FIELD(int, item, f_color) != -1; }  // -1: a bomb.
static float find_note(const struct list *all, bool from_end) {
    const struct node *at = all->head;
    if (at && from_end) at = at->prev;
    for (int i = 0; at && at->list == all && i < all->count; i++, at = from_end ? at->prev : at->next)
        if (is_note(at->item)) return ORB_FIELD(float, at->item, f_time);
    return -1;
}
static bool g_listening, g_pulled, g_released;
static void *first, *second;
static unsigned samples;
static float left, right;
static void (*o_spawner)(void *, const void *);
static void hk_spawner(void *self, const void *method) {
    // The game can recreate both controllers between levels, including retries.
    first = second = NULL;
    samples = 0;
    left = right = 1;
    g_listening = g_pulled = g_released = false;
    o_spawner(self, method);
    void *map = ORB_FIELD(void *, self, f_data);
    const struct list *all = map && ORB_FIELD(void *, map, 0) == k_map ? ORB_CODE(m_items, struct list *, void *)(map, m_items) : NULL;
    g_first = all ? find_note(all, false) : -1, g_last = all ? find_note(all, true) : -1;
    if (g_first >= 0 && in_room()) { g_first = -1, orb_log("not with other players: everybody hears the same part of the song"); return; }  // As on PC, where it is only for songs alone.
    char line[96];
    snprintf(line, sizeof(line), "first note %.2fs, last %.2fs; intro %d, outro %d", (double)g_first, (double)g_last, intro.now, outro.now);
    orb_log(line);
}

// ---- The trigger. The one that started the song has to be let go first.
static void (*o_controller)(void *, const void *);
static void hk_controller(void *self, const void *method) {
    o_controller(self, method);
    if (!g_listening) { first = second = NULL; samples = 0; left = right = 1; return; }
    const float now = ORB_CODE(m_trigger, float, void *)(self, m_trigger);
    if (!first || first == self) first = self, left = now, samples |= 1;
    else if (!second || second == self) second = self, right = now, samples |= 2;
    else return;
    // Never combine a fresh press with a stale trigger from the previous update.
    if (gesture.now && samples != 3) return;
    const bool down = gesture.now ? left > 0.8f && right > 0.8f : left > 0.8f || right > 0.8f;
    g_pulled |= down && g_released, g_released = left < 0.3f && right < 0.3f ? true : g_released && !down;
}

// ---- Where to jump to, or -1.
static float target(float now, float first, float last, float length) {
    if (intro.now && first > 5 && now < first - 3) return first - 2;
    if (outro.now && last > 0 && now > last + 0.5f && length - last >= 5 && now < length - 2.5f) return length - 1.5f;
    return -1;
}
static void (*o_update)(void *, const void *);
static void hk_update(void *self, const void *method) {
    o_update(self, method);
    void *audio = ORB_FIELD(void *, self, f_audio);
    const float now = ORB_FIELD(float, self, f_song_time);
    const float to = g_first >= 0 && ORB_FIELD(int, self, f_state) == 0 && audio ? target(now, g_first, g_last, ORB_CODE(m_length, float, void *)(self, m_length)) : -1;
    samples = 0;
    g_listening = to >= 0;
    if (to < 0) { g_pulled = g_released = false; return; }
    if (!g_pulled) return;
    g_pulled = g_released = false;
    char line[80];
    snprintf(line, sizeof(line), "from %.1f to %.1f seconds", (double)now, (double)to);
    orb_log(line);
    ORB_CODE(m_seek, void, void *, float)(audio, to, m_seek);  // The game follows its music.
}

static bool start(void) {
    if (!bs_runtime_ready() || !room_ready()) orb_log("cannot tell whether others play along");
#define X(id, cls, name) if ((f_##id = orb->field(cls, name)) < 0) return false;
    FIELDS(X)
#undef X
    return (k_map = orb->class_named("BeatmapData")) && (k_note = orb->class_named("NoteData")) && (m_items = orb->method("BeatmapData", "get_allBeatmapDataItems", 0))
        && (m_length = orb->method("AudioTimeSyncController", "get_songLength", 0)) && (m_trigger = orb->method("VRController", "get_triggerValue", 0))
        && (m_seek = orb->method("UnityEngine.AudioSource", "set_time", 1)) && orb->hook("BeatmapObjectSpawnController", "Start", 0, (void *)hk_spawner, (void **)&o_spawner)
        && orb->hook("VRController", "Update", 0, (void *)hk_controller, (void **)&o_controller) && orb->hook("AudioTimeSyncController", "Update", 0, (void *)hk_update, (void **)&o_update);
}
ORB_MOD("Intro Skip", start, &intro, &outro, &gesture)
