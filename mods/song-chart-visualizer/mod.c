// SongChartVisualizer: a chart of how many notes per second a song has, and where you are.
// After SongChartVisualizer by Shoko84 (GPL-3.0, LICENSE.upstream), 7fcf0306edf50a6e7aa086fc3099c9df33a1a9c2: ChartViewController.cs and Core/WindowGraph.cs, which is by Code Monkey.
// There, the chart is some hundred objects; here, it is one picture. SPDX-License-Identifier: GPL-3.0-only
#include <math.h>
#include <stdlib.h>
#include "orbeats_screen.h"
#include "orbeats_player.h"

ORB_SWITCH(warning, "Say when the hardest part comes", true)
ORB_SWITCH(background, "Dark background", false)
ORB_CHOICE(place, "Place", 0, "Below the notes", "Above the notes")
ORB_NUMBER(darkness, "How dark the background is", 50, 10, 100, 10, 0, "%")
ORB_COLOR(ink_color, "Color of the chart", 0xFFFFFF)
ORB_COLOR(dot_color, "Color of the point", 0x00FF00)
ORB_NUMBER(solid, "Opacity of the chart", 60, 10, 100, 5, 0, "%")
ORB_NUMBER(big, "Size", 100, 30, 200, 10, 0, "%")
ORB_NUMBER(side, "Move to the right", 0, -40, 40, 1, 1, " m")
ORB_NUMBER(up, "Move up", 0, -20, 40, 1, 1, " m")
ORB_NUMBER(away, "Move away", 0, -30, 80, 1, 1, " m")
ORB_NUMBER(lean, "Tilt", 0, -90, 90, 5, 0, "°")
ORB_MORE(&solid.option, &big.option, &side.option, &up.option, &away.option, &lean.option)

#define SETUP "GameplayCoreSceneSetupData"
#define CLOCK "AudioTimeSyncController"
#define FIELDS(X) \
    X(data, "GameplayCoreInstaller", "_sceneSetupData") X(map, SETUP, "<transformedBeatmapData>k__BackingField") X(key, SETUP, "beatmapKey") X(turns, "BeatmapCharacteristicSO", "_requires360Movement") \
    X(time, "BeatmapDataItem", "<time>k__BackingField") X(kind, "NoteData", "<gameplayType>k__BackingField") X(song_time, CLOCK, "_songTime") X(score, "ScoreUIController", "_scoreText")
#define METHODS(X) X(items, "BeatmapData", "get_allBeatmapDataItems", 0) X(length, CLOCK, "get_songLength", 0)
#define X(id, cls, name) static int f_##id;
FIELDS(X)
#undef X
#define X(id, cls, name, argc) static BsMethod *m_##id;
METHODS(X)
#undef X
static BsClass *k_map, *k_note;

// ---- Notes per second, in parts of 25 notes: GetNpsSections()
enum { PART = 25, MOST_NOTES = 40000, MOST_PARTS = MOST_NOTES / PART + 3 };
struct part { float nps, from, to; };
static float g_note[MOST_NOTES];
static struct part g_part[MOST_PARTS];
static int g_notes, g_parts, g_hardest;
static int by_time(const void *a, const void *b) { const float x = *(const float *)a, y = *(const float *)b; return (x > y) - (x < y); }
static void find_parts(float length) {
    g_parts = g_hardest = 0;
    if (!g_notes || !(length > 0)) return;
    qsort(g_note, (size_t)g_notes, sizeof(*g_note), by_time);
    float from = g_note[0];
    int count = 0;
    g_part[g_parts++] = (struct part){ 0, 0, from };
    for (int i = 0; i < g_notes; i++) {
        count++;
        if (!i || (i % PART && i + 1 != g_notes)) continue;
        const float nps = count >= PART ? (float)count / (g_note[i] - from) : g_notes < PART ? (float)count / (g_note[i] - g_note[0]) : PART / (g_note[i] - g_note[i - PART]);
        if (isfinite(nps)) g_part[g_parts++] = (struct part){ nps, from, g_note[i] };
        count = 0, from = g_note[i];
    }
    g_part[g_parts++] = (struct part){ 0, from, length };
    for (int i = 1; i < g_parts; i++) if (g_part[i].nps > g_part[g_hardest].nps) g_hardest = i;
}

// A LinkedList is a ring: its head comes after its last node.
struct node { void *cls, *lock, *list; struct node *next, *prev; void *item; };
struct list { void *cls, *lock; struct node *head; int count; };
static void find_notes(void *map) {
    g_notes = 0;
    const struct list *all = map && BS_FIELD(BsClass *, map, 0) == k_map ? CALL(items, const struct list *, (void *), map) : NULL;
    const struct node *at = all ? all->head : NULL;
    for (int i = 0; at && at->list == all && i < all->count && g_notes < MOST_NOTES; i++, at = at->next)
        if (at->item && BS_FIELD(BsClass *, at->item, 0) == k_note && BS_FIELD(int, at->item, f_kind) != 1) g_note[g_notes++] = BS_FIELD(float, at->item, f_time);  // 1: a bomb
}

// ---- The picture
enum { WIDE = 420, HIGH = 260 };
static uint32_t g_pixels[WIDE * HIGH];
static float g_low, g_high;
static struct vec2 dot_of(int i) { return (struct vec2){ WIDE * (float)(i + 1) / (float)(g_parts + 1), HIGH * (g_part[i].nps - g_low) / (g_high - g_low) }; }
static void ink(int x, int y, float alpha) {
    if (x < 0 || y < 0 || x >= WIDE || y >= HIGH || !(alpha > 0)) return;
    const uint32_t a = (uint32_t)(255 * (alpha > 1 ? 1 : alpha)), old = g_pixels[y * WIDE + x] >> 24;
    if (a > old) g_pixels[y * WIDE + x] = 0x00FFFFFFu | a << 24;
}
static void line(struct vec2 a, struct vec2 b) {
    const float dx = b.x - a.x, dy = b.y - a.y, length = dx * dx + dy * dy;
    for (int y = (int)fminf(a.y, b.y) - 3; y <= (int)fmaxf(a.y, b.y) + 3; y++) for (int x = (int)a.x - 3; x <= (int)b.x + 3; x++) {
        float t = length > 0 ? (((float)x - a.x) * dx + ((float)y - a.y) * dy) / length : 0;
        t = t < 0 ? 0 : t > 1 ? 1 : t;
        ink(x, y, 2.6f - hypotf((float)x - a.x - t * dx, (float)y - a.y - t * dy));
    }
}
enum { MARKS = 4 };
static void draw(void) {
    g_low = 0, g_high = 0;
    for (int i = 0; i < g_parts; i++) g_high = fmaxf(g_high, g_part[i].nps);  // It begins and ends with 0.
    const float room = 0.2f * (g_high > 0 ? g_high : 5);
    g_low = -room, g_high += room;
    memset(g_pixels, 0, sizeof(g_pixels));
    for (int i = 0; i <= MARKS; i++) for (int x = 0; x < WIDE; x++) ink(x, (int)(HIGH * ((g_high - room) * (float)i / MARKS - g_low) / (g_high - g_low)), 0.12f);
    for (int i = 1; i < g_parts; i++) line(dot_of(i - 1), dot_of(i));
}

// ---- In the song
#define UNIT 0.25f  // Of a pixel, on the screen.
static struct screen g_screen, g_sign;
static struct picture g_picture;
static void *g_text, *g_cursor, *g_sign_text;
static int g_now, g_waited;
static bool g_ready, g_built, g_turns;
static float g_said;
static struct vec2 g_at;
static void put_cursor(struct vec2 at) { g_at = at, CALL(position, void, (void *, struct vec2), g_cursor, (struct vec2){ (at.x - WIDE / 2) * UNIT, (at.y - HIGH / 2) * UNIT }); }
static void build(void *clock) {
    g_built = true;
    find_parts(CALL(length, float, (void *), clock));
    if (g_parts < 2) { bs_log("no notes"); return; }
    draw(), forget_picture(&g_picture);
    void *material = flat_material(), *go;
    if (!picture_from_pixels(&g_picture, g_pixels, WIDE, HIGH)) return;
    const bool above = place.now || g_turns;
    struct vec3 at = above ? (struct vec3){ 0, 3.5f, 3 } : (struct vec3){ 0, -0.4f, 2.25f };
    at.x += orb_number(&side), at.y += orb_number(&up), at.z += orb_number(&away);
    g_screen = new_screen("SongChartVisualizer", at, (struct vec3){ (above ? -30 : 35) + orb_number(&lean), 0, 0 }, 0.02f * orb_number(&big) / 100, WIDE * UNIT, HIGH * UNIT);
    if (orb_on(&background)) {
        void *dark = new_image(g_screen.tr, material, "Background", &go);
        CALL(sprite, void, (void *, void *), dark, white_picture()), CALL(tint, void, (void *, struct rgba), dark, (struct rgba){ 0, 0, 0, orb_number(&darkness) / 100 });
        put(CALL(go_tr, void *, (void *), go), 0, 0, WIDE * UNIT + 10, HIGH * UNIT);
    }
    void *chart = new_image(g_screen.tr, material, "Chart", &go);
    CALL(sprite, void, (void *, void *), chart, g_picture.sprite), CALL(tint, void, (void *, struct rgba), chart, (struct rgba){ orb_part(&ink_color, 0), orb_part(&ink_color, 1), orb_part(&ink_color, 2), orb_number(&solid) / 100 });
    put(CALL(go_tr, void *, (void *), go), 0, 0, WIDE * UNIT, HIGH * UNIT);
    // On a canvas of its own: moving it would otherwise make the game lay out everything again.
    void *dot = new_image(g_screen.tr, material, "You", &go);
    CALL(go_add, void *, (void *, void *), go, type_object(k_canvas));
    CALL(sprite, void, (void *, void *), dot, white_picture()), CALL(tint, void, (void *, struct rgba), dot, (struct rgba){ orb_part(&dot_color, 0), orb_part(&dot_color, 1), orb_part(&dot_color, 2), 1 });
    g_cursor = CALL(go_tr, void *, (void *), go), put(g_cursor, 0, 0, 2, 2), CALL(tr_turn, void, (void *, struct vec3), g_cursor, (struct vec3){ 0, 0, 45 });
    BS_KEEP(g_screen), BS_KEEP(g_cursor);
    put_cursor(dot_of(0));
    if (!bs_alive(g_text)) return;  // Without a display there is no text to copy.
    for (int i = 0; i <= MARKS; i++) {
        const float nps = g_part[g_hardest].nps * (float)i / MARKS;
        char number[16];
        snprintf(number, sizeof(number), g_part[g_hardest].nps < MARKS ? "%.1f" : "%.0f", (double)nps), new_text(g_text, g_screen.tr, number, -WIDE * UNIT / 2 - 3, (HIGH * (nps - g_low) / (g_high - g_low) - HIGH / 2) * UNIT, 4, NULL);
    }
    if (orb_on(&warning)) {
        g_sign = new_screen("SongChartVisualizer", (struct vec3){ 0, 2.25f, 3.5f }, (struct vec3){ 0, 0, 0 }, 0.01f, 140, 50);
        g_sign_text = new_text(g_text, g_sign.tr, "", 0, 0, 16, NULL), activate(g_sign.go, false);
        BS_KEEP(g_sign), BS_KEEP(g_sign_text);
    }
}
static void follow(float now) {
    while (g_now + 2 < g_parts && now > g_part[g_now].to) g_now++;
    const struct part *p = &g_part[g_now];
    const struct vec2 a = dot_of(g_now), b = dot_of(g_now + 1);
    float t = p->to > p->from ? (now - p->from) / (p->to - p->from) : 1;
    t = t < 0 ? 0 : t > 1 ? 1 : t;
    const struct vec2 at = { a.x + t * (b.x - a.x), a.y + t * (b.y - a.y) };
    if (fabsf(at.x - g_at.x) + fabsf(at.y - g_at.y) > 0.5f) put_cursor(at);
    if (!bs_alive(g_sign.go)) return;
    const bool soon = g_now + 1 == g_hardest;
    const float left = p->to - now;
    if (soon != (g_said >= 0)) g_said = soon ? left + 1 : -1, activate(g_sign.go, soon);
    if (soon && left >= 0 && fabsf(g_said - left) >= 0.1f) {
        char text[96];
        g_said = left, snprintf(text, sizeof(text), "The hardest part comes in <color=#FFA500>%.1f</color> seconds", (double)left);
        CALL(text, void, (void *, void *), g_sign_text, il2cpp_string_new(text));
    }
}

static void (*o_install)(void *, BsMethod *), (*o_score)(void *, BsMethod *), (*o_update)(void *, BsMethod *);
static void hk_install(void *self, BsMethod *method) {  // A new song.
    o_install(self, method);
    void *data = BS_FIELD(void *, self, f_data), *mode = data ? BS_FIELD(void *, data, f_key) : NULL;
    remove_screen(&g_screen), remove_screen(&g_sign);
    player_song();
    g_ready = data, g_built = false, g_now = g_waited = 0, g_said = -1, g_text = g_cursor = NULL, g_turns = mode && BS_FIELD(bool, mode, f_turns);
    if (data) find_notes(BS_FIELD(void *, data, f_map));
}
static void hk_score(void *self, BsMethod *method) { o_score(self, method), g_text = BS_FIELD(void *, self, f_score), BS_KEEP(g_text); }
static void hk_update(void *self, BsMethod *method) {
    o_update(self, method);
    if (!g_ready) return;
    if (!g_built && (bs_alive(g_text) || ++g_waited > 60)) build(self);
    if (g_built && bs_alive(g_screen.go)) player_carry(g_screen.tr), player_carry(g_sign.tr), follow(BS_FIELD(float, self, f_song_time));
}

static bool start(void) {
    bool ok = bs_runtime_ready() && ui_ready() && screen_ready() && (k_map = bs_class("BeatmapData")) && (k_note = bs_class("NoteData"));
#define X(id, cls, name) ok = ok && (f_##id = bs_field(cls, name)) >= 0;
    FIELDS(X)
#undef X
#define X(id, cls, name, argc) ok = ok && (m_##id = bs_method(cls, name, argc));
    METHODS(X)
#undef X
    if (!player_ready()) bs_log("the chart stays behind when a map moves the player");
    return ok && bs_hook("GameplayCoreInstaller", "InstallBindings", 0, (void *)hk_install, (void **)&o_install) && bs_hook("ScoreUIController", "Start", 0, (void *)hk_score, (void **)&o_score)
        && bs_hook(CLOCK, "Update", 0, (void *)hk_update, (void **)&o_update);
}
ORB_MOD("SongChartVisualizer", start, &warning, &background, &place, &darkness.option, &ink_color, &dot_color)
