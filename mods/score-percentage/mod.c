// Score Percentage: how much of the possible score you got, and how far you are from your best.
// It shows what ScorePercentage for Quest shows (Royston1999/ScorePercentage-Quest efd107b, which has no license); the code is our own. Not here: multiplayer, pp and the window with details.
// SPDX-License-Identifier: GPL-3.0-only
#include <stdlib.h>
#include "orbeats_ui.h"

ORB_SWITCH(results, "Percentage after a song", true)
ORB_SWITCH(difference, "Compare with your best", true)
ORB_SWITCH(menu, "Percentage in the song selection", true)

#define PAGE "ResultsViewController"
#define RESULT "LevelCompletionResults"
#define STATS "PlayerLevelStatsData"
#define FILE_NAME "best-scores.txt"
#define FIELDS(X) \
    X(score_text, PAGE, "_scoreText") X(rank_text, PAGE, "_rankText") X(cuts_text, PAGE, "_goodCutsPercentageText") X(result, PAGE, "_levelCompletionResults") X(map, PAGE, "_transformedBeatmapData") X(practice, PAGE, "_practice") \
    X(key, PAGE, "_beatmapKey") X(record, PAGE, "_newHighScoreText") X(score, RESULT, "modifiedScore") X(ended, RESULT, "levelEndStateType") X(bad, RESULT, "badCutsCount") X(missed, RESULT, "missedCount") \
    X(best, STATS, "_highScore") X(valid, STATS, "_validScore") X(stats_id, STATS, "_levelID") X(stats_difficulty, STATS, "_difficulty") X(stats_mode, STATS, "_beatmapCharacteristic") \
    X(mode_name, "BeatmapCharacteristicSO", "_serializedName") X(menu_rank, "LevelStatsView", "_maxRankText") X(level, "StandardLevelDetailView", "_beatmapLevel") X(level_id, "BeatmapLevel", "levelID") \
    X(notes, "BeatmapBasicData", "notesCount") X(cuttable, "BeatmapBasicData", "cuttableObjectsCount")
#define METHODS(X) \
    X(most, "ScoreModel", "ComputeMaxMultipliedScoreForBeatmap", 1) X(most_quick, "ScoreModel", "ComputeQuickInaccurateMaxMultipliedScoreForBeatmap", 1) X(basic, "BeatmapLevel", "GetDifficultyBeatmapData", 2) \
    X(get_text, "TMPro.TMP_Text", "get_text", 0) X(place, "UnityEngine.RectTransform", "get_anchoredPosition", 0)
#define X(id, cls, name) static int f_##id;
FIELDS(X)
#undef X
#define X(id, cls, name, argc) static BsMethod *m_##id;
METHODS(X)
#undef X

// ---- What the game does not keep: the mistakes of your best, and what the most possible is.
enum { MOST = 600 };
struct best { uint64_t song; int most, score, mistakes; };
static struct best g_best[MOST];
static int g_count;
struct key { void *mode; int difficulty; void *level; };  // BeatmapKey
static uint64_t mix(uint64_t h, void *string) {
    for (int i = 0, n = string ? BS_FIELD(int, string, 0x10) : 0; i < n; i++) h = (h ^ BS_FIELD(uint16_t, string, 0x14 + 2 * i)) * 0x100000001b3u;
    return h * 31 + 7;
}
static uint64_t song_of(const struct key *k) {
    const uint64_t h = mix(mix(0xcbf29ce484222325u, k->level), k->mode ? BS_FIELD(void *, k->mode, f_mode_name) : NULL);
    return (h ^ (uint64_t)(uint32_t)k->difficulty) * 0x100000001b3u;
}
static struct best *find(uint64_t song) { for (int i = 0; i < g_count; i++) if (g_best[i].song == song) return &g_best[i]; return NULL; }
static char g_text[MOST * 56];
static void load(void) {
    if (!orb->option_read(FILE_NAME, g_text, sizeof(g_text))) return;
    for (char *line = g_text; *line && g_count < MOST;) {
        struct best b;
        char *end = line;
        b.song = strtoull(line, &end, 16), b.most = (int)strtol(end, &end, 10), b.score = (int)strtol(end, &end, 10), b.mistakes = (int)strtol(end, &end, 10);
        if (b.song && b.most > 0 && b.score >= 0 && b.mistakes >= 0 && (*end == '\n' || !*end)) g_best[g_count++] = b;
        line += strcspn(line, "\n"), line += *line == '\n';
    }
}
static void keep(struct best b) {
    struct best *old = find(b.song);
    if (!old && g_count == MOST) memmove(g_best, g_best + 1, sizeof(*g_best) * --g_count);  // The oldest one.
    if (old) *old = b; else g_best[g_count++] = b;
    size_t at = 0;
    for (int i = 0; i < g_count; i++) at += (size_t)snprintf(g_text + at, sizeof(g_text) - at, "%016llx %d %d %d\n", (unsigned long long)g_best[i].song, g_best[i].most, g_best[i].score, g_best[i].mistakes);
    orb->option_write(FILE_NAME, g_text);
}

// ---- Texts
static const char *grouped(int n, char out[16]) {  // 1 234 567, as the game writes scores.
    char plain[12];
    const int length = snprintf(plain, sizeof(plain), "%d", n < 0 ? -n : n);
    int at = 0;
    for (int i = 0; i < length; i++) { if (i && (length - i) % 3 == 0) out[at++] = ' '; out[at++] = plain[i]; }
    return out[at] = 0, out;
}
static const char *shade(bool good) { return good ? "#4CC94C" : "#E0524C"; }
static void say(void *text, const char *what) { if (bs_alive(text)) CALL(text_rich, void, (void *, bool), text, true), CALL(text, void, (void *, void *), text, il2cpp_string_new(what)); }  // The rank under the leaderboard shows tags as text otherwise.
static void add_to(void *text, const char *what) {  // Behind what the game wrote.
    void *now = bs_alive(text) ? CALL(get_text, void *, (void *), text) : NULL;
    char all[200];
    const int n = now ? BS_FIELD(int, now, 0x10) : 0;
    if (n >= 100) return;
    for (int i = 0; i < n; i++) { const uint16_t c = BS_FIELD(uint16_t, now, 0x14 + 2 * i); if (c > 126) return; all[i] = (char)c; }
    snprintf(all + n, sizeof(all) - (size_t)n, "%s", what), say(text, all);
}
static struct { void *page, *score, *rank, *score_go, *rank_go; } g_below;
static void *below(void *text, void **go) {
    void *tr = CALL(comp_tr, void *, (void *), text), *copy = copy_of(text, CALL(tr_parent, void *, (void *), tr), go);
    struct vec2 at = CALL(place, struct vec2, (void *), tr);
    at.y -= 5.5f;
    CALL(position, void, (void *, struct vec2), copy, at);
    return within(copy, k_tmp);
}
static void show_below(void *page, bool on, int score, float percent) {
    void *score_text = BS_FIELD(void *, page, f_score_text), *rank_text = BS_FIELD(void *, page, f_rank_text);
    if (on && (g_below.page != page || !bs_alive(g_below.score_go) || !bs_alive(g_below.rank_go))) {
        if (!bs_alive(score_text) || !bs_alive(rank_text)) return;
        g_below.page = page, g_below.score = below(score_text, &g_below.score_go), g_below.rank = below(rank_text, &g_below.rank_go), BS_KEEP(g_below);
    }
    if (g_below.page != page) return;
    activate(g_below.score_go, on), activate(g_below.rank_go, on);
    if (!on) return;
    char line[96], number[16];
    snprintf(line, sizeof(line), "<size=40%%><color=%s>%c%s", shade(score >= 0), score < 0 ? '-' : '+', grouped(score, number)), say(g_below.score, line);
    snprintf(line, sizeof(line), "<size=40%%><color=%s>%+.2f%%", shade(percent >= 0), (double)percent), say(g_below.rank, line);
}

// ---- After a song
static struct { uint64_t song; int score; bool ready; } g_before;  // Your best until this song.
static void (*o_process)(const struct key *, void *, void *, void *, void *, void *, BsMethod *);
static void hk_process(const struct key *key, void *player, void *stats, void *result, void *map, void *boards, BsMethod *method) {
    g_before.ready = key && stats;
    if (g_before.ready) g_before.song = song_of(key), g_before.score = BS_FIELD(bool, stats, f_valid) ? BS_FIELD(int, stats, f_best) : 0;
    o_process(key, player, stats, result, map, boards, method);
}
static void (*o_page)(void *, bool, bool, bool, BsMethod *);
static void hk_page(void *self, bool first, bool added, bool enabling, BsMethod *method) {
    o_page(self, first, added, enabling, method);
    void *result = BS_FIELD(void *, self, f_result), *map = BS_FIELD(void *, self, f_map);
    const uint64_t song = song_of(&BS_FIELD(struct key, self, f_key));
    const bool known = g_before.ready && g_before.song == song && !BS_FIELD(bool, self, f_practice);
    g_before.ready = false;
    const int most = result && map && BS_FIELD(int, result, f_ended) == 1 ? CALL(most, int, (void *), map) : 0;  // 1: to the end
    if (most <= 0) { show_below(self, false, 0, 0); return; }
    const int score = BS_FIELD(int, result, f_score), mistakes = BS_FIELD(int, result, f_bad) + BS_FIELD(int, result, f_missed);
    const float percent = 100.0f * (float)score / (float)most;
    char line[96];
    if (orb_on(&results)) snprintf(line, sizeof(line), "%.2f<size=45%%>%%", (double)percent), say(BS_FIELD(void *, self, f_rank_text), line);
    const struct best *old = find(song);
    const bool compare = known && g_before.score > 0 && orb_on(&difference);
    show_below(self, compare, score - g_before.score, percent - 100.0f * (float)g_before.score / (float)most);
    if (compare) activate(BS_FIELD(void *, self, f_record), false);  // It is where the difference is.
    if (compare && old && old->score == g_before.score && old->mistakes != mistakes)
        snprintf(line, sizeof(line), " <size=50%%><color=%s>%+d", shade(mistakes < old->mistakes), mistakes - old->mistakes), add_to(BS_FIELD(void *, self, f_cuts_text), line);
    if (known && score > g_before.score) keep((struct best){ song, most, score, mistakes });
}

// ---- In the song selection
static void *g_view;
static void (*o_view)(void *, BsMethod *), (*o_stats)(void *, void *, BsMethod *);
static void hk_view(void *self, BsMethod *method) { g_view = self, BS_KEEP(g_view), o_view(self, method); }
static bool same(void *a, void *b) { return a && b && BS_FIELD(int, a, 0x10) == BS_FIELD(int, b, 0x10) && !memcmp(&BS_FIELD(char, a, 0x14), &BS_FIELD(char, b, 0x14), 2 * (size_t)BS_FIELD(int, a, 0x10)); }
static int most_of(const struct key *k) {
    const struct best *b = find(song_of(k));
    if (b) return b->most;
    void *level = bs_alive(g_view) ? BS_FIELD(void *, g_view, f_level) : NULL;
    if (!level || !k->mode || !same(BS_FIELD(void *, level, f_level_id), k->level)) return 0;
    void *basic = CALL(basic, void *, (void *, void *, int), level, k->mode, k->difficulty);
    // The game's quick way is only right for charts without chains.
    return basic && BS_FIELD(int, basic, f_notes) == BS_FIELD(int, basic, f_cuttable) ? CALL(most_quick, int, (void *), basic) : 0;
}
static void hk_stats(void *self, void *stats, BsMethod *method) {
    o_stats(self, stats, method);
    if (!stats || !orb_on(&menu) || !BS_FIELD(bool, stats, f_valid) || BS_FIELD(int, stats, f_best) <= 0) return;
    const struct key k = { BS_FIELD(void *, stats, f_stats_mode), BS_FIELD(int, stats, f_stats_difficulty), BS_FIELD(void *, stats, f_stats_id) };
    const int most = most_of(&k), score = BS_FIELD(int, stats, f_best);
    if (most <= 0) return;
    char line[64];
    snprintf(line, sizeof(line), " <size=70%%>%.2f%%", (double)(100.0f * (float)score / (float)most)), add_to(BS_FIELD(void *, self, f_menu_rank), line);
}

static bool start(void) {
    bool ok = bs_runtime_ready() && ui_ready() && ORB_HAS(option_write);
#define X(id, cls, name) ok = ok && (f_##id = bs_field(cls, name)) >= 0;
    FIELDS(X)
#undef X
#define X(id, cls, name, argc) ok = ok && (m_##id = bs_method(cls, name, argc));
    METHODS(X)
#undef X
    if (!ok || !bs_hook("LevelCompletionResultsHelper", "ProcessScore", 6, (void *)hk_process, (void **)&o_process) || !bs_hook(PAGE, "DidActivate", 3, (void *)hk_page, (void **)&o_page)
        || !bs_hook("LevelStatsView", "ShowStats", 1, (void *)hk_stats, (void **)&o_stats) || !bs_hook("StandardLevelDetailView", "RefreshContent", 0, (void *)hk_view, (void **)&o_view)) return false;
    load();
    return true;
}
ORB_MOD("Score Percentage", start, &results, &difference, &menu)
