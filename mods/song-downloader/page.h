// The page right of the main menu: finds maps on BeatSaver, installs them and opens them in Solo.
// After SongDownloader for Quest by darknight1050 (src/CustomTypes/DownloadSongsSearchViewController.cpp, SearchEntry.cpp and DownloadSongsOptionsViewController.cpp): what an entry says,
// the words on its button, the choices. Its pages are made with BSML; this one is a copy of a window of the game, as in Mod Settings.
// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "orbeats_field.h"
#include "orbeats_screen.h"
#include "find.h"

#define FLOW "MainFlowCoordinator"
#define PROMPT "SimpleDialogPromptViewController"
#define STATE "LevelSelectionFlowCoordinator/State"
#define PAGE_FIELDS(X) \
    X(flow_menu, FLOW, "_mainMenuViewController") X(flow_prompt, FLOW, "_simpleDialogPromptViewController") X(flow_solo, FLOW, "_soloFreePlayFlowCoordinator") X(flow_model, FLOW, "_beatmapLevelsModel") \
    X(right, "HMUI.FlowCoordinator", "_providedRightScreenViewController") X(view_on, "HMUI.ViewController", "_isActivated") X(screens, "HMUI.FlowCoordinator", "_screenSystem") X(right_screen, "HMUI.ScreenSystem", "_rightScreen") X(on_screen, "HMUI.Screen", "_rootViewController") X(physics, "VRUIControls.VRGraphicRaycaster", "_physicsRaycaster") \
    X(prompt_title, PROMPT, "_titleText") X(prompt_text, PROMPT, "_messageText") X(prompt_buttons, PROMPT, "_buttons") \
    X(step_down, "StepValuePicker", "_decButton") X(step_up, "StepValuePicker", "_incButton") X(step_text, "StepValuePicker", "_valueText") \
    X(state_category, STATE, "levelCategory") X(state_pack, STATE, "beatmapLevelPack") X(state_level, STATE, "beatmapLevel")
#define PAGE_METHODS(X) \
    X(raycaster, "HMUI.ViewController", "get_graphicRaycaster", 0) X(set_right, "HMUI.FlowCoordinator", "SetRightScreenViewController", 2) X(prompt_init, PROMPT, "Init", 6) \
    X(level_of, "BeatmapLevelsModel", "GetBeatmapLevel", 1) X(pack_of, "BeatmapLevelsModel", "GetLevelPackForLevelId", 1) X(solo_setup, "LevelSelectionFlowCoordinator", "Setup", 1) \
    X(menu_button, "MainMenuViewController", "HandleMenuButton", 1) X(usable, "UnityEngine.UI.Selectable", "set_interactable", 1) X(is_on, "UnityEngine.GameObject", "get_activeSelf", 0)
#define PAGE_CLASSES(X) X(prompt, PROMPT) X(rect, "UnityEngine.RectTransform") X(state, STATE) X(row, "NamedIntListSettingsController") X(picker, "StepValuePicker")
#define X(id, cls, name) static int f_##id;
PAGE_FIELDS(X)
#undef X
#define X(id, cls, name, argc) static BsMethod *m_##id;
PAGE_METHODS(X)
#undef X
#define X(id, name) static BsClass *k_##id;
PAGE_CLASSES(X)
#undef X

enum { ROWS = ON_A_PAGE, PICTURES = 20, OWN_BUTTONS = 3, OWN_SONGS = 2, SOLO = 0 };  // OWN_SONGS: the tab, as in SelectLevelCategoryViewController.LevelCategory. | SOLO: of MainMenuViewController.MenuButton.
static struct {
    void *flow, *view, *tr, *title, *button, *words;  // button, words: what the others are copies of.
    void *invite_go, *browse;
    void *list_go, *field, *sort[3], *filter[3];      // Down, up, and the text between them.
    void *note, *retry, *retry_go, *close, *back, *back_go, *next, *next_go;
    struct { void *go, *title, *words, *cover, *cover_go, *button, *label; } row[ROWS];
} g_page;
struct shown { int card; char hash[41], level[38], title[290], words[600], label[16]; bool on, usable; const void *cover; };  // What a row says now.
static struct shown g_shown[ROWS];
static struct { int card; struct picture picture; } g_cover[PICTURES];
static struct {
    bool open, ok;         // ok: the keyboard's own button was pressed.
    int sort, filter, screen;
    char words[200], title[40], note[260];
    uint64_t due;          // When the next search begins: < and > can be pressed several times.
} g_find = { .sort = 3 };  // "Best match", as on Quest.
static void *g_flow;
static bool g_works, g_given;  // The game has everything that the page needs. | It is the right screen of the main menu.

static bool is_named(void *object, const char *want) {
    void *name = CALL(name_of, void *, (void *), object);
    const int n = (int)strlen(want);
    int i = 0;
    if (!name || BS_FIELD(int, name, 0x10) != n) return false;
    while (i < n && BS_FIELD(uint16_t, name, 0x14 + 2 * i) == (uint8_t)want[i]) i++;
    return i == n;
}
static void page_text(void *label, const char *text) { if (bs_alive(label)) CALL(text, void, (void *, void *), label, il2cpp_string_new(text)); }
static bool page_ready(void) {
    bool ok = field_ready();
#define X(id, cls, name) ok = ok && (f_##id = bs_field(cls, name)) >= 0;
    PAGE_FIELDS(X)
#undef X
#define X(id, cls, name, argc) ok = ok && (m_##id = bs_method(cls, name, argc));
    PAGE_METHODS(X)
#undef X
#define X(id, name) ok = ok && (k_##id = bs_class(name));
    PAGE_CLASSES(X)
#undef X
    return ok;
}

// ---------------------------------------------------------------- making it

enum { WIDE = 120, HIGH = 80 };  // A side screen. x counts from the middle, y down from the top.
static void at(void *tr, float x, float y, float w, float h) { put(tr, x, HIGH / 2 - y, w, h); }
static void *new_box(void *parent, void **go) {  // Holds what is shown and hidden together.
    *go = il2cpp_object_new(k_go);
    CALL(go_new, void, (void *, void *), *go, il2cpp_string_new("SongDownloader"));
    CALL(go_add, void *, (void *, void *), *go, type_object(k_rect));
    CALL(go_layer, void, (void *, int), *go, 5);
    void *tr = CALL(go_tr, void *, (void *), *go);
    CALL(tr_attach, void, (void *, void *, bool), tr, parent, false);
    const struct vec2 top = { 0.5f, 1 };  // From there, however high the page is.
    CALL(anchor_min, void, (void *, struct vec2), tr, top), CALL(anchor_max, void, (void *, struct vec2), tr, top), CALL(pivot, void, (void *, struct vec2), tr, top);
    CALL(position, void, (void *, struct vec2), tr, (struct vec2){ 0, 0 }), CALL(size, void, (void *, struct vec2), tr, (struct vec2){ WIDE, HIGH });
    return tr;
}
static void *new_words(void *box, float x, float y, float w, float h, float size, int align) {
    void *go, *tr = copy_of(g_page.words, box, &go), *tmp = within(tr, k_tmp);
    activate(go, true), at(tr, x, y, w, h);
    if (!tmp) return NULL;
    CALL(text_rich, void, (void *, bool), tmp, true), CALL(text_wrap, void, (void *, bool), tmp, false), CALL(text_fit, void, (void *, bool), tmp, false), CALL(text_cut, void, (void *, int), tmp, 1);  // Dots at the end.
    CALL(font_size, void, (void *, float), tmp, size), CALL(text_align, void, (void *, int), tmp, align), CALL(text_color, void, (void *, struct rgba), tmp, (struct rgba){ 1, 1, 1, 1 });
    return page_text(tmp, ""), tmp;
}
static void *page_button(void *box, const char *text, float x, float y, float w, float h, void **go, void **label) {
    void *own, *tmp = NULL, *button = new_button(g_page.button, box, text, 0, 0, w, h, go ? go : &own, &tmp);
    activate(go ? *go : own, true), at(CALL(go_tr, void *, (void *), go ? *go : own), x, y, w, h);
    if (tmp) CALL(text_wrap, void, (void *, bool), tmp, false), CALL(text_min, void, (void *, float), tmp, 2), CALL(text_max, void, (void *, float), tmp, 4), CALL(text_fit, void, (void *, bool), tmp, true);
    if (label) *label = tmp;
    return button;
}
// < value >, from a row of the game's settings.
static void new_picker(void *box, float x, float y, float w, void *part[3]) {
    void *all = CALL(all_of_type, void *, (void *), type_object(k_row)), *from = NULL, *go;
    for (int i = 0; all && i < BS_FIELD(int, all, 0x18); i++) {
        void *row = BS_FIELD(void *, all, 0x20 + 8 * (size_t)i);
        if (!bs_alive(row) || (from && !is_named(row, "AntialiasingLevel"))) continue;  // The one that Mod Settings has, or any.
        from = within(row, k_picker);
    }
    if (!from) { bs_log("NOT FOUND a row of the game's settings"); return; }
    void *tr = copy_of(from, box, &go), *picker = within(tr, k_picker);
    activate(go, true), at(tr, x, y, w, 7);
    if (!picker) return;
    part[0] = BS_FIELD(void *, picker, f_step_down), part[1] = BS_FIELD(void *, picker, f_step_up), part[2] = BS_FIELD(void *, picker, f_step_text);
    for (int i = 0; i < 2; i++) if (bs_alive(part[i])) CALL(usable, void, (void *, bool), part[i], true);
    if (bs_alive(part[2])) CALL(text_wrap, void, (void *, bool), part[2], false), CALL(text_min, void, (void *, float), part[2], 2), CALL(text_max, void, (void *, float), part[2], 3.6f), CALL(text_fit, void, (void *, bool), part[2], true);
}
static void show_part(void) {  // The button alone, or the list.
    activate(g_page.invite_go, !g_find.open), activate(g_page.list_go, g_find.open);
    if (!g_find.open) page_text(g_page.title, "BEATSAVER"), g_find.title[0] = 0;
    else if (g_page.field) write_field(g_page.field, g_find.words);
}
// A copy of the game's message window. The game makes new menus after some changes, then so does this.
static bool make_page(void *flow) {
    if (g_page.flow == flow && bs_alive(g_page.view)) return true;
    void *prompt = BS_FIELD(void *, flow, f_flow_prompt);
    if (!bs_alive(prompt)) { bs_log("NOT FOUND the window to copy"); return false; }
    void *parent = CALL(tr_parent, void *, (void *), CALL(comp_tr, void *, (void *), prompt));
    void *go = CALL(clone, void *, (void *, void *, bool), CALL(comp_go, void *, (void *), prompt), parent ? parent : CALL(comp_tr, void *, (void *), flow), false);
    activate(go, false);  // Nothing in it may start before it is complete.
    void *tr = CALL(go_tr, void *, (void *), go), *view = within(tr, k_prompt), *own = view ? BS_FIELD(void *, view, f_prompt_buttons) : NULL;
    if (!own || BS_FIELD(int, own, 0x18) != OWN_BUTTONS || !bs_alive(BS_FIELD(void *, view, f_prompt_text))) { bs_log("REFUSED: the copied window looks different"); return false; }
    memset(&g_page, 0, sizeof(g_page));
    g_page.flow = flow, g_page.view = view, g_page.tr = tr, g_page.title = BS_FIELD(void *, view, f_prompt_title), g_page.words = BS_FIELD(void *, view, f_prompt_text), g_page.button = BS_FIELD(void *, own, 0x20 + 8 * 1);
    CALL(prompt_init, void, (void *, void *, void *, void *, void *, void *, void *), view, il2cpp_string_new("BEATSAVER"), il2cpp_string_new(""), NULL, NULL, NULL, NULL);  // Its own buttons are hidden.
    void *box = new_box(tr, &g_page.invite_go);
    g_page.browse = page_button(box, "Browse songs", 0, 34, 46, 11, NULL, NULL);
    page_text(new_words(box, 0, 45, 110, 5, 3.4f, 514), "Find maps on BeatSaver and play them without a restart");
    // The game gives this to its own windows at start; without it the copy cannot be pointed at.
    void *had = CALL(raycaster, void *, (void *), prompt), *needs = CALL(raycaster, void *, (void *), view);
    if (had && needs) BS_SET(needs, f_physics, BS_FIELD(void *, had, f_physics));
    show_part();
    BS_KEEP(g_page);
    return true;
}
static void forget_rows(void) { memset(g_shown, 0, sizeof(g_shown)); for (int i = 0; i < ROWS; i++) g_shown[i].card = -1, activate(g_page.row[i].go, false); }
static void show_choices(void) { page_text(g_page.sort[2], find_sort(g_find.sort)), page_text(g_page.filter[2], find_filter(g_find.filter)); }
static bool make_list(void) {  // Only when it is opened: it has many parts.
    void *flat = flat_material(), *white = white_picture();
    if (bs_alive(g_page.list_go)) return true;
    if (!flat || !white) { bs_log("NOT FOUND what the list is made of"); return false; }
    void *box = new_box(g_page.tr, &g_page.list_go);
    activate(g_page.list_go, false);
    for (int i = 0; i < ROWS; i++) {
        const float y = 26.6f + 9.6f * (float)i;
        void *row = new_box(box, &g_page.row[i].go), *back_go, *back = new_image(row, flat, "Back", &back_go);
        CALL(sprite, void, (void *, void *), back, white), CALL(tint, void, (void *, struct rgba), back, (struct rgba){ 0, 0, 0, 0.5f });
        at(CALL(go_tr, void *, (void *), back_go), 0, y, 110, 9);
        g_page.row[i].cover = new_image(row, flat, "Cover", &g_page.row[i].cover_go);
        activate(g_page.row[i].cover_go, false), at(CALL(go_tr, void *, (void *), g_page.row[i].cover_go), -50.5f, y, 8.4f, 8.4f);
        g_page.row[i].title = new_words(row, -6.5f, y - 1.9f, 77, 4.6f, 3.8f, 513);
        g_page.row[i].words = new_words(row, -6.5f, y + 2.3f, 77, 3.6f, 2.8f, 513);
        if (g_page.row[i].words) CALL(text_min, void, (void *, float), g_page.row[i].words, 2), CALL(text_max, void, (void *, float), g_page.row[i].words, 2.8f), CALL(text_fit, void, (void *, bool), g_page.row[i].words, true);  // Why it failed can be long.
        g_page.row[i].button = page_button(row, "Download", 43.5f, y, 21, 7, NULL, &g_page.row[i].label);
    }
    g_page.note = new_words(box, 0, 42, 108, 6, 4, 514);
    g_page.retry = page_button(box, "Try again", 0, 52, 30, 8, &g_page.retry_go, NULL);
    g_page.back = page_button(box, "Previous", -43.5f, 75, 23, 6.6f, &g_page.back_go, NULL);
    g_page.close = page_button(box, "Close", 0, 75, 23, 6.6f, NULL, NULL);
    g_page.next = page_button(box, "Next", 43.5f, 75, 23, 6.6f, &g_page.next_go, NULL);
    new_picker(box, 4.5f, 15, 32, g_page.sort), new_picker(box, 38.5f, 15, 32, g_page.filter);
    g_page.field = new_field(box, "Search", 60, -34, HIGH / 2 - 15, 41, 8, 34, NULL);  // The last one, so that its keyboard is in front. That comes in the middle of the page.
    if (!g_page.field) bs_log("NOT FOUND a text field of the game: no search by words");
    BS_KEEP(g_page);
    forget_rows(), show_choices(), g_find.title[0] = g_find.note[0] = 0;
    activate(g_page.retry_go, false), activate(g_page.back_go, false), activate(g_page.next_go, false);
    return true;
}

// ---------------------------------------------------------------- what it shows

#define CHOICES "song-downloader.txt"
static void load_choices(void) {
    char text[64], *filter;
    if (!ORB_HAS(option_read) || !orb->option_read(CHOICES, text, sizeof(text)) || strncmp(text, "sort ", 5)) return;
    const int sort = text[5] - '0', which = (filter = strstr(text, "filter ")) ? filter[7] - '0' : 0;
    if (find_sort(sort)) g_find.sort = sort;
    if (find_filter(which)) g_find.filter = which;
}
static void save_choices(void) {
    char text[64];
    snprintf(text, sizeof(text), "sort %d\nfilter %d\n", g_find.sort, g_find.filter);
    if (ORB_HAS(option_write)) orb->option_write(CHOICES, text);
}
static void forget_covers(void) { for (int i = 0; i < PICTURES; i++) g_cover[i].card = -1; }
static void search_now(void) {
    g_find.due = 0, g_find.screen = 0;
    forget_covers(), forget_rows();
    find_start(g_find.words, g_find.sort, g_find.filter, g_live->works());
}
static void close_list(void) {
    if (!g_find.open) return;
    g_find.open = false, g_find.due = 0;
    find_end(), forget_covers(), show_part();
}
static void open_list(void) {
    if (!make_list()) return;
    g_find.open = true, show_part(), search_now();
}
static const void *cover_of(int card) {
    for (int i = 0; i < PICTURES; i++) if (g_cover[i].card == card && bs_alive(g_cover[i].picture.sprite)) return g_cover[i].picture.sprite;
    return NULL;
}
static void take_cover(void) {  // One in each frame. The picture that is farthest away from the page is painted over.
    static uint32_t pixels[COVER * COVER];
    const int middle = g_find.screen * ROWS + ROWS / 2;
    int card, to = 0;
    if (!find_cover(&card, pixels)) return;
    for (int i = 0, most = -1; i < PICTURES; i++) {
        const int far = g_cover[i].card < 0 ? 1 << 20 : abs(g_cover[i].card - middle);
        if (far > most) most = far, to = i;
    }
    struct picture *p = &g_cover[to].picture;
    if (g_cover[to].card >= 0) find_forget(g_cover[to].card);
    g_cover[to].card = card;
    if (!bs_alive(p->sprite) || !bs_alive(p->texture)) { forget_picture(p), picture_from_pixels(p, pixels, COVER, COVER); return; }
    void *colors = il2cpp_array_new(k_pixel, COVER * COVER);
    if (!colors) return;
    memcpy(&BS_FIELD(uint32_t, colors, 0x20), pixels, sizeof(pixels));
    CALL(tex_pixels, void, (void *, void *), p->texture, colors), CALL(tex_apply, void, (void *), p->texture);
}
// The words on the button, and what is below the title when that is not what BeatSaver says.
static bool describe_row(const struct find_card *card, char label[16], char words[600]) {  // Whether the button can be pressed.
    struct map_state s;
    const bool asked = engine_state(card->hash, &s) && s.step != STEP_NONE;
    const char *level = asked && s.step == STEP_SAVED ? s.level : card->level;
    if (level[0] && g_live->has(level)) return strcpy(label, "Play"), true;
    if (asked && s.step == STEP_FAILED) return strcpy(label, "Failed"), snprintf(words, 600, "<color=#FF8C8C>%s</color>", s.why), s.again;
    if (level[0] && late(level)) return strcpy(label, "Installed"), strcpy(words, "The game shows it after its next start"), false;
    if (level[0] && !asked) return strcpy(label, "Installed"), false;  // The game leaves it out, such as one that needs a mod.
    if (!asked) return strcpy(label, "Download"), true;
    if (s.step == STEP_LOADING && s.percent >= 0) snprintf(label, 16, "%d%%", s.percent);
    else strcpy(label, s.step == STEP_WAITING ? "Waiting" : s.step == STEP_CONVERTING ? "Preparing" : "Loading");
    return false;
}
static void show_row(int i, int number) {
    struct shown *now = &g_shown[i];
    struct find_card card;
    char label[16], title[sizeof(now->title)], words[600];
    const bool there = find_nth(number, &card);
    if (now->on != there) activate(g_page.row[i].go, now->on = there);
    if (!there) { now->card = -1; return; }
    snprintf(title, sizeof(title), card.ranked ? "<color=#FFAD00>%s</color>" : "%s", card.title), memcpy(words, card.words, sizeof(words));
    const bool usable = describe_row(&card, label, words), other = now->card != number;
    now->card = number, memcpy(now->hash, card.hash, sizeof(now->hash)), memcpy(now->level, card.level, sizeof(now->level));
    if (other || strcmp(now->title, title)) page_text(g_page.row[i].title, title), strcpy(now->title, title);
    if (other || strcmp(now->words, words)) page_text(g_page.row[i].words, words), strcpy(now->words, words);
    if (other || strcmp(now->label, label)) page_text(g_page.row[i].label, label), strcpy(now->label, label);
    if (other || now->usable != usable) CALL(usable, void, (void *, bool), g_page.row[i].button, now->usable = usable);
    const void *cover = cover_of(number);
    if (other || now->cover != cover) {
        if (cover) CALL(sprite, void, (void *, const void *), g_page.row[i].cover, cover);
        activate(g_page.row[i].cover_go, cover), now->cover = cover;
    }
}
static void show_results(void) {
    struct find_state s;
    find_now(&s);
    while (g_find.screen && g_find.screen * ROWS >= s.cards && !s.busy && !s.more) g_find.screen--;
    const int first = g_find.screen * ROWS;
    if (s.more && !s.busy && !s.why[0] && first + 2 * ROWS > s.cards) find_more(), s.busy = true;  // Before they are needed.
    find_first(first);
    for (int i = 0; i < ROWS; i++) show_row(i, first + i);
    const bool nothing = first >= s.cards;
    const char *note = !nothing ? "" : s.why[0] ? s.why : s.busy ? "Searching..." : "No maps found";
    char title[40] = "BEATSAVER";
    if (g_find.screen) snprintf(title, sizeof(title), "BEATSAVER   PAGE %d", g_find.screen + 1);
    if (strcmp(note, g_find.note)) page_text(g_page.note, note), snprintf(g_find.note, sizeof(g_find.note), "%s", note);
    if (strcmp(title, g_find.title)) page_text(g_page.title, title), strcpy(g_find.title, title);
    activate(g_page.retry_go, nothing && s.why[0]), activate(g_page.back_go, g_find.screen > 0), activate(g_page.next_go, first + ROWS < s.cards || (s.more && !nothing));
}
static void read_words(uint64_t time) {  // A search begins when the keyboard is closed, not with every letter as on Quest: BeatSaver would be asked for each of them.
    char words[sizeof(g_find.words)];
    if (!bs_alive(g_page.field)) return;
    read_field(g_page.field, words, sizeof(words));
    if (field_is_open(g_page.field) && !g_find.ok) return;
    g_find.ok = false;
    if (strcmp(words, g_find.words)) strcpy(g_find.words, words), g_find.due = time;
}
static void show_page(void *flow, bool on, int animation) {
    g_given = on && make_page(flow);
    CALL(set_right, void, (void *, void *, int), flow, g_given ? g_page.view : NULL, animation);
}
// The page fades out when another menu opens. Solo puts its leaderboard there before that is done: then the game forgets the page, which stays under the leaderboard. Its own main menu has nothing on the right.
static void leave_screen(uint64_t time) {
    static uint64_t left;  // When the main menu was left.
    if (!bs_alive(g_flow) || !bs_alive(g_page.view)) return;
    void *menu = BS_FIELD(void *, g_flow, f_flow_menu), *screens = BS_FIELD(void *, g_flow, f_screens), *right = bs_alive(screens) ? BS_FIELD(void *, screens, f_right_screen) : NULL;
    void *there = bs_alive(right) ? BS_FIELD(void *, right, f_on_screen) : NULL, *go = CALL(comp_go, void *, (void *), g_page.view);
    if (bs_alive(menu) && BS_FIELD(bool, menu, f_view_on)) {
        left = 0;
        if (there == g_page.view && BS_FIELD(bool, g_page.view, f_view_on) && !CALL(is_on, bool, (void *), go)) activate(go, true);
        return;
    }
    if (!left) left = time;
    const bool taken = bs_alive(there) && there != g_page.view;
    if ((taken || time - left > 1000000) && CALL(is_on, bool, (void *), go)) activate(go, false);
}
static void page_frame(bool wanted) {
    static uint64_t next;
    const uint64_t time = sceKernelGetProcessTime();
    if (!g_works) return;
    leave_screen(time);
    if (wanted != g_given && bs_alive(g_flow)) {  // It was switched on or off in Mod Settings, left of the main menu.
        void *menu = BS_FIELD(void *, g_flow, f_flow_menu);
        if (!bs_alive(menu) || !BS_FIELD(bool, menu, f_view_on)) return;
        if (!wanted) close_list();
        show_page(g_flow, wanted, 0);
        if (wanted && !g_given) g_works = false;  // Not again in each frame.
    }
    if (!g_find.open || !g_given || !bs_alive(g_page.view) || !BS_FIELD(bool, g_page.view, f_view_on)) return;
    if (!bs_alive(g_page.list_go)) { if (make_list()) show_part(); else close_list(); return; }  // The game has made its menus again.
    take_cover();
    if (time < next) return;
    next = time + 100000;
    read_words(time);
    if (g_find.due && time >= g_find.due) search_now();
    show_results();
}

// ---------------------------------------------------------------- what is pressed

static void play(const char *id) {  // As SongDownloader does it: Solo is told where to begin, and opened.
    void *model = BS_FIELD(void *, g_flow, f_flow_model), *solo = BS_FIELD(void *, g_flow, f_flow_solo), *menu = BS_FIELD(void *, g_flow, f_flow_menu), *name = il2cpp_string_new(id);
    void *level = model ? CALL(level_of, void *, (void *, void *), model, name) : NULL, *pack = level ? CALL(pack_of, void *, (void *, void *), model, name) : NULL;
    if (!level || !bs_alive(solo) || !bs_alive(menu)) { bs_log("%s can't be opened", id); return; }
    void *state = il2cpp_object_new(k_state);
    BS_FIELD(bool, state, f_state_category) = true, BS_FIELD(int, state, f_state_category + 4) = OWN_SONGS;  // A Nullable: whether there is one, and which.
    BS_SET(state, f_state_level, level);
    if (pack) BS_SET(state, f_state_pack, pack);
    CALL(solo_setup, void, (void *, void *), solo, state);
    CALL(menu_button, void, (void *, int), menu, SOLO);
}
static void step_choice(int *choice, int direction, const char *(*name)(int)) {
    int count = 0;
    while (name(count)) count++;
    *choice = (*choice + direction + count) % count;
    g_find.due = sceKernelGetProcessTime() + 600000;
    show_choices(), save_choices();
}
static void page_clicked(void *button) {
    if (!g_given || !bs_alive(g_page.view)) return;
    if (button == g_page.browse) { open_list(); return; }
    if (!g_find.open) return;
    if (button == g_page.close) close_list();
    else if (button == g_page.back && g_find.screen) g_find.screen--, show_results();
    else if (button == g_page.next) g_find.screen++, show_results();
    else if (button == g_page.retry) find_more(), show_results();
    for (int i = 0; i < 2; i++) {
        if (button == g_page.sort[i]) step_choice(&g_find.sort, i ? 1 : -1, find_sort);
        if (button == g_page.filter[i]) step_choice(&g_find.filter, i ? 1 : -1, find_filter);
    }
    for (int i = 0; i < ROWS; i++) {
        const struct shown *row = &g_shown[i];
        if (button != g_page.row[i].button || !row->on || !row->usable) continue;
        struct map_state s;
        const char *level = row->level[0] ? row->level : engine_state(row->hash, &s) && s.step == STEP_SAVED ? s.level : "";
        if (level[0] && g_live->has(level)) play(level);
        else if (!engine_want(row->hash, g_live->works())) bs_log("%s can't be asked for now", row->hash);
        else show_results();
        return;
    }
}

static void (*o_flow)(void *, bool, bool, bool, BsMethod *), (*o_change)(void *, void *, void *, int, BsMethod *), (*o_click)(void *, void *, BsMethod *), (*o_enter)(void *, BsMethod *);
static void hk_flow(void *self, bool first, bool added, bool enabling, BsMethod *method) {
    o_flow(self, first, added, enabling, method);
    if (!first || !g_works) return;
    g_flow = self, BS_KEEP(g_flow);
    if ((g_given = orb_on(&page) && make_page(self))) BS_SET(self, f_right, g_page.view);
}
static void hk_change(void *self, void *from, void *to, int animation, BsMethod *method) {  // The game empties the side screens here, so the page is put back for the main menu.
    o_change(self, from, to, animation, method);
    if (g_works && to && to == BS_FIELD(void *, self, f_flow_menu) && orb_on(&page)) show_page(self, true, animation);
}
static void hk_click(void *self, void *event, BsMethod *method) {
    o_click(self, event, method);
    if (bs_alive(self)) page_clicked(self);
}
static int f_chosen;
static void hk_enter(void *self, BsMethod *method) {  // The keyboard's own OK.
    if (g_find.open && BS_FIELD(void *, self, f_chosen) == g_page.field) g_find.ok = true;
    o_enter(self, method);
}
static bool page_start(void) {
    if (!page_ready() || (f_chosen = bs_field("UIKeyboardManager", "_selectedInput")) < 0) return false;
    load_choices(), forget_covers();
    return g_works = bs_hook(FLOW, "DidActivate", 3, (void *)hk_flow, (void **)&o_flow) && bs_hook(FLOW, "TopViewControllerWillChange", 3, (void *)hk_change, (void **)&o_change)
        && bs_hook("UnityEngine.UI.Button", "OnPointerClick", 1, (void *)hk_click, (void **)&o_click) && bs_hook("UIKeyboardManager", "HandleKeyboardOkButton", 0, (void *)hk_enter, (void **)&o_enter);
}
