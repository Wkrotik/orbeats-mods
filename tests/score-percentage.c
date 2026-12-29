// The texts after a song and in the menu, and what is kept of your best.
#define MOD_ID "score-percentage"
#define MOD_VERSION "test"
#include "game.h"
#include "../mods/score-percentage/mod.c"
static struct { void *label; char text[200]; } texts[20];
static const char *text_of(void *label) { for (int i = 0; i < 20; i++) if (texts[i].label == label) return texts[i].text; return ""; }
static void set_text(void *label, void *text) { int i = 0; while (texts[i].label && texts[i].label != label) i++; texts[i].label = label, snprintf(texts[i].text, 200, "%s", game_text(text)); }
static void *read_text(void *label) { return game_string(text_of(label)); }
static int most_points = 100000, quick;
static int most_of_map(void *map) { return assert(map), most_points; }
static int most_of_basic(void *basic) { return assert(basic), quick++, 200000; }
static void *basic;
static void *basic_of(void *level, void *mode, int difficulty) { return assert(level && mode && difficulty == 4), basic; }
static struct vec2 place_of(void *tr) { (void)tr; return (struct vec2){ 3, 10 }; }
static void *parent_of(void *tr) { return assert(tr), game_class("parent"); }
static void *page, *result, *stats, *rank_text, *cuts_text;
static struct key key;
static void play(int best, int score, int mistakes, int ended) {
    ORB_FIELD(int, stats, f_best) = best, ORB_FIELD(bool, stats, f_valid) = best > 0;
    ORB_FIELD(int, result, f_score) = score, ORB_FIELD(int, result, f_missed) = mistakes, ORB_FIELD(int, result, f_ended) = ended;
    set_text(rank_text, game_string("S")), set_text(cuts_text, game_string("90<size=50%>/100"));
    GAME("LevelCompletionResultsHelper", "ProcessScore", (struct key *, void *, void *, void *, void *, void *, void *), &key, page, stats, result, page, page, NULL);
    GAME(PAGE, "DidActivate", (void *, bool, bool, bool, void *), page, true, true, true, NULL);
}
static const char *menu_text(void *view) { set_text(ORB_FIELD(void *, view, f_menu_rank), game_string("S")), GAME("LevelStatsView", "ShowStats", (void *, void *, void *), view, stats, NULL); return text_of(ORB_FIELD(void *, view, f_menu_rank)); }
int main(void) {
    orb = &game_api, game_menus();
    DEF("ScoreModel", "ComputeMaxMultipliedScoreForBeatmap", 1, most_of_map), DEF("ScoreModel", "ComputeQuickInaccurateMaxMultipliedScoreForBeatmap", 1, most_of_basic), DEF("BeatmapLevel", "GetDifficultyBeatmapData", 2, basic_of);
    DEF("TMPro.TMP_Text", "get_text", 0, read_text), DEF("TMPro.TMP_Text", "set_text", 1, set_text), DEF("UnityEngine.RectTransform", "get_anchoredPosition", 0, place_of), DEF("UnityEngine.Transform", "get_parent", 0, parent_of);
    snprintf(game_option[0], sizeof(game_option[0]), FILE_NAME), snprintf(game_option[1], sizeof(game_option[1]), "nonsense\n12 5\n00000000000000ff 1000 900 3\n");
    assert(start() && g_count == 1 && g_best[0].mistakes == 3);
    page = game_new(PAGE), result = game_new(RESULT), stats = game_new(STATS);
    ORB_FIELD(void *, page, f_score_text) = game_new("text"), rank_text = ORB_FIELD(void *, page, f_rank_text) = game_new("text"), cuts_text = ORB_FIELD(void *, page, f_cuts_text) = game_new("text");
    void *record = ORB_FIELD(void *, page, f_record) = game_new("record"), *mode = game_new("BeatmapCharacteristicSO");
    ORB_FIELD(void *, page, f_result) = result, ORB_FIELD(void *, page, f_map) = page, ORB_FIELD(void *, mode, f_mode_name) = game_string("Standard");
    key = (struct key){ mode, 4, game_string("custom_level_1") }, memcpy(&ORB_FIELD(char, page, f_key), &key, sizeof(key));
    ORB_FIELD(void *, stats, f_stats_id) = key.level, ORB_FIELD(int, stats, f_stats_difficulty) = 4, ORB_FIELD(void *, stats, f_stats_mode) = mode;

    play(0, 80000, 5, 1), assert(!strcmp(text_of(rank_text), "80.00<size=45%>%") && !g_below.page && g_count == 2);  // The first time: nothing to compare with.
    MENU(record).on = true, play(80000, 92345, 2, 1);
    assert(!strcmp(text_of(g_below.score), "<size=40%><color=#4CC94C>+12 345") && !strcmp(text_of(g_below.rank), "<size=40%><color=#4CC94C>+12.35%") && !MENU(record).on);
    assert(!strcmp(text_of(cuts_text), "90<size=50%>/100 <size=50%><color=#4CC94C>-3") && MENU(g_below.rank_go).y == 4.5f && g_count == 2);
    play(92345, 91345, 4, 1), assert(!strcmp(text_of(g_below.score), "<size=40%><color=#E0524C>-1 000") && strstr(text_of(cuts_text), "+2") && find(song_of(&key))->score == 92345);  // Worse ones are not kept.
    play(92345, 50000, 9, 2), assert(!strcmp(text_of(rank_text), "S") && !MENU(g_below.rank_go).on);  // Failed.
    ORB_FIELD(bool, page, f_practice) = true, play(92345, 99000, 0, 1), assert(!MENU(g_below.rank_go).on && find(song_of(&key))->score == 92345), ORB_FIELD(bool, page, f_practice) = false;
    difference.now = results.now = 0, play(92345, 91345, 4, 1), assert(!strcmp(text_of(rank_text), "S") && !MENU(g_below.rank_go).on);

    void *view = game_new("LevelStatsView"), *song = game_new("StandardLevelDetailView"), *level = ORB_FIELD(void *, song, f_level) = game_new("BeatmapLevel");
    ORB_FIELD(void *, view, f_menu_rank) = game_new("text"), ORB_FIELD(int, stats, f_best) = 92345;
    assert(!strcmp(menu_text(view), "S <size=70%>92.35%") && !quick);  // Known from playing it.
    ORB_FIELD(void *, stats, f_stats_id) = game_string("another"), assert(!strcmp(menu_text(view), "S"));
    GAME("StandardLevelDetailView", "RefreshContent", (void *, void *), song, NULL), ORB_FIELD(void *, level, f_level_id) = game_string("another");
    basic = game_new("BeatmapBasicData"), ORB_FIELD(int, basic, f_notes) = 10, ORB_FIELD(int, basic, f_cuttable) = 14, assert(!strcmp(menu_text(view), "S"));  // Chains.
    ORB_FIELD(int, basic, f_cuttable) = 10, assert(!strcmp(menu_text(view), "S <size=70%>46.17%"));
    menu.now = 0, assert(!strcmp(menu_text(view), "S"));

    for (int i = 0; i < 700; i++) keep((struct best){ (uint64_t)i + 1000, 9999999, 9999999, 99999 });
    assert(g_count == MOST && !find(255) && strlen(game_option[1]) + 1 < sizeof(g_text));
    g_count = 0, load(), assert(g_count == MOST && find(1699));
    puts("results, differences, menu and file: all good");
}
