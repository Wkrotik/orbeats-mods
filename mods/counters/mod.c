// Counters: more numbers in the game's own display, below the percentage. The idea is Counters+' by Caeden117; this is written for the PS4.
// SPDX-License-Identifier: GPL-3.0-only
#include <stdio.h>
#include "orbeats_helpers.h"

ORB_SWITCH(misses, "Misses", true)
ORB_SWITCH(cuts, "Average cut of each hand", true)
ORB_SWITCH(exact, "Percentage with two decimals", true)

#define FIELDS(X) \
    X(text, "ImmediateRankUIPanel", "_relativeScoreText") X(counter, "ImmediateRankUIPanel", "_relativeScoreAndImmediateRankCounter") \
    X(score, "RelativeScoreAndImmediateRankCounter", "<relativeScore>k__BackingField") X(note, "NoteController", "_noteData") X(color, "NoteData", "<colorType>k__BackingField") \
    X(info, "CutScoreBuffer", "_noteCutInfo") X(before, "CutScoreBuffer", "_beforeCutScore") X(centre, "CutScoreBuffer", "_centerDistanceCutScore") X(after, "CutScoreBuffer", "_afterCutScore") \
    X(direction, "NoteCutInfo", "directionOK") X(speed, "NoteCutInfo", "speedOK") X(saber, "NoteCutInfo", "saberTypeOK") X(soon, "NoteCutInfo", "wasCutTooSoon") X(hand, "NoteCutInfo", "saberType")
#define X(id, cls, name) static int f_##id;
FIELDS(X)
#undef X
enum { HEADER = 0x10 };  // Fields of a struct are counted as if it were an object.
static const void *m_text, *m_most;
static void *(*new_string)(const char *);

static void *g_panel;
// Counters+ NotesCounter (Caeden117, MIT): bomb cuts count as attempts, missed bombs do not.
ORB_CHOICE(notes, "Successful cuts", 0, "Off", "Count", "Count and percentage")
static int g_misses, g_cuts[2], g_points[2], g_good, g_total;

static void describe(char *out, size_t size, float score) {
    int n = snprintf(out, size, exact.now ? "%.2f%%" : "%.1f%%", (double)score * 100);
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
        snprintf(out + n, size - (size_t)n, "\n%s | %s", hand[0], hand[1]);
    }
}
static void show(void) {
    void *text = g_panel ? ORB_FIELD(void *, g_panel, f_text) : NULL, *counter = g_panel ? ORB_FIELD(void *, g_panel, f_counter) : NULL;
    if (!text || !ORB_FIELD(void *, text, 0x10) || !counter || !(misses.now || cuts.now || exact.now || notes.now)) return;
    char line[160];
    describe(line, sizeof(line), ORB_FIELD(float, counter, f_score));
    ORB_CODE(m_text, void, void *, void *)(text, new_string(line), m_text);
}
static void (*o_refresh)(void *, const void *);
static void hk_refresh(void *self, const void *method) { o_refresh(self, method), g_panel = self, BS_KEEP(g_panel), show(); }

static void (*o_combo)(void *, const void *);
static void hk_combo(void *self, const void *method) { o_combo(self, method), g_panel = NULL, g_good = g_total = g_misses = g_cuts[0] = g_cuts[1] = g_points[0] = g_points[1] = 0; }  // A new song.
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
    if (!bomb && good) g_good++;
    if (!bomb && !good) g_misses++;
    if (notes.now || (!bomb && !good)) show();
}
static void (*o_scored)(void *, void *, const void *);
static void hk_scored(void *self, void *swing, const void *method) {
    // Before the original, which may give the object back for the next note.
    const int hand = ORB_FIELD(int, self, f_info + f_hand - HEADER);
    o_scored(self, swing, method);
    if (ORB_CODE(m_most, int, void *)(self, m_most) != 115 || (hand != 0 && hand != 1)) return;  // Arcs and chains have other limits.
    g_cuts[hand]++, g_points[hand] += ORB_FIELD(int, self, f_before) + ORB_FIELD(int, self, f_centre) + ORB_FIELD(int, self, f_after);
}

static bool start(void) {
    if (!bs_runtime_ready()) return false;
#define X(id, cls, name) if ((f_##id = orb->field(cls, name)) < 0) return false;
    FIELDS(X)
#undef X
    return (m_text = orb->method("TMPro.TMP_Text", "set_text", 1)) && (m_most = orb->method("CutScoreBuffer", "get_maxPossibleCutScore", 0)) && (*(void **)&new_string = orb->runtime("il2cpp_string_new"))
        && orb->hook("ImmediateRankUIPanel", "RefreshUI", 0, (void *)hk_refresh, (void **)&o_refresh) && orb->hook("ComboController", "Start", 0, (void *)hk_combo, (void **)&o_combo)
        && orb->hook("ComboController", "HandleNoteWasMissed", 1, (void *)hk_missed, (void **)&o_missed) && orb->hook("ComboController", "HandleNoteWasCut", 2, (void *)hk_cut, (void **)&o_cut)
        && orb->hook("CutScoreBuffer", "HandleSaberSwingRatingCounterDidFinish", 1, (void *)hk_scored, (void **)&o_scored);
}
ORB_MOD("Counters", start, &misses, &cuts, &exact, &notes)
