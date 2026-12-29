// The bar below the song list, its two lists of choices, and the four extra buttons beside the scroll bar. Where BetterSongList has them on Quest
// (assets/MainUI.bsml, src/Patches/UI/ScrollEnhancement.cpp); its dropdowns are plain buttons here. The pictures are ours.
// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "orbeats_panel.h"

#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wc23-extensions"
static const uint8_t g_arrow_png[] = {
#embed "arrow.png"
};
static const uint8_t g_fast_png[] = {
#embed "fast.png"
};
static const uint8_t g_end_png[] = {
#embed "end.png"
};
static const uint8_t g_dice_png[] = {
#embed "dice.png"
};
#pragma clang diagnostic pop

struct button { void *button, *go, *label, *image_tr; };
enum { MOST_CHOICES = 10, CLOSED = 0, OF_SORT = 1, OF_FILTER = 2 };
static struct {
    void *page;                          // The transform they are on.
    struct button sort, way, filter, dice, choice[MOST_CHOICES];
    void *panel, *panel_tr;
    int open;
} g_bar;
static struct { void *table; struct button button[4]; } g_scroll;  // Faster up, to the top, to the end, faster down.

static void write_on(void *label, const char *text) { if (bs_alive(label)) CALL(text, void, (void *, void *), label, il2cpp_string_new(text)); }
static void turn(void *tr, float degrees) { CALL(tr_turn, void, (void *, struct vec3), tr, (struct vec3){ 0, 0, degrees }); }
static struct button text_button(void *from, void *parent, float x, float y, float w, float h) {
    struct button b = { 0 };
    b.button = new_button(from, parent, "", x, y, w, h, &b.go, &b.label);
    if (b.label) {
        CALL(text_wrap, void, (void *, bool), b.label, false);
        CALL(text_min, void, (void *, float), b.label, 1.8f);
        CALL(text_max, void, (void *, float), b.label, 3.4f);
        CALL(text_fit, void, (void *, bool), b.label, true);
    }
    return b;
}
static struct button picture_button(void *from, void *parent, void *flat, float x, float y, struct picture *picture, const uint8_t *png, size_t size) {
    struct button b = text_button(from, parent, x, y, 7, 6);
    void *image_go, *image = new_image(CALL(go_tr, void *, (void *), b.go), flat, "Picture", &image_go), *sprite = picture_of(picture, png, size);
    if (sprite) CALL(sprite, void, (void *, void *), image, sprite);
    b.image_tr = CALL(go_tr, void *, (void *), image_go);
    put(b.image_tr, 0, 0, 4, 4);
    return b;
}
static bool make_bar(void *page, void *practice) {
    static struct picture arrow, dice;
    void *flat = flat_material();
    if (!bs_alive(practice) || !flat) return false;
    memset(&g_bar, 0, sizeof(g_bar));
    g_bar.page = page;
    g_bar.sort = text_button(practice, page, -55, -39, 34, 6);
    g_bar.way = picture_button(practice, page, flat, -34, -39, &arrow, g_arrow_png, sizeof(g_arrow_png));
    g_bar.filter = text_button(practice, page, -14, -39, 30, 6);
    g_bar.dice = picture_button(practice, page, flat, 6, -39, &dice, g_dice_png, sizeof(g_dice_png));
    void *back = new_image(page, flat, "BetterSongListChoices", &g_bar.panel);
    activate(g_bar.panel, false);
    panel_look(back);
    g_bar.panel_tr = CALL(go_tr, void *, (void *), g_bar.panel);
    put(g_bar.panel_tr, -36, -11, 74, 49);
    for (int i = 0; i < MOST_CHOICES; i++) g_bar.choice[i] = text_button(practice, g_bar.panel_tr, i % 2 ? 18 : -18, 18 - 9 * (float)(i / 2), 34, 7.5f);
    activate(g_bar.sort.go, true), activate(g_bar.way.go, true), activate(g_bar.filter.go, true), activate(g_bar.dice.go, true);
    BS_KEEP(g_bar);
    return true;
}
static void close_choices(void) { g_bar.open = CLOSED, activate(g_bar.panel, false); }
static void open_choices(int which, const char *const *names, int count, int now) {
    char text[80];
    if (g_bar.open == which) { close_choices(); return; }
    g_bar.open = which;
    for (int i = 0; i < MOST_CHOICES; i++) {
        activate(g_bar.choice[i].go, i < count);
        if (i >= count) continue;
        snprintf(text, sizeof(text), i == now ? "<color=#4FC3FF>%s</color>" : "%s", names[i]);
        write_on(g_bar.choice[i].label, text);
    }
    CALL(tr_last, void, (void *), g_bar.panel_tr);
    activate(g_bar.panel, true);
}

static struct vec2 vector(BsMethod *m, void *tr) { return BS_CODE(m, struct vec2, void *)(tr, m); }
static void place(BsMethod *m, void *tr, float x, float y) { BS_CODE(m, void, void *, struct vec2)(tr, (struct vec2){ x, y }, m); }
// Copies of the arrow above the scroll bar. The list gives them a little room, once for each table.
static bool make_scroll(void *table, void *cells, void *up) {
    static struct picture fast, end;
    static const struct { float down, degrees; } at[4] = { { 0, 0 }, { 0.09f, 0 }, { 0.77f, 180 }, { 0.86f, 180 } };
    void *bar = CALL(tr_parent, void *, (void *), CALL(comp_tr, void *, (void *), up)), *holder = CALL(tr_parent, void *, (void *), CALL(comp_tr, void *, (void *), cells));
    void *outer = bs_alive(holder) ? CALL(tr_parent, void *, (void *), holder) : NULL, *list = bs_alive(bar) ? CALL(tr_parent, void *, (void *), bar) : NULL, *page = bs_alive(list) ? CALL(tr_parent, void *, (void *), list) : NULL;
    if (!bs_alive(outer) || !bs_alive(page)) return false;
    memset(&g_scroll, 0, sizeof(g_scroll));
    g_scroll.table = table;
    struct vec2 v = vector(m_get_size, outer);
    place(m_size, outer, v.x + 4, v.y);
    v = vector(m_get_anchor_min, holder), place(m_anchor_min, holder, v.x + 0.02f, v.y);
    v = vector(m_get_size, holder), place(m_size, holder, v.x - 2, v.y);
    v = vector(m_get_anchor_min, bar), place(m_anchor_min, bar, v.x - 0.04f, v.y);
    v = vector(m_get_anchor_max, bar), place(m_anchor_max, bar, v.x - 0.04f, v.y);
    for (int i = 0; i < 4; i++) {
        struct button *b = &g_scroll.button[i];
        const bool far = i == 1 || i == 2;
        void *tr = copy_of(up, page, &b->go), *image = within(tr, k_image), *sprite = far ? picture_of(&end, g_end_png, sizeof(g_end_png)) : picture_of(&fast, g_fast_png, sizeof(g_fast_png));
        place(m_anchor_min, tr, 0.92f, 0.893f - at[i].down), place(m_anchor_max, tr, 0.96f, 0.953f - at[i].down);
        b->button = within(tr, k_button);
        if (b->button) CALL(interactable, void, (void *, bool), b->button, true);
        if (!image) continue;
        if (sprite) CALL(sprite, void, (void *, void *), image, sprite);
        void *image_tr = CALL(comp_tr, void *, (void *), image);
        place(m_offset_max, image_tr, 0, 0), place(m_offset_min, image_tr, -2.5f, -2.5f);
        turn(image_tr, at[i].degrees);
    }
    BS_KEEP(g_scroll);
    return true;
}
