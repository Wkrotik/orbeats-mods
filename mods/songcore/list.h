// The "?" button next to a song, and its list: what the map needs and suggests, who made it, its warnings, colours and stage.
// After Quest SongCore, src/UI/RequirementsListManager.cpp and assets/requirements.bsml. BSML has no license, so this builds the page itself.
// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <ctype.h>
#include "orbeats_files.h"
#include "colors.h"
#include "pictures.h"

#define LIST_FIELDS(X) \
    X(view_practice, "StandardLevelDetailView", "_practiceButton") \
    X(view_favorite, "StandardLevelDetailView", "_favoriteToggle") \
    X(view_bar, "StandardLevelDetailView", "_levelBar") \
    X(view_level, "StandardLevelDetailView", "_beatmapLevel") \
    X(bar_author, "LevelBar", "_authorNameText")
#define X(id, cls, name) static int f_##id;
LIST_FIELDS(X)
#undef X
static BsMethod *m_stage_of;

static bool list_ready(void) {
    bool ok = (m_stage_of = bs_method("BeatmapLevel", "GetEnvironmentName", 2));
#define X(id, cls, name) ok = ok && (f_##id = bs_field(cls, name)) >= 0;
    LIST_FIELDS(X)
#undef X
    return ok;
}

// ---------------------------------------------------------------- what it says

enum { MOST_ROWS = 64, PER_PAGE = 7 };
struct entry { enum icon icon; void *picture; char text[240], more[120]; struct orb_option *option; };  // option: the row gets a button that turns it on or off.
static struct entry g_entry[MOST_ROWS];
static int g_entries;
static unsigned g_works;  // The mods for maps that are on.

__attribute__((format(printf, 4, 5))) static struct entry *add_entry(enum icon icon, struct orb_option *option, const char *more, const char *format, ...) {
    static struct entry spare;
    struct entry *e = g_entries < MOST_ROWS ? &g_entry[g_entries++] : &spare;
    va_list ap;
    va_start(ap, format);
    vsnprintf(e->text, sizeof(e->text), format, ap);
    va_end(ap);
    snprintf(e->more, sizeof(e->more), "%s", more);
    e->icon = icon, e->option = option, e->picture = NULL;
    return e;
}
// Maps write "Mapping Extensions", "MappingExtensions-Precision Placement" and so on.
static bool capable(const char *wanted) {
    static const struct { const char *name; unsigned works; } known[] = { { "noodleextensions", MAP_NOODLE }, { "mappingextensions", MAP_MAPPING }, { "chroma", MAP_CHROMA } };
    char plain[40];
    size_t n = 0;
    for (; *wanted && n < sizeof(plain) - 1; wanted++) if (isalnum((unsigned char)*wanted)) plain[n++] = (char)tolower((unsigned char)*wanted);
    plain[n] = 0;
    for (size_t i = 0; i < sizeof(known) / sizeof(*known); i++) if (!strncmp(plain, known[i].name, strlen(known[i].name))) return g_works & known[i].works;
    return false;
}
static void color_text(char out[8], const struct diff *d, int i) {
    unsigned part[3];
    for (int k = 0; k < 3; k++) part[k] = d->color[i][k] >= 1 ? 255 : (unsigned)(d->color[i][k] * 255 + 0.5f);
    snprintf(out, 8, "#%02X%02X%02X", part[0], part[1], part[2]);
}
static void add_colors(const struct diff *d, struct orb_option *option, unsigned mask, const char *what) {
    if (!(d->colors & mask)) return;
    char text[200] = "";
    for (int i = 0, shown = 0; i < COLORS && shown < 6; i++) {
        if (!(d->colors & mask & 1u << i)) continue;
        char color[8];
        color_text(color, d, i);
        snprintf(text + strlen(text), sizeof(text) - strlen(text), " <color=%s>%s</color>", color, color + 1);
        shown++;
    }
    add_entry(ICON_Colors, option, orb_on(option) ? "The map chooses them" : "Your own are used", "%s%s", what, text);
}
// The same order as on Quest.
static void collect(const struct details *d, const struct diff *own, void *stage, struct orb_option *notes, struct orb_option *walls, struct orb_option *lights, struct orb_option *sabers) {
    g_entries = 0;
    if (!d) return;
    const struct line *line = own ? &d->line[own->first] : NULL;
    const int lines = own ? own->count : 0;
    for (int i = 0; i < lines; i++)
        if (line[i].kind == REQUIREMENT) add_entry(capable(line[i].text) ? ICON_GreenCheck : ICON_RedX, NULL, capable(line[i].text) ? "Requirement found" : "Requirement missing", "%s", line[i].text);
    for (int i = 0; i < d->all_people; i++) add_entry(ICON_Info, NULL, d->line[i].more, "%s", d->line[i].text)->picture = map_picture(d->level, d->line[i].icon);
    if (own) {
        add_colors(own, notes, NOTE_COLORS, "Note colors");
        add_colors(own, walls, WALL_COLORS, "Wall colors");
        add_colors(own, lights, LIGHT_COLORS, "Light colors");
    }
    for (int i = 0; i < lines; i++) if (line[i].kind == WARNING) add_entry(ICON_Warning, NULL, "Warning", "%s", line[i].text);
    for (int i = 0; i < lines; i++) if (line[i].kind == INFORMATION) add_entry(ICON_Info, NULL, "Info", "%s", line[i].text);
    for (int i = 0; i < lines; i++)
        if (line[i].kind == SUGGESTION) add_entry(capable(line[i].text) ? ICON_YellowCheck : ICON_YellowX, NULL, capable(line[i].text) ? "Suggestion found" : "Suggestion missing", "%s", line[i].text);
    if (own && own->one_saber >= 0)
        add_entry(own->one_saber ? ICON_OneSaber : ICON_Standard, sabers, orb_on(sabers) ? "The map changes the number of sabers" : "The map would change the number of sabers", own->one_saber ? "One saber" : "Two sabers");
    const int n = stage && g_entries ? BS_FIELD(int, stage, 0x10) : 0;
    if (n > 0 && n < 64) {
        char name[64];
        for (int i = 0; i < n; i++) { const uint16_t c = BS_FIELD(uint16_t, stage, 0x14 + 2 * i); name[i] = c > 31 && c < 127 ? (char)c : '?'; }
        name[n] = 0;
        add_entry(ICON_Environment, NULL, name, "Environment");
    }
}

// ---------------------------------------------------------------- the page

static struct {
    void *view;                       // The song page it was made for.
    void *button, *question;          // The "?": what is clicked, and its GameObject.
    void *panel, *panel_tr;
    void *close, *more, *more_go;
    struct { void *image, *image_go, *text, *text_go, *flip, *flip_go, *flip_text; } row[PER_PAGE];
    int page;
    bool open;
} g_list;

static bool make_list(void *view) {
    if (g_list.view == view && bs_alive(g_list.panel)) return true;
    void *practice = BS_FIELD(void *, view, f_view_practice), *favorite = BS_FIELD(void *, view, f_view_favorite), *bar = BS_FIELD(void *, view, f_view_bar);
    void *author = bs_alive(bar) ? BS_FIELD(void *, bar, f_bar_author) : NULL, *flat = flat_material();
    if (!bs_alive(practice) || !bs_alive(favorite) || !bs_alive(author) || !flat) return false;
    memset(&g_list, 0, sizeof(g_list));
    g_list.view = view;

    // Quest SongCore puts it above the heart. On the PS4 the number of walls is there, and what is more than 35 from the middle can't be pressed. Right of Play is free.
    void *beside = CALL(tr_parent, void *, (void *), CALL(comp_tr, void *, (void *), favorite));
    const struct vec3 smaller = { 0.7f, 0.7f, 0.7f };
    g_list.button = new_button(practice, beside, "?", 30, -20.5f, 12, 9, &g_list.question, NULL);
    CALL(tr_scale, void, (void *, const struct vec3 *), CALL(go_tr, void *, (void *), g_list.question), &smaller);

    void *back = new_image(CALL(comp_tr, void *, (void *), view), flat, "SongCoreList", &g_list.panel);
    activate(g_list.panel, false);
    panel_look(back);
    void *tr = g_list.panel_tr = CALL(go_tr, void *, (void *), g_list.panel);
    put(tr, 0, 0, 72, 56);  // Just covers the song. Its buttons have to stay inside.
    for (int i = 0; i < PER_PAGE; i++) {
        const float y = 22.5f - 6.2f * (float)i;
        g_list.row[i].image = new_image(tr, flat, "Icon", &g_list.row[i].image_go);
        put(CALL(go_tr, void *, (void *), g_list.row[i].image_go), -31, y, 5, 5);
        void *words = copy_of(author, tr, &g_list.row[i].text_go), *tmp = g_list.row[i].text = within(words, k_tmp);
        put(words, -3.5f, y, 47, 6);
        if (tmp) {
            CALL(text_rich, void, (void *, bool), tmp, true);
            CALL(text_wrap, void, (void *, bool), tmp, false);
            CALL(text_align, void, (void *, int), tmp, 513);  // Left, in the middle of its height.
            CALL(text_min, void, (void *, float), tmp, 2);
            CALL(text_max, void, (void *, float), tmp, 3.4f);
            CALL(text_fit, void, (void *, bool), tmp, true);
            CALL(text_cut, void, (void *, int), tmp, 1);
            CALL(text_color, void, (void *, struct rgba), tmp, (struct rgba){ 1, 1, 1, 1 });
        }
        g_list.row[i].flip = new_button(practice, tr, "On", 27.5f, y, 12, 5.4f, &g_list.row[i].flip_go, &g_list.row[i].flip_text);
    }
    g_list.close = new_button(practice, tr, "Close", -14, -23, 24, 6.4f, NULL, NULL);
    g_list.more = new_button(practice, tr, "More", 14, -23, 24, 6.4f, &g_list.more_go, NULL);
    BS_KEEP(g_list);
    bs_log("list made");
    return true;
}
static void fill_list(void) {
    const int first = g_list.page * PER_PAGE;
    for (int i = 0; i < PER_PAGE; i++) {
        const struct entry *e = first + i < g_entries ? &g_entry[first + i] : NULL;
        activate(g_list.row[i].image_go, e), activate(g_list.row[i].text_go, e), activate(g_list.row[i].flip_go, e && e->option);
        if (!e) continue;
        char text[420];
        snprintf(text, sizeof(text), "%s%s<size=75%%><color=#A8A8B4>%s</color></size>", e->text, e->more[0] ? "\n" : "", e->more);
        void *picture = e->picture ? e->picture : icon(e->icon);
        if (picture) CALL(sprite, void, (void *, void *), g_list.row[i].image, picture);
        if (g_list.row[i].text) CALL(text, void, (void *, void *), g_list.row[i].text, il2cpp_string_new(text));
        if (e->option && g_list.row[i].flip_text) CALL(text, void, (void *, void *), g_list.row[i].flip_text, il2cpp_string_new(orb_on(e->option) ? "On" : "Off"));
    }
    activate(g_list.more_go, g_entries > PER_PAGE);
}
static void close_list(void) { g_list.open = false, activate(g_list.panel, false); }
static void open_list(void) {
    g_list.open = true, g_list.page = 0;
    fill_list();
    CALL(tr_last, void, (void *), g_list.panel_tr);
    activate(g_list.panel, true);
}
// As on the page for the mods, so the choice is saved.
static void flip_option(struct orb_option *option) {
    const struct bs_settings *rows;
    for (int i = 0; ORB_HAS(rows) && (rows = orb->rows(i)); i++)
        for (const struct bs_setting *s = strcmp(rows->title, "SongCore") ? NULL : rows->list; s && s->name; s++)
            if (!strcmp(s->name, option->name)) { s->step(1); return; }
    option->now = !option->now;
}
