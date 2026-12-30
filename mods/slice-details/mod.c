// SliceDetails: where your cuts are off. For each place of the grid, the average score; for each direction there, the average angle and distance to the middle.
// After SliceDetails by ckosmic (MIT, LICENSE.upstream), 9944696e6ed291a36ba431c00f6e72365a8f2c78: SliceRecorder.cs, Data/Tile.cs and UI/. Arcs and chains have other limits, so
// here they do not count for the scores, and what a hint shows on the PC is written below each note. SPDX-License-Identifier: GPL-3.0-only
#include <math.h>
#include "orbeats_screen.h"

ORB_SWITCH(in_pause, "In the pause menu", true)
ORB_SWITCH(in_results, "After a song", true)
ORB_SWITCH(counts, "Number of notes", true)

#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wc23-extensions"
static const uint8_t note_png[] = {
#embed "note.png"
}, arrow_png[] = {
#embed "arrow.png"
}, dot_png[] = {
#embed "dot.png"
};
#pragma clang diagnostic pop

#define FIELDS(X) \
    X(data, "GameplayCoreInstaller", "_sceneSetupData") X(colors, "GameplayCoreSceneSetupData", "colorScheme") X(left, "ColorScheme", "_saberAColor") X(right, "ColorScheme", "_saberBColor") \
    X(cut, "CutScoreBuffer", "_noteCutInfo") X(before, "CutScoreBuffer", "_beforeCutScore") X(centre, "CutScoreBuffer", "_centerDistanceCutScore") X(after, "CutScoreBuffer", "_afterCutScore") \
    X(note, "NoteCutInfo", "noteData") X(point, "NoteCutInfo", "cutPoint") X(normal, "NoteCutInfo", "cutNormal") X(distance, "NoteCutInfo", "cutDistanceToCenter") X(middle, "NoteCutInfo", "notePosition") \
    X(color, "NoteData", "<colorType>k__BackingField") X(way, "NoteData", "<cutDirection>k__BackingField") X(line, "NoteData", "<lineIndex>k__BackingField") X(layer, "NoteData", "<noteLineLayer>k__BackingField") \
    X(pause_bar, "PauseMenuManager", "_levelBar") X(pause_text, "PauseMenuManager", "_backButtonText") X(results_text, "ResultsViewController", "_scoreText")
#define METHODS(X) X(most, "CutScoreBuffer", "get_maxPossibleCutScore", 0) X(turn, "UnityEngine.Transform", "set_localEulerAngles", 1)
#define X(id, cls, name) static int f_##id;
FIELDS(X)
#undef X
#define X(id, cls, name, argc) static BsMethod *m_##id;
METHODS(X)
#undef X

// ---- What was cut
enum { PLACES = 12, WAYS = 9, KINDS = 2 * WAYS, HEADER = 0x10 };  // Fields of a struct are counted as if it were an object.
struct cuts { int cuts, scores; float x, y, offset, score; };  // Sums. x and y: of the angles.
static struct cuts g_cuts[PLACES][KINDS];
static struct rgba g_color[2] = { { 0.78f, 0.08f, 0.08f, 1 }, { 0.16f, 0.56f, 0.82f, 1 } };
static float dot(struct vec3 a, struct vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static void add(const char *cut, int score, int most) {
#define CUT(type, field) (*(const type *)(cut + (field) - HEADER))
    static const uint8_t place[WAYS] = { 1, 7, 3, 5, 0, 2, 6, 8, 4 };  // Of NoteCutDirection, in the 3 x 3 notes of the page.
    void *note = (void *)CUT(uintptr_t, f_note);
    if (!note || most < 85) return;  // The links of a chain.
    const int color = BS_FIELD(int, note, f_color), way = BS_FIELD(int, note, f_way), line = BS_FIELD(int, note, f_line), layer = BS_FIELD(int, note, f_layer);
    if ((color != 0 && color != 1) || way < 0 || way >= WAYS || line < 0 || line > 3 || layer < 0 || layer > 2) return;
    const struct vec3 normal = CUT(struct vec3, f_normal), point = CUT(struct vec3, f_point), middle = CUT(struct vec3, f_middle);
    const float angle = atan2f(normal.x, -normal.y) + (float)M_PI, distance = CUT(float, f_distance);
    struct cuts *c = &g_cuts[layer * 4 + line][color * WAYS + place[way]];
    c->cuts++, c->x += cosf(angle), c->y += sinf(angle);
    c->offset += dot(normal, (struct vec3){ point.x - middle.x, point.y - middle.y, point.z - middle.z }) > 0 ? -distance : distance;
    if (most == 115) c->scores++, c->score += (float)score;
}
static void (*o_install)(void *, BsMethod *), (*o_scored)(void *, void *, BsMethod *);
static void hk_install(void *self, BsMethod *method) {  // A new song.
    o_install(self, method);
    memset(g_cuts, 0, sizeof(g_cuts));
    void *data = BS_FIELD(void *, self, f_data), *colors = data ? BS_FIELD(void *, data, f_colors) : NULL;
    if (colors) g_color[0] = BS_FIELD(struct rgba, colors, f_left), g_color[1] = BS_FIELD(struct rgba, colors, f_right);
}
static void hk_scored(void *self, void *swing, BsMethod *method) {
    char cut[0xa0];  // Before the original, which may give the object back for the next note.
    memcpy(cut, &BS_FIELD(char, self, f_cut), sizeof(cut));
    o_scored(self, swing, method);
    add(cut, BS_FIELD(int, self, f_before) + BS_FIELD(int, self, f_centre) + BS_FIELD(int, self, f_after), BS_CODE(m_most, int, void *)(self, m_most));
}

// ---- The page: 4 x 3 places, and behind each of them its notes.
struct view { void *go, *note, *arrow, *line, *text; };
static struct {
    struct screen screen;
    void *owner, *go, *tr, *text, *grid, *notes, *reset, *back;
    struct { void *button, *label; } place[PLACES];
    struct view view[KINDS];
    int open;  // The place whose notes are shown, or -1.
} g_page;
static struct picture g_note, g_arrow, g_dot;
#define box screen_box
#define words(parent, x, y, size) screen_words(g_page.text, parent, x, y, size)
#define key(parent, name, x, y, w, h, label, size) screen_key(g_page.text, parent, name, x, y, w, h, label, size)
static void say(void *tmp, const char *what) { CALL(text, void, (void *, void *), tmp, il2cpp_string_new(what)); }
static void show_places(void) {
    for (int p = 0; p < PLACES; p++) {
        int notes = 0, scores = 0;
        float score = 0;
        for (int k = 0; k < KINDS; k++) notes += g_cuts[p][k].cuts, scores += g_cuts[p][k].scores, score += g_cuts[p][k].score;
        char text[64] = "";
        if (scores) snprintf(text, sizeof(text), counts.now ? "%.2f\n<size=60%%>%d" : "%.2f", (double)(score / (float)scores), notes);
        else if (notes) snprintf(text, sizeof(text), counts.now ? "-\n<size=60%%>%d" : "-", notes);
        say(g_page.place[p].label, text);
    }
}
#define NOTE 8.0f  // One note on the page, which is 0.5 m in the game.
static void make_notes(void) {
    static const float turned[WAYS] = { 225, 180, 135, 270, 0, 90, 315, 0, 45 };
    void *root = CALL(go_tr, void *, (void *), g_page.notes);
    for (int k = 0; k < KINDS; k++) {
        struct view *v = &g_page.view[k];
        const int way = k % WAYS;
        const float x = (k < WAYS ? -29.0f : 5.0f) + 12.0f * (float)(way % 3), y = 15 - 13.0f * (float)(way / 3);
        v->note = box(root, "Note", picture_of(&g_note, note_png, sizeof(note_png)), (struct rgba){ 1, 1, 1, 1 }, x, y, NOTE, NOTE, &v->go);
        void *note = CALL(go_tr, void *, (void *), v->go), *go;
        v->arrow = box(note, "Direction", way == 4 ? picture_of(&g_dot, dot_png, sizeof(dot_png)) : picture_of(&g_arrow, arrow_png, sizeof(arrow_png)), (struct rgba){ 1, 1, 1, 1 }, 0, 0, NOTE, NOTE, &go);
        CALL(turn, void, (void *, struct vec3), CALL(go_tr, void *, (void *), go), (struct vec3){ 0, 0, turned[way] });
        box(note, "Cut", white_picture(), (struct rgba){ 0, 1, 0, 1 }, 0, 0, 0.6f, NOTE * 1.15f, &v->line);
        v->text = words(root, x, y - NOTE / 2 - 1.8f, 2.4f);
    }
}
static void show_notes(int p) {
    if (!g_page.view[0].go) make_notes();
    for (int k = 0; k < KINDS; k++) {
        const struct view *v = &g_page.view[k];
        const struct cuts *c = &g_cuts[p][k];
        CALL(tint, void, (void *, struct rgba), v->note, c->cuts ? g_color[k / WAYS] : (struct rgba){ 0.3f, 0.3f, 0.3f, 0.6f });
        activate(v->line, c->cuts);
        if (!c->cuts) { say(v->text, ""); continue; }
        // The line of the average cut: turned by its angle, and as far from the middle as you cut.
        const float angle = atan2f(c->y, c->x) - (float)M_PI / 2, off = c->offset / (float)c->cuts * NOTE / 0.5f;
        void *line = CALL(go_tr, void *, (void *), v->line);
        CALL(position, void, (void *, struct vec2), line, (struct vec2){ off * cosf(angle), off * sinf(angle) });
        CALL(turn, void, (void *, struct vec3), line, (struct vec3){ 0, 0, angle * 180 / (float)M_PI });
        char text[48], number[16] = "-";
        if (c->scores) snprintf(number, sizeof(number), "%.1f", (double)(c->score / (float)c->scores));
        snprintf(text, sizeof(text), counts.now ? "%s <color=#999999>x%d" : "%s", number, c->cuts), say(v->text, text);
    }
}
static void open_place(int p) {  // -1: all places.
    g_page.open = p;
    if (p < 0) show_places(); else show_notes(p);
    activate(g_page.grid, p < 0), activate(g_page.notes, p >= 0);
}
// On a screen of its own, as in the original. On the game's screens only what is near the middle can be pressed (seen on a PS4 on 2026-12-30).
static void show(void *owner, void *text, struct vec3 at, struct vec3 turn, bool paused) {
    if (!bs_alive(owner) || !bs_alive(text)) return;
    if (g_page.owner != owner || !bs_alive(g_page.go) || !bs_alive(g_page.screen.go)) {
        void *label;
        remove_screen(&g_page.screen), memset(&g_page, 0, sizeof(g_page)), g_page.owner = owner, g_page.text = text;
        g_page.screen = new_screen("SliceDetailsScreen", at, turn, 0.02f, 72, 52);
        if (!screen_pointer(&g_page.screen)) bs_log("NOT FOUND what the pointers need, the places can't be opened");
        box(g_page.screen.tr, "SliceDetails", white_picture(), (struct rgba){ 0, 0, 0, 0.55f }, 0, 0, 72, 52, &g_page.go);
        g_page.tr = CALL(go_tr, void *, (void *), g_page.go);
        box(g_page.tr, "Places", NULL, (struct rgba){ 0 }, 0, 0, 1, 1, &g_page.grid), box(g_page.tr, "Notes", NULL, (struct rgba){ 0 }, 0, 0, 1, 1, &g_page.notes);
        void *grid = CALL(go_tr, void *, (void *), g_page.grid);
        for (int p = 0; p < PLACES; p++) g_page.place[p].button = key(grid, "Place", -25.5f + 17.0f * (float)(p % 4), -11 + 15.0f * (float)(p / 4), 16, 14, &g_page.place[p].label, 4.5f);
        if (paused) g_page.reset = key(grid, "Reset", 0, -22, 20, 5, &label, 3), say(label, "Reset");
        g_page.back = key(CALL(go_tr, void *, (void *), g_page.notes), "Back", 0, -22, 20, 5, &label, 3), say(label, "Back");
    }
    CALL(tr_at, void, (void *, struct vec3), g_page.screen.tr, at), CALL(tr_turn, void, (void *, struct vec3), g_page.screen.tr, turn);
    BS_KEEP(g_page), activate(g_page.screen.go, true), open_place(-1);
}
static void hide(void) { activate(g_page.screen.go, false); }
static void (*o_pause)(void *, BsMethod *), (*o_results)(void *, bool, bool, bool, BsMethod *), (*o_click)(void *, void *, BsMethod *);
static void hk_pause(void *self, BsMethod *method) {
    o_pause(self, method);
    void *bar = BS_FIELD(void *, self, f_pause_bar);
    if (!orb_on(&in_pause) || !bs_alive(bar)) return;
    const struct vec3 none = { 0, 0, 0 };
    show(self, BS_FIELD(void *, self, f_pause_text), none, none, true);
    screen_beside(&g_page.screen, CALL(comp_tr, void *, (void *), bar), -1.9f, -0.2f);  // Wherever a map has moved the menu.
}
static void hk_results(void *self, bool first, bool added, bool enabling, BsMethod *method) {
    o_results(self, first, added, enabling, method);
    if (orb_on(&in_results)) show(self, BS_FIELD(void *, self, f_results_text), (struct vec3){ -3.25f, 3.25f, 1.75f }, (struct vec3){ 340, 292, 0 }, false);
}
static void (*o_leave)(void *, bool, bool, BsMethod *), (*o_resume)(void *, BsMethod *);
static void hk_leave(void *self, bool removed, bool disabling, BsMethod *method) { hide(), o_leave(self, removed, disabling, method); }
static void hk_resume(void *self, BsMethod *method) { hide(), o_resume(self, method); }
static void hk_click(void *self, void *event, BsMethod *method) {
    o_click(self, event, method);
    if (!self || !bs_alive(g_page.go)) return;
    if (self == g_page.back) open_place(-1);
    else if (self == g_page.reset) memset(g_cuts, 0, sizeof(g_cuts)), open_place(-1);
    else for (int p = 0; p < PLACES; p++) if (self == g_page.place[p].button) { open_place(p); return; }
}

static bool start(void) {
    bool ok = bs_runtime_ready() && ui_ready() && screen_ready();
#define X(id, cls, name) ok = ok && (f_##id = bs_field(cls, name)) >= 0;
    FIELDS(X)
#undef X
#define X(id, cls, name, argc) ok = ok && (m_##id = bs_method(cls, name, argc));
    METHODS(X)
#undef X
    return ok && bs_hook("GameplayCoreInstaller", "InstallBindings", 0, (void *)hk_install, (void **)&o_install) && bs_hook("CutScoreBuffer", "HandleSaberSwingRatingCounterDidFinish", 1, (void *)hk_scored, (void **)&o_scored)
        && bs_hook("PauseMenuManager", "ShowMenu", 0, (void *)hk_pause, (void **)&o_pause) && bs_hook("ResultsViewController", "DidActivate", 3, (void *)hk_results, (void **)&o_results)
        && bs_hook("ResultsViewController", "DidDeactivate", 2, (void *)hk_leave, (void **)&o_leave) && bs_hook("PauseMenuManager", "StartResumeAnimation", 0, (void *)hk_resume, (void **)&o_resume)
        && bs_hook("UnityEngine.UI.Button", "OnPointerClick", 1, (void *)hk_click, (void **)&o_click);
}
ORB_MOD("SliceDetails", start, &in_pause, &in_results, &counts)
