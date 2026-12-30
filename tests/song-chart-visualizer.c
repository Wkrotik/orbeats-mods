// Notes per second, the picture, the way of the point and the warning.
#define MOD_ID "song-chart-visualizer"
#define MOD_VERSION "test"
#include "game.h"
#include "../mods/song-chart-visualizer/mod.c"
static struct list list;
static struct node nodes[200];
static const struct list *items(void *map) { return assert(map), &list; }
static float length_of(void *clock) { return assert(clock), 100; }
static char said[200];
static void set_text(void *label, void *text) { assert(label), snprintf(said, sizeof(said), "%s", game_text(text)); }
static void note(int i, float time, int kind) {
    void *item = game_new(kind == 9 ? "LightEvent" : "NoteData");
    ORB_FIELD(float, item, f_time) = time, ORB_FIELD(int, item, f_kind) = kind, nodes[i] = (struct node){ .list = &list, .next = &nodes[i + 1], .item = item };
}
// A map that moves the player: the mods for maps have made the object.
static void *root, *hung[2];
static void *find(void *name) { return !strcmp(game_text(name), "NoodlePlayerTrackRoot") ? root : NULL; }
static void *itself(void *o) { return o; }
static void hang(void *tr, void *under, bool stays) { assert(under == root && !stays), hung[tr == g_sign.tr] = tr; }
static void *parent_of(void *tr) { return hung[tr == g_sign.tr] == tr ? root : NULL; }
static void carried(void *clock) {
    DEF("UnityEngine.GameObject", "Find", 1, find), DEF("UnityEngine.Transform", "get_parent", 0, parent_of);
    void *old_hang = game_method("UnityEngine.Transform", "SetParent", 2)->code, *old_transform = game_method("UnityEngine.GameObject", "get_transform", 0)->code;
    AT(clock, CLOCK, "_songTime", float) = 7;
    player_song(), GAME(CLOCK, "Update", (void *, void *), clock, NULL), assert(!hung[0]);  // Not such a map. Asked again half a second later.
    root = game_new("root"), DEF("UnityEngine.Transform", "SetParent", 2, hang), DEF("UnityEngine.GameObject", "get_transform", 0, itself);
    player_song(), GAME(CLOCK, "Update", (void *, void *), clock, NULL), assert(hung[0] == g_screen.tr && hung[1] == g_sign.tr);
    DEF("UnityEngine.Transform", "SetParent", 2, old_hang), DEF("UnityEngine.GameObject", "get_transform", 0, old_transform), root = NULL, player_song();
}
int main(void) {
    orb = &game_api, game_menus();
    DEF("BeatmapData", "get_allBeatmapDataItems", 0, items), DEF(CLOCK, "get_songLength", 0, length_of), DEF("TMPro.TMP_Text", "set_text", 1, set_text);
    assert(start());
    int n = 0;
    for (int i = 0; i < 51; i++) note(n++, 10 + (float)i, 0);         // One each second from 10 to 60,
    for (int i = 0; i < 50; i++) note(n++, i < 25 ? 60.1f + 0.1f * (float)i : 62.55f + 0.05f * (float)(i - 25), 0);  // then ten, then twenty.
    note(n++, 5, 1), note(n++, 1, 9);  // A bomb and light do not count.
    nodes[n - 1].next = nodes, list.head = nodes, list.count = n;
    void *installer = game_new("GameplayCoreInstaller"), *data = game_new("data"), *clock = game_new(CLOCK), *score = game_new("ScoreUIController");
    ORB_FIELD(void *, installer, f_data) = data, ORB_FIELD(void *, data, f_map) = game_new("BeatmapData"), ORB_FIELD(void *, score, f_score) = game_new("text");
#define AT_TIME(t) (ORB_FIELD(float, clock, f_song_time) = (t), GAME(CLOCK, "Update", (void *, void *), clock, NULL))
    AT_TIME(0), assert(!menu_count);
    GAME("GameplayCoreInstaller", "InstallBindings", (void *, void *), installer, NULL), assert(g_notes == 101);
    AT_TIME(0), assert(!menu_count);  // The display is not there yet.
    GAME("ScoreUIController", "Start", (void *, void *), score, NULL), AT_TIME(0), assert(g_built && bs_alive(g_screen.go) && g_picture.sprite);
    assert(menu_writers == MARKS + 2);  // The numbers and the warning are only texts: nothing writes a score there.
    assert(MENU(g_cursor).w == 3 && MENU(g_cursor).h == 3 && MENU(g_cursor).parent == g_screen.tr);
    // 0-10: nothing, then 26 notes in 25 s, 25 in 25 s, 25 in 2.5 s, 25 in 1.25 s, the end.
    assert(g_parts == 6 && g_part[1].nps == 26.0f / 25 && g_part[1].from == 10 && g_part[1].to == 35 && g_part[2].nps == 1 && g_hardest == 4 && fabsf(g_part[4].nps - 20) < 0.01f && g_part[5].to == 100);
    for (int i = 0; i < g_parts; i++) { const struct vec2 d = dot_of(i); assert(d.x > 0 && d.x < WIDE && d.y > 0 && d.y < HIGH && g_pixels[(int)d.y * WIDE + (int)d.x] >> 24 > 200); }
    const float left = MENU(g_cursor).x;
    AT_TIME(5), assert(MENU(g_cursor).x > left && !MENU(g_sign.go).on);
    carried(clock), AT_TIME(5);
    const float x = MENU(g_cursor).x;
    AT_TIME(5.01f), assert(MENU(g_cursor).x == x);  // Not moved for so little.
    AT_TIME(61), assert(g_now == 3 && MENU(g_sign.go).on && strstr(said, "comes in <color=#FFA500>1.5<"));
    AT_TIME(63), assert(g_now == 4 && !MENU(g_sign.go).on);
    AT_TIME(99), assert(g_now == 4 && MENU(g_cursor).x < WIDE * UNIT / 2);
    warning.now = 0, place.now = 1, background.now = 1, GAME("GameplayCoreInstaller", "InstallBindings", (void *, void *), installer, NULL);
    for (int i = 0; i < 70; i++) AT_TIME(1);  // A song without a display.
    assert(g_built && bs_alive(g_screen.go) && !g_sign.go);
    list.count = 0, GAME("GameplayCoreInstaller", "InstallBindings", (void *, void *), installer, NULL), GAME("ScoreUIController", "Start", (void *, void *), score, NULL), AT_TIME(1), AT_TIME(2), assert(!g_screen.go);
    puts("parts, picture, point and warning: all good");
}
