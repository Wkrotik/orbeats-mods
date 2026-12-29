// Where the "?" is, what a click on it does, and that long names of difficulties stay in their cells.
#define MOD_ID "songcore"
#define MOD_VERSION "test"
#include <math.h>
#include "game.h"
#undef ORB_UNLOADED  // SongCore has its own.
#include "../mods/songcore/mod.c"
void songs_early(void (*log)(const char *line)) { (void)log; }
void songs_loaded(void *model, unsigned works) { (void)model, (void)works; }
void songs_remove(void) { }

struct fit { bool wrap, fit; float min, max; int cut; void *from; struct pair a, b; };
static struct fit fits[8];
static struct fit *fit_of(void *o) { for (int i = 0; i < 8; i++) if (!fits[i].from || fits[i].from == o) return fits[i].from = o, &fits[i]; assert(!"room"); }
static bool watched;
static void wrap(void *o, bool on) { if (watched) fit_of(o)->wrap = on; }
static void fitted(void *o, bool on) { if (watched) fit_of(o)->fit = on; }
static void smallest(void *o, float v) { if (watched) fit_of(o)->min = v; }
static void biggest(void *o, float v) { if (watched) fit_of(o)->max = v; }
static void cut(void *o, int how) { if (watched) fit_of(o)->cut = how; }
static void corner_a(void *o, struct pair p) { if (watched) fit_of(o)->a = p; }
static void corner_b(void *o, struct pair p) { if (watched) fit_of(o)->b = p; }
static float scale;
static void scaled(void *o, const struct vec3 *v) { assert(o && v->x == v->y), scale = v->x; }
static void click(void *button, void *event) { (void)button, (void)event; }

#define INSIDE(what) assert(MENU(what).w > 0 && fabsf(MENU(what).x) + MENU(what).w / 2 <= 35 && fabsf(MENU(what).y) + MENU(what).h / 2 <= 28)

int main(void) {
    orb = &game_api, game_menus();
    DEF("TMPro.TMP_Text", "set_enableWordWrapping", 1, wrap), DEF("TMPro.TMP_Text", "set_enableAutoSizing", 1, fitted), DEF("TMPro.TMP_Text", "set_fontSizeMin", 1, smallest), DEF("TMPro.TMP_Text", "set_fontSizeMax", 1, biggest);
    DEF("TMPro.TMP_Text", "set_overflowMode", 1, cut), DEF("UnityEngine.RectTransform", "set_anchorMin", 1, corner_a), DEF("UnityEngine.RectTransform", "set_anchorMax", 1, corner_b);
    DEF("UnityEngine.Transform", "set_localScale_Injected", 1, scaled), DEF("UnityEngine.UI.Button", "OnPointerClick", 1, click), DEF("UnityEngine.Transform", "get_parent", 0, game_same);
    assert(start() && g_has_list && g_names);

    // Right of Play, which ends at 24. The page is 70 wide, and what is outside of it can't be pressed. The heart stays where the game has it.
    void *view = game_new(VIEW), *practice = game_new("menu"), *heart = game_new("menu"), *bar = game_new("LevelBar");
    ORB_FIELD(void *, view, f_view_practice) = practice, ORB_FIELD(void *, view, f_view_favorite) = heart, ORB_FIELD(void *, view, f_view_bar) = bar, ORB_FIELD(void *, bar, f_bar_author) = game_new("menu");
    assert(make_list(view) && scale == 0.7f);
    const struct menu at = MENU(g_list.question);
    assert(at.x - at.w * scale / 2 > 24.5f && at.x + at.w * scale / 2 < 35 && at.y == -20.5f && at.usable && at.loose && at.from == practice);
    assert(MENU(g_list.close).loose && MENU(g_list.more).usable && !MENU(heart).x && !MENU(heart).y);
    INSIDE(g_list.close), INSIDE(g_list.more);
    for (int i = 0; i < PER_PAGE; i++) INSIDE(g_list.row[i].flip);
#define CLICK(what) GAME("UnityEngine.UI.Button", "OnPointerClick", (void *, void *, void *), what, NULL, NULL)
    add_entry(ICON_Info, NULL, "", "Something");
    CLICK(practice), assert(!g_list.open && !MENU(g_list.panel).on);
    CLICK(g_list.button), assert(g_list.open && MENU(g_list.panel).on && strstr(game_log, "? clicked: 1 rows, opens"));
    CLICK(g_list.close), assert(!g_list.open && !MENU(g_list.panel).on);

    // The names: a text as large as its cell, in lines, as small as it has to be, and never larger than the game's.
    void *control = game_new("HMUI.TextSegmentedControl"), *cells = game_array(game_class("SegmentedControlCell"), 3), *text[2] = { game_new("menu"), game_new("menu") };
    for (int i = 0; i < 2; i++) ITEM(cells, i, void *) = game_new("HMUI.TextSegmentedControlCell"), ORB_FIELD(void *, ITEM(cells, i, void *), f_cell_text) = text[i];
    ORB_FIELD(void *, control, f_text_cells) = cells, ORB_FIELD(float, control, f_text_size) = 3.5f, watched = true;
    fit_names(control);
    for (int i = 0; i < 2; i++) {
        const struct fit *f = fit_of(text[i]);
        assert(f->wrap && f->fit && f->cut == 1 && f->min > 1 && f->min < 2 && f->max == 3.5f && !f->a.x && !f->a.y && f->b.x == 1 && f->b.y == 1);
        assert(MENU(text[i]).w == -1 && !MENU(text[i]).h && !MENU(text[i]).x);
    }
    ORB_FIELD(void *, control, f_text_cells) = NULL, fit_names(control);
    puts("the ?, its list and long names: all good");
}
