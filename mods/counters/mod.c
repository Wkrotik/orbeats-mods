// Counters: more numbers in the game's own display, below the percentage. The idea is Counters+' by Caeden117; this is written for the PS4.
// SPDX-License-Identifier: GPL-3.0-only
#include <stdio.h>
#include <string.h>
#include "orbeats_helpers.h"

ORB_SWITCH(misses, "Misses", true)
ORB_CHOICE(cuts, "Average cut of each hand", 1, "Off", "Points", "Points and their three parts")
ORB_SWITCH(exact, "Percentage with two decimals", true)

#define FIELDS(X) \
    X(text, "ImmediateRankUIPanel", "_relativeScoreText") X(counter, "ImmediateRankUIPanel", "_relativeScoreAndImmediateRankCounter") \
    X(score, "RelativeScoreAndImmediateRankCounter", "<relativeScore>k__BackingField") X(note, "NoteController", "_noteData") X(color, "NoteData", "<colorType>k__BackingField") \
    X(info, "CutScoreBuffer", "_noteCutInfo") X(before, "CutScoreBuffer", "_beforeCutScore") X(centre, "CutScoreBuffer", "_centerDistanceCutScore") X(after, "CutScoreBuffer", "_afterCutScore") \
    X(direction, "NoteCutInfo", "directionOK") X(speed, "NoteCutInfo", "speedOK") X(saber, "NoteCutInfo", "saberTypeOK") X(soon, "NoteCutInfo", "wasCutTooSoon") X(hand, "NoteCutInfo", "saberType") \
    X(fast, "NoteCutInfo", "saberSpeed") X(map, "BeatmapObjectSpawnController", "_beatmapData") X(all, "BeatmapData", "<cuttableNotesCount>k__BackingField") X(time, "AudioTimeSyncController", "_songTime")
#define X(id, cls, name) static int f_##id;
FIELDS(X)
#undef X
enum { HEADER = 0x10 };  // Fields of a struct are counted as if it were an object.
static const void *m_text, *m_most, *m_length, *m_go, *m_active;
static void *k_map;
static void *(*new_string)(const char *);

static void *g_panel;
// Counters+ NotesCounter (Caeden117, MIT): bomb cuts count as attempts, missed bombs do not.
ORB_CHOICE(notes, "Successful cuts", 0, "Off", "Count", "Count and percentage")
ORB_SWITCH(left, "Notes that are left", false)
ORB_CHOICE(rest, "Time that is left", 0, "Off", "In minutes", "In percent")
ORB_SWITCH(fast, "Speed of each saber at the cut", false)
ORB_NUMBER(big, "Size of these lines", 100, 40, 200, 10, 0, "%")
ORB_SWITCH(combo, "Combo of the game", true)
ORB_SWITCH(multiplier, "Multiplier of the game", true)
ORB_MORE(&rest, &fast, &big.option, &combo, &multiplier)
static int g_bombs, g_misses, g_cuts[2], g_points[2], g_part[2][3], g_good, g_total, g_all, g_hits[2];
static float g_speed[2];
static void *g_clock;
static int time_left(void) {  // In seconds, or -1.
    if (!g_clock || !ORB_FIELD(void *, g_clock, 0x10)) return -1;
    const float now = ORB_FIELD(float, g_clock, f_time), end = ORB_CODE(m_length, float, void *)(g_clock, m_length);
    return !(end > 0) ? -1 : now >= end ? 0 : rest.now == 1 ? (int)(end - now) : (int)(100 * (end - (now > 0 ? now : 0)) / end);
}

static void describe(char *out, size_t size, float score) {
    int n = snprintf(out, size, exact.now ? "%.2f%%" : "%.1f%%", (double)score * 100);
    if (big.option.now != 6 && (size_t)n < size) n += snprintf(out + n, size - (size_t)n, "<size=%d%%>", (int)orb_number(&big));
    if (notes.now && (size_t)n < size) {
        n += snprintf(out + n, size - (size_t)n, "\n%d / %d", g_good, g_total);
        if (notes.now == 2 && g_total && (size_t)n < size)
            n += snprintf(out + n, size - (size_t)n, " - %.1f%%", 100.0 * g_good / g_total);
    }
    if ((size_t)n >= size) return;
    if (misses.now) n += snprintf(out + n, size - (size_t)n, "\n%d miss%s", g_misses, g_misses == 1 ? "" : "es");
    if ((size_t)n < size && cuts.now && (g_cuts[0] || g_cuts[1])) {
        char hand[2][16] = { "-", "-" };
        for (int i = 0; i < 2; i++) if (g_cuts[i]) snprintf(hand[i], sizeof(hand[i]), "%.1f", (double)g_points[i] / g_cuts[i]);
        n += snprintf(out + n, size - (size_t)n, "\n%s | %s", hand[0], hand[1]);
        for (int i = 0; i < 2 && cuts.now == 2 && (size_t)n < size; i++) if (g_cuts[i])
            n += snprintf(out + n, size - (size_t)n, "\n%s %.0f+%.0f+%.0f", i ? "R" : "L", (double)g_part[i][0] / g_cuts[i], (double)g_part[i][1] / g_cuts[i], (double)g_part[i][2] / g_cuts[i]);
    }
    if ((size_t)n < size && fast.now && (g_hits[0] || g_hits[1]))
        n += snprintf(out + n, size - (size_t)n, "\n%.0f | %.0f km/h", g_hits[0] ? (double)g_speed[0] * 3.6 / g_hits[0] : 0, g_hits[1] ? (double)g_speed[1] * 3.6 / g_hits[1] : 0);
    if ((size_t)n < size && left.now && g_all) n += snprintf(out + n, size - (size_t)n, "\n%d left", g_all > g_total - g_bombs ? g_all - g_total + g_bombs : 0);
    const int seconds = rest.now ? time_left() : -1;
    if ((size_t)n < size && seconds >= 0) snprintf(out + n, size - (size_t)n, rest.now == 1 ? "\n-%d:%02d" : "\n%d%% to go", rest.now == 1 ? seconds / 60 : seconds, seconds % 60);
}
static void show(void) {
    void *text = g_panel ? ORB_FIELD(void *, g_panel, f_text) : NULL, *counter = g_panel ? ORB_FIELD(void *, g_panel, f_counter) : NULL;
    if (!text || !ORB_FIELD(void *, text, 0x10) || !counter || !(misses.now || cuts.now || exact.now || notes.now || left.now || rest.now || fast.now)) return;
    char line[400];
    describe(line, sizeof(line), ORB_FIELD(float, counter, f_score));
    ORB_CODE(m_text, void, void *, void *)(text, new_string(line), m_text);
}
static void (*o_refresh)(void *, const void *);
static void hk_refresh(void *self, const void *method) { o_refresh(self, method), g_panel = self, BS_KEEP(g_panel), show(); }

static void (*o_combo)(void *, const void *);
static void hk_combo(void *self, const void *method) { o_combo(self, method), g_panel = NULL, g_good = g_total = g_bombs = g_misses = g_cuts[0] = g_cuts[1] = g_points[0] = g_points[1] = 0, memset(g_part, 0, sizeof(g_part)), memset(g_hits, 0, sizeof(g_hits)), memset(g_speed, 0, sizeof(g_speed)); }  // A new song.
static void (*o_missed)(void *, void *, const void *);
static void hk_missed(void *self, void *note, const void *method) {
    o_missed(self, note, method);
    const void *data = note ? ORB_FIELD(void *, note, f_note) : NULL;
    if (data && ORB_FIELD(int, data, f_color) != -1) g_total++, g_misses++, show();  // Not a bomb.
}
static void (*o_cut)(void *, void *, const char *, const void *);
static void hk_cut(void *self, void *note, const char *info, const void *method) {
    o_cut(self, note, info, method);
    const void *data = note ? ORB_FIELD(void *, note, f_note) : NULL;
    const bool good = info[f_direction - HEADER] && info[f_speed - HEADER] && info[f_saber - HEADER] && !info[f_soon - HEADER];
    if (!data) return;
    g_total++;
    bool bomb = ORB_FIELD(int, data, f_color) == -1;
    if (bomb) g_bombs++;
    const int hand = *(const int *)(info + f_hand - HEADER);
    const float speed = *(const float *)(info + f_fast - HEADER);
    if (!bomb && (hand == 0 || hand == 1) && speed >= 0 && speed < 200) g_hits[hand]++, g_speed[hand] += speed;
    if (!bomb && good) g_good++;
    if (!bomb && !good) g_misses++;
    if (notes.now || left.now || fast.now || (!bomb && !good)) show();
}
static void (*o_scored)(void *, void *, const void *);
static void hk_scored(void *self, void *swing, const void *method) {
    // Before the original, which may give the object back for the next note.
    const int hand = ORB_FIELD(int, self, f_info + f_hand - HEADER);
    o_scored(self, swing, method);
    if (ORB_CODE(m_most, int, void *)(self, m_most) != 115 || (hand != 0 && hand != 1)) return;  // Arcs and chains have other limits.
    const int part[3] = { ORB_FIELD(int, self, f_before), ORB_FIELD(int, self, f_centre), ORB_FIELD(int, self, f_after) };
    g_cuts[hand]++;
    for (int i = 0; i < 3; i++) g_points[hand] += part[i], g_part[hand][i] += part[i];
}

// The clock of the song, how many notes it has, and what the display can do without.
static void (*o_spawner)(void *, const void *), (*o_time)(void *, const void *), (*o_combo_text)(void *, const void *), (*o_multiplier_text)(void *, const void *);
static void hk_spawner(void *self, const void *method) {
    o_spawner(self, method);
    void *map = ORB_FIELD(void *, self, f_map);
    g_all = map && ORB_FIELD(void *, map, 0) == k_map ? ORB_FIELD(int, map, f_all) : 0;
}
static void hk_time(void *self, const void *method) {
    o_time(self, method);
    static int last;
    if (g_clock != self) g_clock = self, BS_KEEP(g_clock), last = -1;
    if (!rest.now) return;
    const int now = time_left();
    if (now != last) last = now, show();
}
static void hide_part(void *part) {
    void *go = ORB_CODE(m_go, void *, void *)(part, m_go);
    if (go) ORB_CODE(m_active, void, void *, bool)(go, false, m_active);
}
static void hk_combo_text(void *self, const void *method) { o_combo_text(self, method); if (!orb_on(&combo)) hide_part(self); }
static void hk_multiplier_text(void *self, const void *method) { o_multiplier_text(self, method); if (!orb_on(&multiplier)) hide_part(self); }

static bool start(void) {
    if (!bs_runtime_ready()) return false;
#define X(id, cls, name) if ((f_##id = orb->field(cls, name)) < 0) return false;
    FIELDS(X)
#undef X
    return (m_text = orb->method("TMPro.TMP_Text", "set_text", 1)) && (m_most = orb->method("CutScoreBuffer", "get_maxPossibleCutScore", 0)) && (*(void **)&new_string = orb->runtime("il2cpp_string_new"))
        && (m_length = orb->method("AudioTimeSyncController", "get_songLength", 0)) && (m_go = orb->method("UnityEngine.Component", "get_gameObject", 0)) && (m_active = orb->method("UnityEngine.GameObject", "SetActive", 1))
        && (k_map = orb->class_named("BeatmapData")) && orb->hook("BeatmapObjectSpawnController", "Start", 0, (void *)hk_spawner, (void **)&o_spawner) && orb->hook("AudioTimeSyncController", "Update", 0, (void *)hk_time, (void **)&o_time)
        && orb->hook("ComboUIController", "Start", 0, (void *)hk_combo_text, (void **)&o_combo_text) && orb->hook("ScoreMultiplierUIController", "Start", 0, (void *)hk_multiplier_text, (void **)&o_multiplier_text)
        && orb->hook("ImmediateRankUIPanel", "RefreshUI", 0, (void *)hk_refresh, (void **)&o_refresh) && orb->hook("ComboController", "Start", 0, (void *)hk_combo, (void **)&o_combo)
        && orb->hook("ComboController", "HandleNoteWasMissed", 1, (void *)hk_missed, (void **)&o_missed) && orb->hook("ComboController", "HandleNoteWasCut", 2, (void *)hk_cut, (void **)&o_cut)
        && orb->hook("CutScoreBuffer", "HandleSaberSwingRatingCounterDidFinish", 1, (void *)hk_scored, (void **)&o_scored);
}
ORB_MOD("Counters", start, &exact, &misses, &cuts, &notes, &left)
