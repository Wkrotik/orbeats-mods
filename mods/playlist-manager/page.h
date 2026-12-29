// The "+" next to a song, the covers of the playlists it is in, and the page with all playlists. Where PlaylistManager has them on Quest
// (src/shortcuts.cpp); its own pages are made with BSML, which has no license, so this one is new.
// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "lists.h"

#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wc23-extensions"
static const uint8_t g_own_cover[] = {
#embed "../../pictures/playlist-manager.png"
};
#pragma clang diagnostic pop

enum { PER_PAGE = 7, SHOWN_COVERS = 4 };
static struct {
    void *view;                         // The song page it was made for.
    void *plus, *plus_go;
    struct { void *image, *go; } cover[SHOWN_COVERS];
    void *panel, *panel_tr, *close, *create, *create_go, *more, *more_go;
    struct { void *image, *image_go, *text, *text_go, *name, *name_go, *flip, *flip_go, *flip_text, *drop, *drop_go, *drop_text; } row[PER_PAGE];
    void *close_text, *create_text;
    void *field, *field_go, *words, *words_go;  // For a new name.
    int page, sure, naming;             // sure: which list a second press deletes, naming: which one gets a new name, or -1.
    bool open;
} g_page;

static void *cover_of(struct list *l) {  // Its own one, or the one for all without.
    static struct picture none;
    return bs_alive(l->cover.sprite) ? l->cover.sprite : picture_of(&none, g_own_cover, sizeof(g_own_cover));
}
static void write_on(void *label, const char *text) { if (bs_alive(label)) CALL(text, void, (void *, void *), label, il2cpp_string_new(text)); }
static void *page_button(void *from, void *parent, const char *text, float x, float y, float w, float h, void **go, void **label) {
    void *tmp = NULL, *own, *button = new_button(from, parent, text, x, y, w, h, go ? go : &own, &tmp);
    activate(go ? *go : own, true);  // The one it is a copy of can be hidden.
    if (tmp) {
        CALL(text_wrap, void, (void *, bool), tmp, false);
        CALL(text_min, void, (void *, float), tmp, 1.8f), CALL(text_max, void, (void *, float), tmp, 3.4f), CALL(text_fit, void, (void *, bool), tmp, true);
    }
    if (label) *label = tmp;
    return button;
}
// The game's own text field, with the keyboard it uses everywhere. After BeatSaberMarkupLanguage's "text-field".
#define FIELD "HMUI.InputFieldView"
#define KEYS "UIKeyboardManager"
static struct {
    void *from;                         // What the field is a copy of. NULL: names can't be changed here.
    int global, limit, upper, offset, hint, chosen;
    BsMethod *read, *write;
} g_name;
static void find_field(void) {
    static bool known, usable;
    if (!known) {
        known = true;
        usable = (g_name.global = bs_field(FIELD, "_useGlobalKeyboard")) >= 0 && (g_name.limit = bs_field(FIELD, "_textLengthLimit")) >= 0 && (g_name.upper = bs_field(FIELD, "_useUppercase")) >= 0
            && (g_name.offset = bs_field(FIELD, "_keyboardPositionOffset")) >= 0 && (g_name.hint = bs_field(FIELD, "_placeholderText")) >= 0 && (g_name.read = bs_method(FIELD, "get_text", 0)) && (g_name.write = bs_method(FIELD, "set_text", 1));
    }
    if (!usable || bs_alive(g_name.from)) return;
    g_name.from = NULL;
    static const char *const where[2][2] = { { "EnterPlayerGuestNameViewController", "_nameInputFieldView" }, { "LevelSearchViewController", "_searchTextInputFieldView" } };
    for (int k = 0; k < 2 && !g_name.from; k++) {
        BsClass *owner = bs_class(where[k][0]);
        const int at = owner ? bs_field(where[k][0], where[k][1]) : -1;
        void *all = at >= 0 ? CALL(all_of_type, void *, (void *), type_object(owner)) : NULL;
        for (int i = 0; all && !g_name.from && i < BS_FIELD(int, all, 0x18); i++) {
            void *field = BS_FIELD(void *, BS_FIELD(void *, all, 0x20 + 8 * (size_t)i), at);
            if (bs_alive(field)) g_name.from = field, BS_KEEP(g_name.from);
        }
    }
    if (!g_name.from) bs_log("NOT FOUND a text field of the game: playlists can't be renamed here");
}
static void make_field(void *tr, void *author) {
    void *copy = copy_of(g_name.from, tr, &g_page.field_go), *field = g_page.field = within(copy, bs_class(FIELD));
    activate(g_page.field_go, false);
    put(copy, 0, 14, 60, 8);
    void *words = copy_of(author, tr, &g_page.words_go), *tmp = g_page.words = within(words, k_tmp);
    activate(g_page.words_go, false);
    put(words, 0, 22, 60, 6);
    if (tmp) CALL(text_wrap, void, (void *, bool), tmp, false), CALL(text_align, void, (void *, int), tmp, 514), CALL(text_color, void, (void *, struct rgba), tmp, (struct rgba){ 1, 1, 1, 1 });
    if (!field) return;
    BS_FIELD(bool, field, g_name.global) = true, BS_FIELD(bool, field, g_name.upper) = false, BS_FIELD(int, field, g_name.limit) = 40;
    BS_FIELD(struct vec3, field, g_name.offset) = (struct vec3){ 0, 0, 0 };
    void *hint = BS_FIELD(void *, field, g_name.hint), *label = bs_alive(hint) ? within(CALL(go_tr, void *, (void *), hint), k_tmp) : NULL;
    write_on(label, "Name of the playlist");
}
static bool make_page(void *view, void *practice, void *author) {
    if (g_page.view == view && bs_alive(g_page.panel)) return true;
    void *flat = flat_material();
    find_field();
    if (!bs_alive(practice) || !bs_alive(author) || !flat) return false;
    memset(&g_page, 0, sizeof(g_page));
    g_page.view = view, g_page.sure = g_page.naming = -1;
    void *page = CALL(comp_tr, void *, (void *), view);
    // Left of Practice. Quest has it on the right, where the PS4 has no room: what is more than 35 from the middle can't be pressed.
    g_page.plus = page_button(practice, page, "+", -31, -20.5f, 7, 7, &g_page.plus_go, NULL);
    for (int i = 0; i < SHOWN_COVERS; i++) {
        g_page.cover[i].image = new_image(page, flat, "Playlist", &g_page.cover[i].go);
        activate(g_page.cover[i].go, false);
        put(CALL(go_tr, void *, (void *), g_page.cover[i].go), 38.5f, 3.5f + 7 * (float)i, 6, 6);
    }

    void *back = new_image(page, flat, "PlaylistManagerPage", &g_page.panel);
    activate(g_page.panel, false);
    panel_look(back);
    void *tr = g_page.panel_tr = CALL(go_tr, void *, (void *), g_page.panel);
    put(tr, 0, 0, 72, 56);  // Just covers the song. Its buttons have to stay inside.
    for (int i = 0; i < PER_PAGE; i++) {
        const float y = 22.5f - 6.2f * (float)i;
        g_page.row[i].image = new_image(tr, flat, "Cover", &g_page.row[i].image_go);
        put(CALL(go_tr, void *, (void *), g_page.row[i].image_go), -31, y, 5.6f, 5.6f);
        void *words = copy_of(author, tr, &g_page.row[i].text_go), *tmp = g_page.row[i].text = within(words, k_tmp);
        put(words, g_name.from ? -15 : -9.5f, y, g_name.from ? 24 : 35, 6);
        if (tmp) {
            CALL(text_rich, void, (void *, bool), tmp, true), CALL(text_wrap, void, (void *, bool), tmp, false);
            CALL(text_align, void, (void *, int), tmp, 513);  // Left, in the middle of its height.
            CALL(text_min, void, (void *, float), tmp, 2), CALL(text_max, void, (void *, float), tmp, 3.4f), CALL(text_fit, void, (void *, bool), tmp, true);
            CALL(text_cut, void, (void *, int), tmp, 1), CALL(text_color, void, (void *, struct rgba), tmp, (struct rgba){ 1, 1, 1, 1 });
        }
        if (g_name.from) g_page.row[i].name = page_button(practice, tr, "Rename", 3.5f, y, 11.5f, 5.4f, &g_page.row[i].name_go, NULL);
        g_page.row[i].flip = page_button(practice, tr, "Add", 15.5f, y, 11.5f, 5.4f, &g_page.row[i].flip_go, &g_page.row[i].flip_text);
        g_page.row[i].drop = page_button(practice, tr, "Delete", 28, y, 12, 5.4f, &g_page.row[i].drop_go, &g_page.row[i].drop_text);
    }
    g_page.close = page_button(practice, tr, "Close", -23.5f, -23, 20, 6.4f, NULL, &g_page.close_text);
    g_page.create = page_button(practice, tr, "New playlist", 0, -23, 25, 6.4f, &g_page.create_go, &g_page.create_text);
    g_page.more = page_button(practice, tr, "More", 23.5f, -23, 20, 6.4f, &g_page.more_go, NULL);
    if (g_name.from) make_field(tr, author);
    BS_KEEP(g_page);
    return true;
}
static void show_covers(int song) {
    int n = 0;
    for (int i = 0; i < g_lists && n < SHOWN_COVERS; i++) {
        void *cover = has_song(&g_list[i], song) ? cover_of(&g_list[i]) : NULL;
        if (cover) CALL(sprite, void, (void *, void *), g_page.cover[n].image, cover), activate(g_page.cover[n++].go, true);
    }
    while (n < SHOWN_COVERS) activate(g_page.cover[n++].go, false);
}
static void plain(char *out, size_t room, const char *text) {  // TextMeshPro would read <b> and so on. No tag can start with a "<" that has nothing behind it.
    size_t n = 0;
    for (; *text && n + 6 < room; text++) { out[n++] = *text; if (*text == '<') memcpy(out + n, "\u200B", 3), n += 3; }
    out[n] = 0;
}
static void fill_page(int song) {
    const int first = g_page.page * PER_PAGE;
    const bool naming = g_page.naming >= 0;
    activate(g_page.field_go, naming), activate(g_page.words_go, naming);
    write_on(g_page.close_text, naming ? "Cancel" : "Close"), write_on(g_page.create_text, naming ? "Save" : "New playlist");
    for (int i = 0; i < PER_PAGE; i++) {
        struct list *l = !naming && first + i < g_lists ? &g_list[first + i] : NULL;
        activate(g_page.row[i].image_go, l), activate(g_page.row[i].text_go, l), activate(g_page.row[i].name_go, l), activate(g_page.row[i].flip_go, l), activate(g_page.row[i].drop_go, l);
        if (!l) continue;
        char title[2 * MOST_TITLE], text[2 * MOST_TITLE + 120], missing[40] = "";
        void *cover = cover_of(l);
        if (l->missing) snprintf(missing, sizeof(missing), ", %d not on this PS4", l->missing);
        plain(title, sizeof(title), l->title);
        snprintf(text, sizeof(text), "%s\n<size=75%%><color=#A8A8B4>%d %s%s</color></size>", title, l->rows, l->rows == 1 ? "song" : "songs", missing);
        if (cover) CALL(sprite, void, (void *, void *), g_page.row[i].image, cover);
        write_on(g_page.row[i].text, text);
        write_on(g_page.row[i].flip_text, has_song(l, song) ? "Remove" : "Add");
        write_on(g_page.row[i].drop_text, g_page.sure == first + i ? "Sure?" : "Delete");
    }
    activate(g_page.more_go, !naming && g_lists > PER_PAGE), activate(g_page.create_go, naming || g_lists < MOST_LISTS);
}
static void close_page(void) { g_page.open = false, g_page.sure = g_page.naming = -1, activate(g_page.panel, false); }
static void open_page(int song) {
    g_page.open = true, g_page.page = 0, g_page.sure = g_page.naming = -1;
    fill_page(song);
    CALL(tr_last, void, (void *), g_page.panel_tr);
    activate(g_page.panel, true);
}
