// Averages of cuts, and what the page says about them.
#define MOD_ID "slice-details"
#define MOD_VERSION "test"
#include "game.h"
#include "../mods/slice-details/mod.c"
static struct { void *label; char text[100]; } texts[60];
static void set_text(void *label, void *text) { int i = 0; while (texts[i].label && texts[i].label != label) i++; assert(i < 60), texts[i].label = label, snprintf(texts[i].text, 100, "%s", game_text(text)); }
static const char *text_of(void *label) { for (int i = 0; i < 60; i++) if (texts[i].label == label) return texts[i].text; return ""; }
static struct { void *tr; float z; } turns[60];
static void set_turn(void *tr, struct vec3 v) { int i = 0; while (turns[i].tr && turns[i].tr != tr) i++; assert(i < 60), turns[i].tr = tr, turns[i].z = v.z; }
static float turn_of(void *tr) { for (int i = 0; i < 60; i++) if (turns[i].tr == tr) return turns[i].z; return 0; }
static int most_points = 115;
static int most_of(void *buffer) { return assert(buffer), most_points; }
static void given_back(void *buffer) { memset(&ORB_FIELD(char, buffer, f_cut), 0xff, 0xa0); }
static void cut(int color, int way, int line, int layer, float degrees, float beside, int points) {  // A cut that goes in this direction: 0 is to the right, -90 down.
    void *buffer = game_new("CutScoreBuffer"), *note = game_new("NoteData");
    char *info = &ORB_FIELD(char, buffer, f_cut) - HEADER;
    const float r = degrees * (float)M_PI / 180;
    const struct vec3 normal = { sinf(r), -cosf(r), 0 }, middle = { 1, 2, 3 }, point = { middle.x - beside * normal.x, middle.y - beside * normal.y, 3 };
    ORB_FIELD(void *, info, f_note) = note, ORB_FIELD(struct vec3, info, f_normal) = normal, ORB_FIELD(struct vec3, info, f_middle) = middle, ORB_FIELD(struct vec3, info, f_point) = point, ORB_FIELD(float, info, f_distance) = fabsf(beside);
    ORB_FIELD(int, note, f_color) = color, ORB_FIELD(int, note, f_way) = way, ORB_FIELD(int, note, f_line) = line, ORB_FIELD(int, note, f_layer) = layer;
    ORB_FIELD(int, buffer, f_before) = 60, ORB_FIELD(int, buffer, f_centre) = 5, ORB_FIELD(int, buffer, f_after) = points - 65;
    GAME("CutScoreBuffer", "HandleSaberSwingRatingCounterDidFinish", (void *, void *, void *), buffer, NULL, NULL);
}
#define CLICK(b) GAME("UnityEngine.UI.Button", "OnPointerClick", (void *, void *, void *), b, NULL, NULL)
int main(void) {
    orb = &game_api, game_menus();
    static const char *const names[] = { "noteData", "cutPoint", "cutNormal", "cutDistanceToCenter", "notePosition" };
    for (int i = 0; i < 5; i++) game_field("NoteCutInfo", names[i]);  // First, so that they are close together, as in the game.
    game_field("CutScoreBuffer", "_beforeCutScore"), game_field("CutScoreBuffer", "_centerDistanceCutScore"), game_field("CutScoreBuffer", "_afterCutScore");
    game_field("NoteData", "<colorType>k__BackingField"), game_field("NoteData", "<cutDirection>k__BackingField"), game_field("NoteData", "<lineIndex>k__BackingField"), game_field("NoteData", "<noteLineLayer>k__BackingField");
    DEF("TMPro.TMP_Text", "set_text", 1, set_text), DEF("UnityEngine.Transform", "set_localEulerAngles", 1, set_turn), DEF("CutScoreBuffer", "get_maxPossibleCutScore", 0, most_of), DEF("CutScoreBuffer", "HandleSaberSwingRatingCounterDidFinish", 1, given_back);
    assert(start());
    void *installer = game_new("GameplayCoreInstaller"), *data = game_new("data"), *colors = game_new("ColorScheme"), *menu = game_new("PauseMenuManager"), *results = game_new("ResultsViewController");
    ORB_FIELD(void *, installer, f_data) = data, ORB_FIELD(void *, data, f_colors) = colors, ORB_FIELD(struct rgba, colors, f_right) = (struct rgba){ 0, 0, 1, 1 };
    GAME("GameplayCoreInstaller", "InstallBindings", (void *, void *), installer, NULL), assert(g_color[1].b == 1);
    cut(1, 1, 2, 0, -90, 0, 115), cut(1, 1, 2, 0, -90, 0.1f, 105), cut(1, 1, 2, 0, -90, 0.2f, 101);  // Down, on the right side of the note.
    cut(0, 8, 0, 2, 170, -0.1f, 100), cut(0, 8, 0, 2, -170, -0.1f, 100);  // The average of 170 and -170 degrees is 180, not 0.
    most_points = 85, cut(0, 8, 0, 2, 180, -0.1f, 80), most_points = 20, cut(0, 8, 0, 2, 90, 0, 20), most_points = 115;  // The head of a chain has no comparable score, a link has nothing.
    cut(1, 1, 7, 0, 0, 0, 115), cut(1, 1, -2000, 1, 0, 0, 115), cut(-1, 1, 0, 0, 0, 0, 115), cut(1, 9, 0, 0, 0, 0, 115);  // Mapping Extensions, a bomb and no direction.

    GAME("PauseMenuManager", "ShowMenu", (void *, void *), menu, NULL), assert(!menu_count);  // Nothing to put it beside.
    ORB_FIELD(void *, menu, f_pause_bar) = game_new("bar"), ORB_FIELD(void *, menu, f_pause_text) = game_new("text");
    GAME("PauseMenuManager", "ShowMenu", (void *, void *), menu, NULL);
    assert(!strcmp(text_of(g_page.place[2].label), "107.00\n<size=60%>3") && !strcmp(text_of(g_page.place[8].label), "100.00\n<size=60%>3") && !strcmp(text_of(g_page.place[5].label), ""));
    assert(MENU(g_page.grid).on && !MENU(g_page.notes).on);
    CLICK(g_page.place[2].button), assert(!MENU(g_page.grid).on && MENU(g_page.notes).on);
    const struct view *down = &g_page.view[WAYS + 7];
    printf("down: %s, %.1f degrees, %.2f %.2f\n", text_of(down->text), (double)turn_of(down->line), (double)MENU(down->line).x, (double)MENU(down->line).y);
    assert(!strcmp(text_of(down->text), "107.0 <color=#999999>x3") && MENU(down->line).on && fabsf(fabsf(MENU(down->line).x) - 1.6f) < 0.01f && fabsf(MENU(down->line).y) < 0.01f && fabsf(remainderf(turn_of(down->line), 180)) < 0.01f);
    assert(!MENU(g_page.view[7].line).on && !strcmp(text_of(g_page.view[7].text), ""));
    const int made = menu_count;
    CLICK(g_page.back), CLICK(g_page.place[8].button);
    const struct view *any = &g_page.view[4];
    assert(!strcmp(text_of(any->text), "100.0 <color=#999999>x3") && fabsf(fabsf(remainderf(turn_of(any->line), 180)) - 90) < 0.01f && fabsf(MENU(any->line).x) < 0.01f && fabsf(fabsf(MENU(any->line).y) - 1.6f) < 0.01f);
    // Its own screen can be pointed at, and leaves when the song goes on.
    void *const screen = g_page.screen.go;
    assert(MENU(screen).on), GAME("PauseMenuManager", "StartResumeAnimation", (void *, void *), menu, NULL), assert(!MENU(screen).on);
    GAME("PauseMenuManager", "ShowMenu", (void *, void *), menu, NULL), assert(MENU(screen).on && g_page.screen.go == screen && MENU(g_page.grid).on);
    CLICK(g_page.place[8].button), CLICK(g_page.back), CLICK(g_page.reset), assert(menu_count == made && !strcmp(text_of(g_page.place[2].label), "") && !g_cuts[2][16].cuts);
    in_results.now = 0, GAME("ResultsViewController", "DidActivate", (void *, bool, bool, bool, void *), results, true, true, true, NULL), assert(menu_count == made);
    puts("cuts, places and notes: all good");
}
