// The cover is changed once, and its brightness each time.
#define MOD_ID "cover-expander"
#define MOD_VERSION "test"
#include <math.h>
#include "game.h"
#include "../mods/cover-expander/mod.c"
static struct { void *tr; struct vec3 at; } places[5];
static struct vec3 *place(void *tr) { int i = 0; while (places[i].tr && places[i].tr != tr) i++; return places[i].tr = tr, &places[i].at; }
static struct vec3 get(void *tr) { return *place(tr); }
static void set(void *tr, struct vec3 v) { *place(tr) = v; }
static int first, refreshed;
static struct rgba color;
static void set_first(void *tr) { assert(tr), first++; }
static void refresh(void *image) { assert(image && !ORB_FIELD(float, image, f_skew)), refreshed++; }
static void set_color(void *image, struct rgba c) { assert(image), color = c; }
int main(void) {
    orb = &game_api, game_menus();
    DEF("UnityEngine.Transform", "get_localPosition", 0, get), DEF("UnityEngine.Transform", "set_localPosition", 1, set), DEF("UnityEngine.Transform", "SetAsFirstSibling", 0, set_first), DEF("HMUI.ImageView", "__Refresh", 0, refresh);
    DEF("UnityEngine.UI.Graphic", "set_color", 1, set_color);
    assert(start());
    void *page = game_new("page"), *view = game_new("view"), *bar = game_new("bar"), *cover = game_new("cover"), *text = game_new("text");
#define OPEN() GAME("StandardLevelDetailViewController", "DidActivate", (void *, bool, bool, bool, void *), page, true, true, true, NULL)
    OPEN(), assert(!first);
    ORB_FIELD(void *, page, f_view) = view, ORB_FIELD(void *, view, f_bar) = bar, ORB_FIELD(void *, bar, f_cover) = cover, ORB_FIELD(void *, bar, f_one_line) = text, ORB_FIELD(float, cover, f_skew) = 0.18f, place(text)->x = 3;
    OPEN(), assert(first == 1 && refreshed == 1 && MENU(cover).w == 70.5f && MENU(cover).h == 58 && place(cover)->y == -56 && place(text)->x == -11 && color.r == 0.5f && fabsf(color.a - 0.8f) < 0.001f);
    brightness.option.now = 4, OPEN(), assert(first == 1 && place(text)->x == -11 && fabsf(color.r - 0.3f) < 0.001f);
    puts("cover: all good");
}
