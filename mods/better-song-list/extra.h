// A second row below the numbers of a song: pp and stars, note jump speed, and the age of the map. After src/Patches/UI/ExtraLevelParams.cpp and
// src/Utils/PPUtils.cpp of BetterSongList. Stars and pp are of the day the song was installed.
// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "controls.h"
#include "order.h"

static float part_of_pp(float accuracy) {
    static const float curve[][2] = { { 0, 0 }, { 0.6f, 0.25f }, { 0.65f, 0.29f }, { 0.7f, 0.34f }, { 0.75f, 0.40f }, { 0.8f, 0.47f }, { 0.825f, 0.51f }, { 0.85f, 0.57f }, { 0.875f, 0.655f }, { 0.9f, 0.75f }, { 0.91f, 0.79f },
        { 0.92f, 0.835f }, { 0.93f, 0.885f }, { 0.94f, 0.94f }, { 0.95f, 1 }, { 0.955f, 1.045f }, { 0.96f, 1.11f }, { 0.965f, 1.2f }, { 0.97f, 1.31f }, { 0.9725f, 1.37f }, { 0.975f, 1.45f }, { 0.9775f, 1.57f },
        { 0.98f, 1.71f }, { 0.9825f, 1.88f }, { 0.985f, 2.1f }, { 0.9875f, 2.38f }, { 0.99f, 2.73f }, { 0.9925f, 3.17f }, { 0.995f, 3.76f }, { 0.9975f, 4.7f }, { 0.999f, 5.8f }, { 1, 7 } };
    size_t i = 1;
    while (i < sizeof(curve) / sizeof(*curve) - 1 && curve[i][0] < accuracy) i++;
    return curve[i - 1][1] + (curve[i][1] - curve[i - 1][1]) * (accuracy - curve[i - 1][0]) / (curve[i][0] - curve[i - 1][0]);
}
enum { PP, STARS, SPEED, AGE, CELLS };
static struct { void *view, *go, *cell[CELLS]; struct vec2 place; bool shown; } g_row;

static void *game_sprite(const char *want) {
    void *all = CALL(all_of_type, void *, (void *), type_object(k_sprite));
    for (int i = 0; all && i < BS_FIELD(int, all, 0x18); i++) {
        void *one = BS_FIELD(void *, all, 0x20 + 8 * i), *name = bs_alive(one) ? CALL(name_of, void *, (void *), one) : NULL;
        const int n = name ? BS_FIELD(int, name, 0x10) : 0;
        int k = 0;
        while (want[k] && k < n && BS_FIELD(uint16_t, name, 0x14 + 2 * k) == want[k]) k++;
        if (!want[k] && k == n) return one;
    }
    return NULL;
}
static bool make_row(void *view) {
    static const char *const icons[CELLS] = { "DifficultyIcon", "FavoritesIcon", "FastNotesIcon", "ClockIcon" };
    static const char *const hints[CELLS] = { "ScoreSaber PP Value", "Star Rating", "NJS (Note Jump Speed)", "BeatSaver upload age (Months)" };
    const int from[CELLS] = { f_cell_speed, f_cell_notes, f_cell_walls, f_cell_bombs };
    void *panel = BS_FIELD(void *, view, f_panel);
    if (!bs_alive(panel)) return false;
    void *tr = CALL(comp_tr, void *, (void *), panel), *go, *copy = copy_of(panel, CALL(tr_parent, void *, (void *), tr), &go), *numbers = within(copy, k_numbers), *group = within(copy, k_group);
    memset(&g_row, 0, sizeof(g_row));
    g_row.view = view, g_row.go = go, g_row.place = vector(m_get_position, tr);
    BS_KEEP(g_row);
    if (!numbers) { activate(go, false); return true; }
    if (group) CALL(alpha, void, (void *, float), group, 1);  // It may be a copy of one that was fading in.
    CALL(position, void, (void *, struct vec2), copy, (struct vec2){ g_row.place.x, g_row.place.y - 1 });
    for (int i = 0; i < CELLS; i++) {
        void *cell = g_row.cell[i] = BS_FIELD(void *, numbers, from[i]), *old = BS_FIELD(void *, panel, from[i]);
        if (!bs_alive(cell)) continue;
        CALL(text_rich, void, (void *, bool), cell, true);
        void *localized = CALL(comp_above, void *, (void *, void *, bool), cell, type_object(k_localized_hint), true);
        if (localized) CALL(remove, void, (void *), localized);
        void *hint = CALL(comp_above, void *, (void *, void *, bool), cell, type_object(k_hint), true), *old_hint = CALL(comp_above, void *, (void *, void *, bool), old, type_object(k_hint), true);
        if (hint) CALL(hint, void, (void *, void *), hint, il2cpp_string_new(hints[i]));
        if (hint && old_hint) BS_SET(hint, f_hint_control, BS_FIELD(void *, old_hint, f_hint_control));  // A copy has none, and would stop the menu without it.
        void *around = CALL(tr_parent, void *, (void *), CALL(comp_tr, void *, (void *), cell)), *icon = bs_alive(around) ? CALL(tr_find, void *, (void *, void *), around, il2cpp_string_new("Icon")) : NULL;
        void *image = icon ? within(icon, k_image) : NULL, *sprite = image ? game_sprite(icons[i]) : NULL;
        if (sprite) CALL(sprite, void, (void *, void *), image, sprite); else if (i != PP) bs_log("no picture %s", icons[i]);
    }
    BS_KEEP(g_row);
    return true;
}
static void show_row(void *view, int board) {  // Off, ScoreSaber or BeatLeader.
    void *level = BS_FIELD(void *, view, f_view_level), *panel = BS_FIELD(void *, view, f_panel);
    if (!level || (!board && g_row.view != view)) return;
    if ((g_row.view != view || !bs_alive(g_row.go)) && !make_row(view)) return;
    if (g_row.shown != (board > 0) && bs_alive(panel)) {
        g_row.shown = board > 0;
        CALL(position, void, (void *, struct vec2), CALL(comp_tr, void *, (void *), panel), (struct vec2){ g_row.place.x, g_row.place.y + (board ? 3.5f : 0) });
    }
    activate(g_row.go, board > 0);
    if (!board) return;
    struct { void *mode; int difficulty; void *id; } const key = BS_FIELD(__typeof__(key), view, f_view_key);
    char text[CELLS][64] = { "?", "?", "?", "?" };
    void *mode = key.mode ? BS_FIELD(void *, key.mode, f_mode_name) : NULL, *basic = key.mode ? CALL(basic, void *, (void *, void *, int), level, key.mode, key.difficulty) : NULL;
    const struct text name = text_of(mode);
    bool standard = name.n == 8;
    for (int i = 0; standard && i < 8; i++) standard = name.at[i] == "Standard"[i];
    const struct song *song = song_of(BS_FIELD(void *, level, f_level_id));
    if (song && song->known && key.difficulty >= 0 && key.difficulty < DIFFS) {
        const float stars = standard ? song->stars[board - 1][key.difficulty] : 0;
        snprintf(text[STARS], sizeof(text[0]), stars > 0 ? "%.1f" : "-", (double)stars);
        if (board - 1 == BL && stars > 0) strcpy(text[PP], "?");
        else if (stars > 0) {
            const float over = (stars - 1.5f) / 11, accuracy = 0.984f - (over > 0 ? over : 0) * 0.027f;
            snprintf(text[PP], sizeof(text[0]), "%d <size=2.5>(%.1f%%)</size>", (int)(part_of_pp(accuracy) * stars * 42.1f), (double)accuracy * 100);
        } else strcpy(text[PP], "-");
        const int64_t now = seconds_now();
        if (song->uploaded && now >= song->uploaded) snprintf(text[AGE], sizeof(text[0]), "%d", (int)((double)(now - song->uploaded) / (86400 * 30.44)));
    }
    if (basic) snprintf(text[SPEED], sizeof(text[0]), "%.1f", (double)((float (*)(int, float, bool, BsMethod *))*(void *const *)m_speed)(key.difficulty, BS_FIELD(float, basic, f_basic_speed), false, m_speed));
    for (int i = 0; i < CELLS; i++) write_on(g_row.cell[i], text[i]);
}
