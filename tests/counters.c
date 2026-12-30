// What the display says during a song.
#include <assert.h>
#include <stddef.h>
#define MOD_ID "counters"
#define MOD_VERSION "test"
#include "game.h"
#include "../mods/counters/mod.c"

static char shown[200];
static int texts;
static void *string(const char *s) { snprintf(shown, sizeof(shown), "%s", s); return shown; }
static void set_text(void *t, void *s, const void *m) { (void)t, (void)m; assert(s == shown); texts++; }
static int most_ = 115;
static int most(void *s, const void *m) { (void)s, (void)m; return most_; }
static void *code[] = { (void *)set_text, (void *)most };
static float length(void *c, const void *m) { (void)c, (void)m; return 100; }
static void *length_code = (void *)length;
static void nothing(void *s, const void *m) { (void)s, (void)m; }
static void missed(void *s, void *n, const void *m) { (void)s, (void)n, (void)m; }
static void cut(void *s, void *n, const char *i, const void *m) { (void)s, (void)n, (void)i, (void)m; }
int main(void) {
    struct { int color; } red = { 0 }, bomb = { -1 };
    struct { void *data; } note = { &red }, mine = { &bomb };
    struct { char ok[4]; int hand; float speed; } info = { { 1, 1, 1, 0 }, 0, 10 };
    struct { float score; } counter = { 0.98768f };
    struct { void *head[2], *alive; } text = { .alive = &text };
    struct { void *text, *counter; } panel = { &text, &counter };
    struct { int before, centre, after; int info_[2]; } buffer = { 70, 15, 30, { 0x01010101, 0 } };
    orb = &game_api, assert(bs_runtime_ready());
    new_string = string, m_text = &code[0], m_most = &code[1], o_refresh = o_combo = nothing, o_missed = missed, o_cut = cut, o_scored = missed;
    f_text = 0, f_counter = 8, f_score = f_note = f_color = 0;
    f_speed = HEADER, f_direction = HEADER + 1, f_saber = HEADER + 2, f_soon = HEADER + 3, f_hand = HEADER + 4, f_fast = HEADER + 8, f_before = 0, f_centre = 4, f_after = 8, f_info = 12;
    hk_missed(NULL, &note, NULL);
    assert(!texts);  // There is no display yet.
    hk_combo(NULL, NULL), hk_refresh(&panel, NULL);
    assert(!strcmp(shown, "98.77%\n0 misses") && game_kept(&panel));
    hk_missed(NULL, &note, NULL), hk_missed(NULL, &mine, NULL), hk_cut(NULL, &note, (char *)&info, NULL);
    assert(!strcmp(shown, "98.77%\n1 miss"));
    info.ok[1] = 0, hk_cut(NULL, &note, (char *)&info, NULL), hk_cut(NULL, &mine, (char *)&info, NULL), info.ok[1] = info.ok[3] = 1, hk_cut(NULL, &note, (char *)&info, NULL);
    hk_scored(&buffer, NULL, NULL), buffer.after = 10, hk_scored(&buffer, NULL, NULL), most_ = 85, hk_scored(&buffer, NULL, NULL), hk_refresh(&panel, NULL);
    assert(!strcmp(shown, "98.77%\n3 misses\n105.0 | -"));
    buffer.info_[1] = 1, most_ = 115, hk_scored(&buffer, NULL, NULL), misses.now = exact.now = 0, hk_refresh(&panel, NULL);
    assert(!strcmp(shown, "98.8%\n105.0 | 95.0"));
    cuts.now = 0, notes.now = 2, hk_refresh(&panel, NULL);
    assert(!strcmp(shown, "98.8%\n1 / 5 - 20.0%"));
    hk_combo(NULL, NULL), hk_refresh(&panel, NULL);
    assert(!strcmp(shown, "98.8%\n0 / 0"));
    notes.now = 0, texts = 0, hk_refresh(&panel, NULL), text.alive = NULL, cuts.now = 1, hk_refresh(&panel, NULL);
    assert(!texts);
    // Every line at once, for a song of 100 notes and 100 seconds.
    text.alive = &text, notes.now = 1, exact.now = misses.now = left.now = fast.now = 1, cuts.now = rest.now = 2, big.option.now = 4, most_ = 115;
    hk_combo(NULL, NULL), hk_refresh(&panel, NULL), g_all = 100;
    info.ok[0] = info.ok[1] = info.ok[2] = 1, info.ok[3] = 0, buffer.info_[1] = 0;
    hk_scored(&buffer, NULL, NULL), hk_cut(NULL, &note, (char *)&info, NULL), hk_cut(NULL, &mine, (char *)&info, NULL);
    struct { void *head[2], *alive; float now; } clock = { .alive = &clock, .now = 25 };
    f_time = offsetof(__typeof__(clock), now), m_length = &length_code, o_time = nothing, hk_time(&clock, NULL);
    assert(!strcmp(shown, "98.77%<size=80%>\n1 / 2\n0 misses\n95.0 | -\nL 70+15+10\n36 | 0 km/h\n99 left\n75% to go"));
    texts = 0, hk_time(&clock, NULL), assert(!texts), rest.now = 1, hk_time(&clock, NULL), assert(!strcmp(strrchr(shown, '\n'), "\n75% to go"));  // Nothing new to say: 75 either way.
    clock.now = 26, hk_time(&clock, NULL), assert(!strcmp(strrchr(shown, '\n'), "\n-1:14"));
    puts("all good");
}
