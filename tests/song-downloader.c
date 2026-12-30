// The part of Song Downloader that runs on the game's thread: what other mods are told, and when SongCore is asked to show the songs. The rest is in song_downloader.py.
#define MOD_ID "song-downloader"
#define MOD_VERSION "test"
#include "game.h"
#include "../mods/song-downloader/mod.c"
#include "live.h"

#define A "0123456789abcdef0123456789abcdef01234567"
#define B "1123456789abcdef0123456789abcdef01234567"
static struct map_state maps[2];
static bool saved_now, both = true, can = true;
static int wants, started;
static unsigned wanted_mods;
static bool memory = true;
bool engine_start(void (*log)(const char *line)) { log("ready"), started++; return memory; }
static const char *expected = A;
bool engine_want(const char *hash, unsigned mods) { assert(!strcmp(hash, expected)), wants++, wanted_mods = mods; return true; }
bool engine_state(const char *hash, struct map_state *out) { const int i = strlen(hash) == 40 && strncmp(hash, "000000000", 9) ? hash[0] - '0' : atoi(hash + 30); return i < 2 && maps[i].step ? *out = maps[i], true : false; }
bool engine_nth(int i, struct map_state *out) { return i < 2 ? *out = maps[i], true : false; }
bool engine_saved(void) { const bool now = saved_now; return saved_now = false, now; }

static char in_game[2][38];
static bool has(const char *level) { return !strcmp(level, in_game[0]) || !strcmp(level, in_game[1]); }
static bool refreshes(void) {
    songs_added++;
    for (int i = 0; i < 2 && can; i++) if (maps[i].step == STEP_SAVED && (both || !i)) strcpy(in_game[i], maps[i].level);
    return can;
}
static void frame(void) { clock_now += 200000; GAME("VRUIControls.VRInputModule", "Process", (void *, void *), &songs_live, NULL); }
static enum orb_map_step step_of(const char *hash) { struct orb_map m; return orbeats_maps_v1.map(hash, &m) ? m.step : ORB_MAP_NONE; }

static void write_text(void *tmp, void *text) { MENU(tmp).name = strdup(game_text(text)); }
static const char *line(void) { return g_line.text ? MENU(g_line.text).name : ""; }

// The search beside the game, which song_downloader.py tests.
static struct { struct find_state now; int starts, mores, ends, first, sort, filter, cover, forgot; unsigned mods; char words[200]; const char *level[60]; bool ranked[60]; } finder;
const char *find_sort(int i) { static const char *const names[] = { "Top rated", "Latest", "Curated", "Best match" }; return i >= 0 && i < 4 ? names[i] : NULL; }
const char *find_filter(int i) { static const char *const names[] = { "All maps", "Ranked" }; return i >= 0 && i < 2 ? names[i] : NULL; }
void find_start(const char *words, int sort, int filter, unsigned mods) { finder.starts++, finder.sort = sort, finder.filter = filter, finder.mods = mods, strcpy(finder.words, words), finder.now = (struct find_state){ 0, true, true, "" }, finder.cover = -1; }
void find_more(void) { assert(!finder.now.busy && finder.now.more), finder.mores++, finder.now.busy = true, finder.now.why[0] = 0; }
void find_end(void) { finder.ends++, finder.now = (struct find_state){ 0 }; }
void find_now(struct find_state *out) { *out = finder.now; }
void find_first(int i) { finder.first = i; }
bool find_nth(int i, struct find_card *out) {
    if (i < 0 || i >= finder.now.cards) return false;
    memset(out, 0, sizeof(*out)), sprintf(out->hash, "%040d", i), sprintf(out->title, "Song %d", i), sprintf(out->words, "Artist %d", i), out->ranked = finder.ranked[i];
    return strcpy(out->level, finder.level[i] ? finder.level[i] : ""), true;
}
bool find_cover(int *i, uint32_t *pixels) { return finder.cover < 0 ? false : (pixels[0] = 0xFF000000u + (uint32_t)finder.cover, *i = finder.cover, finder.cover = -1, true); }
void find_forget(int i) { finder.forgot = i; }

static const char *says(void *o) { return o && MENU(o).name ? MENU(o).name : ""; }
static bool seen(void *o) { while (o && MENU(o).on) if (o == g_page.view) return true; else o = MENU(o).parent; return false; }
static void click(void *button) { assert(button && seen(button)); GAME("UnityEngine.UI.Button", "OnPointerClick", (void *, void *, void *), button, NULL, NULL); }
static void *right, *field_words, *solo, *solo_state;
static int opened, inits;
static void *right_screen;
static bool is_on(void *go) { return MENU(go).on; }
static void set_right(void *flow, void *view, int animation) { assert(flow && !animation), AT(right_screen, "HMUI.Screen", "_rootViewController", void *) = view; if ((right = view)) MENU(view).on = true; }
static void *right_of(void *flow) { return AT(flow, "HMUI.FlowCoordinator", "_providedRightScreenViewController", void *); }
static void init(void *view, void *title, void *message, void *a, void *b, void *c, void *done) { assert(view && title && message && !a && !b && !c && !done); inits++; }
static void *read_words_of(void *field) { assert(field == g_page.field); return field_words; }
static void write_words_of(void *field, void *text) { assert(field == g_page.field && seen(field)); field_words = text; }
static void keyboard_ok(void *keys) { (void)keys; }
static void *level_named(void *model, void *id) { assert(model); void *level = game_new("BeatmapLevel"); return MENU(level).name = strdup(game_text(id)), level; }
static void *pack_with(void *model, void *id) { assert(model && id); return game_new("BeatmapLevelPack"); }
static void setup_solo(void *flow, void *state) { assert(flow == solo && !opened), solo_state = state; }
static void menu_button(void *menu, int which) { assert(menu && !which && solo_state), opened++; }
static uint32_t painted[40];
static int paintings;
static void paint(void *texture, void *colors) { assert(texture), painted[paintings++ % 40] = ITEM(colors, 0, uint32_t); }

// What the page is made of: the game's message window, a row of its settings and its text field. A copy has its own parts.
static void *window, *window_text, *setting, *guest, *guest_field;
static int window_buttons = OWN_BUTTONS;
static void *copy_window(void *from, void *parent, bool stays) {
    void *made = menu_copy(from, parent, stays);
    if (from == window) {
        void *own = AT(made, PROMPT, "_buttons", void *) = game_array(NULL, (uintptr_t)window_buttons);
        for (int i = 0; i < window_buttons; i++) ITEM(own, i, void *) = menu_new(made, NULL);
        AT(made, PROMPT, "_messageText", void *) = menu_new(made, window_text), AT(made, PROMPT, "_titleText", void *) = menu_new(made, NULL);
    }
    if (from == setting) for (int i = 0; i < 3; i++) AT(made, "StepValuePicker", i == 0 ? "_decButton" : i == 1 ? "_incButton" : "_valueText", void *) = menu_new(made, NULL);
    return made;
}
static void *all_objects(void *type) {
    if (strcmp(type, "NamedIntListSettingsController") && strcmp(type, "EnterPlayerGuestNameViewController")) return menu_materials(type);
    void *a = game_array(type, 1);
    return ITEM(a, 0, void *) = type == game_class("NamedIntListSettingsController") ? setting : guest, a;
}

// Where something is on the page of 120 x 80, from its middle.
struct area { float left, right, low, high; };
static struct area area_of(void *o) {
    const float w = MENU(o).w, h = MENU(o).h;
    float x = 0, y = 0;
    for (; o != g_page.view; o = MENU(o).parent) x += MENU(o).x, y += MENU(o).y;
    return (struct area){ x - w / 2, x + w / 2, y - h / 2, y + h / 2 };
}
static void check_places(void **all, int n) {  // What can be pressed or read lies on the page, and nothing lies on something else.
    for (int i = 0; i < n; i++) {
        const struct area a = area_of(all[i]);
        if (a.right <= a.left || a.high <= a.low || a.left < -55.1f || a.right > 55.1f || a.low < -39 || a.high > 32) fprintf(stderr, "%d (%s): %g..%g %g..%g\n", i, says(all[i]), a.left, a.right, a.low, a.high), abort();
        for (int k = 0; k < i; k++) {
            const struct area b = area_of(all[k]);
            if (a.left < b.right && b.left < a.right && a.low < b.high && b.low < a.high) fprintf(stderr, "%d (%s) is on %d (%s)\n", i, says(all[i]), k, says(all[k])), abort();
        }
    }
}
static void check_page(void *menu) {
    enum { COUNT = 12 };
    void *flow = game_new(FLOW), *model = game_new("BeatmapLevelsModel"), *prompt = window = menu_new(NULL, NULL);
    solo = game_new("SoloFreePlayFlowCoordinator"), window_text = menu_new(prompt, NULL), setting = menu_new(NULL, NULL);
    guest = game_new("EnterPlayerGuestNameViewController"), AT(guest, "EnterPlayerGuestNameViewController", "_nameInputFieldView", void *) = guest_field = menu_new(guest, NULL);
    AT(flow, FLOW, "_mainMenuViewController", void *) = menu, AT(flow, FLOW, "_simpleDialogPromptViewController", void *) = prompt, AT(flow, FLOW, "_beatmapLevelsModel", void *) = model, AT(flow, FLOW, "_soloFreePlayFlowCoordinator", void *) = solo;
    AT(menu, "HMUI.ViewController", "_isActivated", bool) = true;
    memset(maps, 0, sizeof(maps)), memset(in_game, 0, sizeof(in_game));
    void *screens = AT(flow, "HMUI.FlowCoordinator", "_screenSystem", void *) = game_new("HMUI.ScreenSystem");
    right_screen = AT(screens, "HMUI.ScreenSystem", "_rightScreen", void *) = game_new("HMUI.Screen");

    // The game shows the copy on the right of its main menu.
    assert(right_of(flow) == NULL);
    page.now = 0, GAME(FLOW, "DidActivate", (void *, bool, bool, bool, void *), flow, true, true, false, NULL), frame(), assert(!g_page.view && !right);
    page.now = 1, frame(), assert(g_page.view && right == g_page.view && inits == 1 && seen(g_page.browse) && !g_page.list_go);
    page.now = 0, frame(), assert(!right), page.now = 1, frame(), assert(right == g_page.view && inits == 1);
    GAME(FLOW, "TopViewControllerWillChange", (void *, void *, void *, int, void *), flow, menu, prompt, 0, NULL), right = NULL, GAME(FLOW, "TopViewControllerWillChange", (void *, void *, void *, int, void *), flow, prompt, menu, 0, NULL), assert(right == g_page.view);
    AT(g_page.view, "HMUI.ViewController", "_isActivated", bool) = true;
    frame(), assert(!finder.starts);  // Nothing goes online before the button is pressed.

    // Another menu opens. The page fades out by itself, but goes at once when something else takes its place, and after a second in any case. It is back with the main menu.
#define ON_SCREEN(view) (AT(right_screen, "HMUI.Screen", "_rootViewController", void *) = (view))
#define ACTIVE(view, yes) (AT(view, "HMUI.ViewController", "_isActivated", bool) = (yes))
    void *scores = game_new("PlatformLeaderboardViewController");
    for (int stuck = 0; stuck < 2; stuck++) {  // The game may still call the page active then.
        ACTIVE(menu, false), ACTIVE(g_page.view, stuck), ON_SCREEN(NULL), frame(), frame(), assert(MENU(g_page.view).on);
        ON_SCREEN(scores), frame(), assert(!MENU(g_page.view).on), frame(), assert(!MENU(g_page.view).on);
        ACTIVE(menu, true), frame(), assert(!MENU(g_page.view).on);  // Its leaderboard is still there.
        ON_SCREEN(g_page.view), ACTIVE(g_page.view, true), frame(), assert(MENU(g_page.view).on && right == g_page.view);
    }
    ACTIVE(menu, false), ACTIVE(g_page.view, false), ON_SCREEN(NULL);
    for (int i = 0; i < 6; i++) frame(), assert(MENU(g_page.view).on);
    frame(), assert(!MENU(g_page.view).on), ACTIVE(menu, true), ON_SCREEN(g_page.view), ACTIVE(g_page.view, true), frame(), assert(MENU(g_page.view).on);

    // Open: a search without words, sorted as on Quest. The next page is asked for before it is needed.
    click(g_page.browse), assert(finder.starts == 1 && finder.sort == 3 && !finder.filter && finder.mods == 5 && !finder.words[0] && !seen(g_page.browse));
    frame(), assert(seen(g_page.note) && !strcmp(says(g_page.note), "Searching...") && !seen(g_page.row[0].button) && !seen(g_page.next) && !seen(g_page.back) && !seen(g_page.retry) && seen(g_page.close));
    assert(!strcmp(says(g_page.sort[2]), "Best match") && !strcmp(says(g_page.filter[2]), "All maps"));
    finder.now.cards = COUNT, finder.now.busy = false, finder.ranked[1] = true, frame();
    for (int i = 0; i < ROWS; i++) assert(seen(g_page.row[i].button) && !strcmp(says(g_page.row[i].label), "Download") && MENU(g_page.row[i].button).usable && !seen(g_page.row[i].cover_go));
    assert(!strcmp(says(g_page.row[0].title), "Song 0") && !strcmp(says(g_page.row[1].title), "<color=#FFAD00>Song 1</color>") && !strcmp(says(g_page.row[4].words), "Artist 4") && !says(g_page.note)[0] && !finder.mores && seen(g_page.next) && !seen(g_page.back));
    void *all[6 * ROWS + 12];
    int n = 0;
    for (int i = 0; i < ROWS; i++) all[n++] = g_page.row[i].cover_go, all[n++] = g_page.row[i].title, all[n++] = g_page.row[i].words, all[n++] = g_page.row[i].button;
    all[n++] = g_page.field, all[n++] = MENU(g_page.sort[0]).parent, all[n++] = MENU(g_page.filter[0]).parent, all[n++] = g_page.back, all[n++] = g_page.close, all[n++] = g_page.next, check_places(all, n);
    for (int i = 0; i < ROWS; i++) assert(game_kept(g_page.row[i].button) && game_kept(g_page.row[i].cover));

    // Pages.
    click(g_page.next), assert(finder.first == 5 && !strcmp(says(g_page.row[0].title), "Song 5") && !strcmp(says(g_page.title), "BEATSAVER   PAGE 2") && finder.mores == 1 && seen(g_page.back));
    finder.now.busy = false, finder.now.more = false, click(g_page.next), assert(!strcmp(says(g_page.row[1].title), "Song 11") && !seen(g_page.row[2].button) && !seen(g_page.next) && finder.mores == 1);
    click(g_page.back), click(g_page.back), assert(!strcmp(says(g_page.title), "BEATSAVER") && !seen(g_page.back) && seen(g_page.row[2].button));

    // Covers: painted once each, shown in their row, and the one that is farthest away makes room.
    finder.cover = 1, frame(), assert(seen(g_page.row[1].cover_go) && !seen(g_page.row[0].cover_go) && MENU(g_page.row[1].cover).sprite == g_cover[0].picture.sprite && paintings == 1 && painted[0] == 0xFF000001u);
    finder.now.cards = 60;
    for (int i = 40; i < 59; i++) finder.cover = i, frame();
    finder.forgot = -1, finder.cover = 0, frame(), assert(finder.forgot == 58 && seen(g_page.row[0].cover_go) && paintings == 21 && painted[20] == 0xFF000000u && seen(g_page.row[1].cover_go)), finder.now.cards = COUNT;

    // A map on its way: each step on its button.
    wants = 0, expected = "0000000000000000000000000000000000000000", click(g_page.row[0].button), assert(wants == 1 && wanted_mods == 5);
    static const struct { enum step step; int percent; const char *label; } steps[] = { { STEP_WAITING, 0, "Waiting" }, { STEP_LOOKING, 0, "Loading" }, { STEP_LOADING, 7, "7%" }, { STEP_LOADING, -1, "Loading" }, { STEP_CONVERTING, 0, "Preparing" } };
    for (int i = 0; i < 5; i++) maps[0] = (struct map_state){ steps[i].step, steps[i].percent, false, "", "Song 0", "" }, frame(), assert(!strcmp(says(g_page.row[0].label), steps[i].label) && !MENU(g_page.row[0].button).usable), click(g_page.row[0].button), assert(wants == 1);
    maps[0] = (struct map_state){ STEP_FAILED, 0, true, "", "Song 0", "No connection." }, frame(), assert(!strcmp(says(g_page.row[0].label), "Failed") && !strcmp(says(g_page.row[0].words), "<color=#FF8C8C>No connection.</color>") && MENU(g_page.row[0].button).usable), click(g_page.row[0].button), assert(wants == 2);
    maps[0].again = false, frame(), assert(!MENU(g_page.row[0].button).usable), click(g_page.row[0].button), assert(wants == 2);
    can = false, saved_now = false, maps[0] = (struct map_state){ STEP_SAVED, 100, false, "bsd_additive_7", "Song 0", "" }, finder.level[0] = "bsd_additive_7", frame(), assert(!strcmp(says(g_page.row[0].label), "Loading"));
    saved_now = true, frame(), frame(), assert(!strcmp(says(g_page.row[0].label), "Installed") && strstr(says(g_page.row[0].words), "next start") && !MENU(g_page.row[0].button).usable);
    can = true, saved_now = true, frame(), frame(), assert(!strcmp(says(g_page.row[0].label), "Play") && !strcmp(says(g_page.row[0].words), "Artist 0") && MENU(g_page.row[0].button).usable && !opened);
    // Solo opens with the song, in the tab of the player's own ones.
    click(g_page.row[0].button), assert(opened == 1 && wants == 2 && !strcmp(says(AT(solo_state, STATE, "beatmapLevel", void *)), "bsd_additive_7") && AT(solo_state, STATE, "beatmapLevelPack", void *) && AT(solo_state, STATE, "levelCategory", bool) && ORB_FIELD(int, solo_state, game_field(STATE, "levelCategory") + 4) == 2);
    finder.level[2] = "not in the game", frame(), assert(!strcmp(says(g_page.row[2].label), "Installed") && !MENU(g_page.row[2].button).usable), click(g_page.row[2].button), assert(wants == 2);

    // Words: a search only when the keyboard is closed, or with its own button.
    void *keys = game_new("UIKeyboardManager");
    AT(g_page.field, "HMUI.InputFieldView", "_hasKeyboardAssigned", bool) = true, field_words = game_string("cam"), frame(), frame(), assert(finder.starts == 1);
    AT(g_page.field, "HMUI.InputFieldView", "_hasKeyboardAssigned", bool) = false, field_words = game_string("camellia"), frame(), assert(finder.starts == 2 && !strcmp(finder.words, "camellia") && !strcmp(says(g_page.note), "Searching...") && !seen(g_page.row[0].button)), frame(), assert(finder.starts == 2);
    AT(g_page.field, "HMUI.InputFieldView", "_hasKeyboardAssigned", bool) = true, field_words = game_string(""), AT(keys, "UIKeyboardManager", "_selectedInput", void *) = &finder, GAME("UIKeyboardManager", "HandleKeyboardOkButton", (void *, void *), keys, NULL), frame(), assert(finder.starts == 2);
    AT(keys, "UIKeyboardManager", "_selectedInput", void *) = g_page.field, GAME("UIKeyboardManager", "HandleKeyboardOkButton", (void *, void *), keys, NULL), frame(), assert(finder.starts == 3 && !finder.words[0]);
    AT(g_page.field, "HMUI.InputFieldView", "_hasKeyboardAssigned", bool) = false;
    // Choices are saved, and several presses are one search.
    click(g_page.sort[1]), click(g_page.sort[1]), click(g_page.filter[0]), assert(!strcmp(says(g_page.sort[2]), "Latest") && !strcmp(says(g_page.filter[2]), "Ranked") && !strcmp(game_option[0], CHOICES) && !strcmp(game_option[1], "sort 1\nfilter 1\n")), frame(), assert(finder.starts == 3);
    for (int i = 0; i < 4; i++) frame();
    assert(finder.starts == 4 && finder.sort == 1 && finder.filter == 1), g_find.sort = 3, g_find.filter = 0, load_choices(), assert(g_find.sort == 1 && g_find.filter == 1);
    game_write(CHOICES, "sort 9\nfilter x"), load_choices(), assert(g_find.sort == 1 && g_find.filter == 1);
    // Nothing found, and trouble.
    finder.now = (struct find_state){ 0 }, frame(), assert(!strcmp(says(g_page.note), "No maps found") && !seen(g_page.retry));
    finder.now = (struct find_state){ 0, false, true, "No connection." }, frame(), assert(!strcmp(says(g_page.note), "No connection.") && seen(g_page.retry)), finder.mores = 0, click(g_page.retry), assert(finder.mores == 1 && !strcmp(says(g_page.note), "Searching...") && !seen(g_page.retry));
    finder.now = (struct find_state){ 6, false, true, "No connection." }, frame(), assert(!says(g_page.note)[0] && seen(g_page.next)), click(g_page.next), assert(!strcmp(says(g_page.row[0].title), "Song 5") && !seen(g_page.row[1].button) && finder.mores == 1);
    // While it is not on the screen, nothing happens. The game makes its menus again: so does this, still open and with the words.
    strcpy(g_find.words, "again"), AT(g_page.view, "HMUI.ViewController", "_isActivated", bool) = false, finder.cover = 5, frame(), assert(finder.cover == 5);
    flow = memcpy(game_new(FLOW), flow, sizeof(struct object)), ((struct object *)flow)->alive = flow, ((struct object *)g_page.view)->alive = NULL, ((struct object *)g_page.list_go)->alive = NULL;
    GAME(FLOW, "DidActivate", (void *, bool, bool, bool, void *), flow, true, true, false, NULL), assert(right_of(flow) == g_page.view && inits == 2 && !g_page.list_go);
    MENU(g_page.view).on = true, AT(g_page.view, "HMUI.ViewController", "_isActivated", bool) = true, n = finder.starts, frame(), frame(), assert(seen(g_page.close) && !strcmp(game_text(field_words), "again") && finder.starts == n && seen(g_page.row[0].button) && seen(g_page.row[0].cover_go));
    click(g_page.close), assert(finder.ends == 1 && seen(g_page.browse) && !seen(g_page.close)), frame(), assert(finder.starts == n);
    // A window that looks different, or none.
    ((struct object *)g_page.view)->alive = NULL, window_buttons = 2, GAME(FLOW, "DidActivate", (void *, bool, bool, bool, void *), flow, true, true, false, NULL), assert(strstr(game_log, "REFUSED"));
    game_log[0] = 0, frame(), frame(), frame(), assert(!g_works && strlen(game_log) < 60);
}

int main(void) {
    orb = &game_api, game_menus();
    DEF("TMPro.TMP_Text", "set_text", 1, write_text), DEF("UnityEngine.Object", "Internal_CloneSingleWithParent", 3, copy_window), DEF("UnityEngine.Resources", "FindObjectsOfTypeAll", 1, all_objects);
    DEF("HMUI.InputFieldView", "get_text", 0, read_words_of), DEF("HMUI.InputFieldView", "set_text", 1, write_words_of), DEF("UIKeyboardManager", "HandleKeyboardOkButton", 0, keyboard_ok), DEF("UnityEngine.Texture2D", "SetPixels32", 1, paint);
    DEF("HMUI.FlowCoordinator", "SetRightScreenViewController", 2, set_right), DEF("UnityEngine.GameObject", "get_activeSelf", 0, is_on), DEF(PROMPT, "Init", 6, init), DEF("BeatmapLevelsModel", "GetBeatmapLevel", 1, level_named), DEF("BeatmapLevelsModel", "GetLevelPackForLevelId", 1, pack_with);
    DEF("LevelSelectionFlowCoordinator", "Setup", 1, setup_solo), DEF("MainMenuViewController", "HandleMenuButton", 1, menu_button);
    assert(!start() && strstr(game_log, "needs SongCore") && !started && !orbeats_maps_v1.want(A));
    songs_live.refresh = refreshes, songs_live.has = has, songs_work = 5, module_symbol = live_symbol;
    memory = false, assert(start() && !orbeats_maps_v1.ready() && !orbeats_maps_v1.want(A)), memory = true, memset(game_hooks, 0, sizeof(game_hooks)), started = 0;
    assert(start() && orbeats_maps_v1.ready() && started == 1 && !strcmp(orbeats_maps_v1.mark, ORB_MAPS_MARK));

    struct orb_map m;
    assert(!orbeats_maps_v1.want(NULL) && !orbeats_maps_v1.want("12") && !orbeats_maps_v1.want(A "0") && !wants && orbeats_maps_v1.want(A) && wants == 1 && wanted_mods == 5);
    assert(!orbeats_maps_v1.map(A, &m) && !orbeats_maps_v1.map("x", &m) && !orbeats_maps_v1.map(NULL, &m));
    static const struct { enum step in; enum orb_map_step out; int percent; } steps[] = { { STEP_WAITING, ORB_MAP_WAITING, -1 }, { STEP_LOOKING, ORB_MAP_LOADING, -1 }, { STEP_LOADING, ORB_MAP_LOADING, 40 }, { STEP_CONVERTING, ORB_MAP_CONVERTING, -1 } };
    for (int i = 0; i < 4; i++) {
        maps[0] = (struct map_state){ steps[i].in, 40, false, "", "Title", "" }, frame();
        assert(orbeats_maps_v1.map(A, &m) && m.step == steps[i].out && m.percent == steps[i].percent && !strcmp(m.title, "Title") && !songs_added);
    }
    maps[0] = (struct map_state){ STEP_FAILED, 0, true, "", "Title", "No." }, assert(orbeats_maps_v1.map(A, &m) && m.step == ORB_MAP_FAILED && m.again && !strcmp(m.why, "No."));

    // Saved: the list of songs is loaded again in the next frame, but never in the middle of a song.
    maps[0] = (struct map_state){ STEP_SAVED, 100, false, "bsd_additive_1", "Title", "" };
    GAME("AudioTimeSyncController", "Start", (void *, void *), &m, NULL), saved_now = true, frame(), frame(), assert(!songs_added && step_of(A) == ORB_MAP_ADDING);
    GAME("AudioTimeSyncController", "OnDestroy", (void *, void *), &m, NULL), frame(), assert(songs_added == 1 && orbeats_maps_v1.map(A, &m) && m.step == ORB_MAP_READY && !strcmp(m.level, "bsd_additive_1"));
    frame(), assert(songs_added == 1);

    // SongCore leaves one out, or can't load the list again: both are there after the game's next start.
    both = false, saved_now = true, maps[1] = (struct map_state){ STEP_SAVED, 100, false, "bsd_additive_2", "Other", "" }, frame();
    assert(songs_added == 2 && step_of(A) == ORB_MAP_READY && orbeats_maps_v1.map(B, &m) && m.step == ORB_MAP_FAILED && !m.again && strstr(m.why, "next start") && strstr(game_log, "\"Other\" is shown after the game's next start: SongCore left it out"));
    in_game[0][0] = 0, can = false, saved_now = true, frame(), assert(songs_added == 3 && step_of(A) == ORB_MAP_FAILED && g_lates == 2);
    both = can = true, saved_now = true, frame(), assert(step_of(A) == ORB_MAP_READY && step_of(B) == ORB_MAP_READY);
    // The line above the menu.
    void *menu = game_new("MainMenuViewController");
    AT(menu, "MainMenuViewController", "_soloButton", void *) = menu_new(menu, NULL);
#define LINE(want) (frame(), strcmp(line(), want) ? fprintf(stderr, "line %d: %s\n", __LINE__, line()), abort() : (void)0)
    memset(maps, 0, sizeof(maps)), maps[0] = (struct map_state){ STEP_LOADING, 45, false, "", "Title", "" }, frame(), assert(!g_line.screen.go);  // Nothing to copy a text from yet.
    GAME("MainMenuViewController", "DidActivate", (void *, bool, bool, bool, void *), menu, true, true, false, NULL);
    LINE("\"Title\" from BeatSaver: 45%"), assert(game_kept(g_line.screen.go) && game_kept(g_line.text) && game_kept(g_from)), maps[0].percent = -1, LINE("\"Title\" from BeatSaver"), maps[0].step = STEP_LOOKING, LINE("Asking BeatSaver for a map"), maps[0].step = STEP_CONVERTING, LINE("Preparing \"Title\"");
    strcpy(maps[0].title, "A <b>\xC3\xA9 title that is much longer than there is room for in this line"), frame(), assert(strstr(line(), "Preparing \"A <\xE2\x80\x8B" "b>\xC3\xA9 title that is") && strstr(line(), "...\""));
    strcpy(maps[0].title, "Title"), strcpy(maps[0].level, "bsd_additive_1"), maps[0].step = STEP_SAVED, strcpy(in_game[0], "bsd_additive_1"), LINE("\"Title\" is in your songs");
    for (int i = 0; i < 18; i++) frame();
    LINE("\"Title\" is in your songs"), frame(), LINE("");
    maps[0].step = STEP_LOADING, frame(), maps[0].step = STEP_FAILED, strcpy(maps[0].why, "No."), LINE("\"Title\" is not installed\n<size=70%>No."), maps[0].title[0] = 0, LINE("The map is not installed\n<size=70%>No.");
    maps[1].step = STEP_LOADING, maps[1].percent = 0, strcpy(maps[1].title, "Other"), LINE("\"Other\" from BeatSaver: 0%"), shows.now = 0, LINE(""), shows.now = 1, LINE("\"Other\" from BeatSaver: 0%");
    ((struct object *)g_line.screen.go)->alive = NULL, LINE("\"Other\" from BeatSaver: 0%");  // The game has built its menu again.
    check_page(menu);
    puts("what other mods see, the right moment, and the page beside the menu: all good");
    return 0;
}
