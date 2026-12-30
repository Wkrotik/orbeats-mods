#include <assert.h>
#include <stddef.h>
#define MOD_ID "songcore"
#define MOD_VERSION "test"
#include "../mods/songcore/mod.c"
// The songs themselves (songs.cpp) are tested in the repository of the app, with the finished plugin.
static int removed;
void songs_early(void (*log)(const char *line)) { (void)log; }
void songs_loaded(void *model, unsigned works) { (void)model, (void)works; }
void songs_remove(void) { removed++; }
bool songs_changed(void) { return false; }
bool songs_has(const char *level) { return level[0]; }
bool songs_in_tab(void) { return true; }
static const char ID[] = "bsd_additive_0123456789abcdef01234567", OTHER[] = "bsd_additive_0123456789abcdef01234568";
struct text { void *head[2]; int size; uint16_t chars[64]; };
struct array { const char *type; void *monitor, *bounds; uint64_t count; void *at[8]; };
struct numbers { const char *type; void *monitor, *bounds; uint64_t count; int at[8]; };
struct list { const char *type; void *monitor, *array; int size; };
struct mode_so { void *head[2], *alive; void *name; };
struct cell { void *head[2]; void *icon, *hint; };
struct control { void *head[2], *alive; void *data, *disabled; int selected; };
struct controller { void *head[2], *alive; void *control, *list; };
struct view { void *head[2], *alive; void *modes, *diffs; struct key key; };
struct setup { void *head[2]; struct key key; };
struct installer { void *head[2], *alive; void *setup; };
struct init { void *head[2]; bool one; };
struct sabers { void *head[2], *alive; void *init; };
static struct text strings[64];
static int made, remakes, selects, started, lines;
static void *text(const char *s) {
    struct text *t = &strings[made++ % 64];
    t->size = (int)strlen(s);
    for (int i = 0; i <= t->size; i++) t->chars[i] = (uint8_t)s[i];
    return t;
}
static bool is(const void *string, const char *want) {
    const struct text *t = string;
    for (int i = 0; i < t->size; i++) if (t->chars[i] != (uint8_t)want[i]) return false;
    return t->size == (int)strlen(want);
}
static void barrier(void *object, void **field, void *value) { assert(object && (char *)field > (char *)object); *field = value; }
static const char *type_name(BsClass *k) { return k; }
static void api_log(const char *id, const char *line) { (void)id, (void)line; }
static struct mode_so standard = { .alive = &standard }, lawless = { .alive = &lawless };
static struct cell cells[2];
static struct array icons = { .type = "DataItem[]", .count = 2, .at = { &cells[0], &cells[1] } }, names = { .type = "String[]", .count = 4 }, so = { .type = "BeatmapCharacteristicSO[]", .count = 4, .at = { &standard, &lawless } };
static struct numbers levels = { .type = "BeatmapDifficulty[]", .count = 4 };
static struct list mode_list = { .type = "List`1", .array = &so, .size = 2 }, diff_list = { .type = "List`1", .array = &levels }, text_list = { .type = "List`1", .array = &names };
static struct control mode_control = { .alive = &mode_control, .data = &icons, .selected = 1 }, diff_control = { .alive = &diff_control, .disabled = &made };
static struct controller mode_part = { .alive = &mode_part, .control = &mode_control, .list = &mode_list }, diff_part = { .alive = &diff_part, .control = &diff_control, .list = &diff_list };
static struct view view = { .alive = &view, .modes = &mode_part, .diffs = &diff_part };
static bool as_list;
static void set_texts(void *c, void *t, void *disabled, BsMethod *m) { (void)m; assert(c == &diff_control && t == diff_control.data && disabled == &made); remakes++; diff_control.selected = -1; }
static void set_icons(void *c, void *t, BsMethod *m) { (void)m; assert(c == &mode_control && t == &icons); remakes++; mode_control.selected = -1; }
static void select_cell(void *c, int i, BsMethod *m) { (void)m; ((struct control *)c)->selected = i; selects++; }
static void game_difficulties(void) {  // Hard and Expert+, as the game calls them.
    levels.at[0] = 2, levels.at[1] = 4, diff_list.size = text_list.size = 2;
    names.count = as_list ? 4 : 2, names.at[0] = text("Hard"), names.at[1] = text("Expert+");
    diff_control.data = as_list ? (void *)&text_list : &names, diff_control.selected = 1;
}
static void game_content(void *self, void *level, int allowed, void *forbidden, int difficulty, void *mode, void *player, BsMethod *m) {
    (void)allowed, (void)forbidden, (void)difficulty, (void)player, (void)m;
    assert(self == &view);
    view.key = (struct key){ mode, 4, 0, level };
    cells[0].hint = text("Standard"), cells[1].hint = text("Lawless"), mode_control.selected = 0;
    game_difficulties();
}
static void game_mode(void *self, void *controller, void *mode, BsMethod *m) { (void)self, (void)controller, (void)m; view.key.mode = mode; game_difficulties(); }
static void show(const char *id, void *mode) { remakes = selects = 0; hk_content(&view, text(id), 0xff, NULL, 4, mode, NULL, NULL); }
static void file(const char *id, const char *what) {
    char path[200];
    snprintf(path, sizeof(path), "%s/%s-media", ORB_HOME "/songs", id), sceKernelMkdir(path, 0777);
    strcat(path, "/map-info.json");
    const int fd = sceKernelOpen(path, 0x601, 0666);
    for (size_t at = 0, all = strlen(what); at < all;) at += (size_t)sceKernelWrite(fd, what + at, all - at);
    sceKernelClose(fd);
    details_of(id[36] == '7' ? "bsd_additive_ffffffffffffffffffffffff" : ID);  // Another one was looked at in between.
}
static void game_install(void *self, BsMethod *m) { (void)self, (void)m; }
static void game_sabers(void *self, BsMethod *m) { (void)self, (void)m; started++; }
static void game_line(void *self, void *note, BsMethod *m) { (void)self, (void)note, (void)m; lines++; }
static _Alignas(8) char made_schemes[4][400];
static int scheme_count;
static void *new_scheme(BsClass *k) { (void)k; void *room = made_schemes[scheme_count++ % 4]; memset(room, 0, sizeof(made_schemes[0])); return room; }
static int played;
static void game_scenes(void *self, void *a, void *b, bool c, BsMethod *m) { (void)self, (void)a, (void)b, (void)m; assert(c); played++; }
static void *game_mode_named(void *self, void *name, BsMethod *m) { (void)self, (void)m; return name && is(name, "Standard") ? &standard : NULL; }
static bool foreign;  // The saber manager is that of another player.
static struct { void *header[2], *native; } other_player = { .native = &other_player };
static void *same_type(void *type) { return type; }
static void *above(void *thing, void *type, bool hidden, BsMethod *m) { (void)m; assert(thing && type == &other_player && hidden); return foreign ? &other_player : NULL; }
int main(void) {
    static const struct orb_api api = { .size = sizeof(api), .log = api_log };
    static void *code[] = { (void *)set_texts, (void *)set_icons, (void *)select_cell };
    orb = &api;
    assert(!memcmp(orbeats_songs_v1.mark, ORB_SONGS_MARK, sizeof(ORB_SONGS_MARK)) && orbeats_songs_v1.early == songs_early && orbeats_songs_v1.loaded == loaded);
    assert(songs_want_tab()), own_tab.now = 0, assert(!songs_want_tab()), own_tab.now = 1;
    g_names = true;
    assert(mkdtemp(disk) && !sceKernelMkdir("/data", 0777) && !sceKernelMkdir(ORB_HOME, 0777) && !sceKernelMkdir(ORB_HOME "/songs", 0777));
    m_texts = &code[0], m_icons = &code[1], m_select = &code[2];
    il2cpp_string_new = (void *(*)(const char *))text, il2cpp_gc_wbarrier_set_field = barrier, il2cpp_class_get_name = type_name;
    o_content = game_content, o_mode = game_mode, o_install = game_install, o_sabers = game_sabers, o_line = game_line;
    f_modes = offsetof(struct view, modes), f_diffs = offsetof(struct view, diffs), f_key = offsetof(struct view, key);
    f_diff_control = f_mode_control = offsetof(struct controller, control), f_diff_list = f_mode_list = offsetof(struct controller, list);
    f_texts = f_icons = offsetof(struct control, data), f_disabled = offsetof(struct control, disabled), f_selected = offsetof(struct control, selected);
    f_hint = offsetof(struct cell, hint), f_name = offsetof(struct mode_so, name);
    f_setup = offsetof(struct installer, setup), f_played = offsetof(struct setup, key), f_init = offsetof(struct sabers, init), f_one = offsetof(struct init, one);
    static struct text standard_name, lawless_name;
    standard_name = *(struct text *)text("Standard"), lawless_name = *(struct text *)text("Lawless"), standard.name = &standard_name, lawless.name = &lawless_name;

    file(ID, "{\"description\":\"a \\\"songcore\\\":{\\\"characteristics\\\":1} b\",\"id\":\"1a\",\"songcore\":{\"characteristics\":{"
             "\"Lawless\":{\"difficulties\":{\"ExpertPlus\":{\"label\":\"Wild\",\"oneSaber\":true}},\"label\":\"Odd one\"},"
             "\"Standard\":{\"difficulties\":{\"ExpertPlus\":{\"label\":\"Finale\",\"oneSaber\":false,\"rotationLines\":false},\"Hard\":{\"warnings\":[\"x\"]}}}}},\"zzz\":[1]}");
    for (int round = 0; round < 2; round++) {  // The texts in an array, then in a list.
        as_list = round;
        show(ID, &standard);
        assert(is(names.at[0], "Hard") && is(names.at[1], "Finale") && diff_control.selected == 1);
        assert(is(cells[0].hint, "Standard") && is(cells[1].hint, "Odd one") && !mode_control.selected && remakes == 2 && selects == 2);
        hk_mode(&view, &mode_part, &lawless, NULL);
        assert(is(names.at[0], "Hard") && is(names.at[1], "Wild") && remakes == 3);
    }
    show("bsd_additive_ffffffffffffffffffffffff", &standard), assert(is(names.at[1], "Expert+") && !remakes);  // No file.
    show("Crystallized", &standard), assert(is(names.at[1], "Expert+") && !remakes);  // One of the game's own.
    labels.now = 0, show(ID, &standard), assert(!remakes), labels.now = 1;
    g_names = false, show(ID, &standard), assert(!remakes), g_names = true;  // The game lacks something the names need.
    diff_list.size = 3, name_difficulties(&view, details_of(ID)), assert(!remakes);  // Another number of cells.
    names.type = text_list.type = "Unknown", game_difficulties(), name_difficulties(&view, details_of(ID)), assert(!remakes);
    names.type = "String[]", text_list.type = "List`1";
    diff_control.alive = NULL, show(ID, &lawless), assert(remakes == 1), diff_control.alive = &diff_control;

    // Everything else that a map says: for the list, and its colours.
    file(ID, "{\"songcore\":{\"characteristics\":{\"Lawless\":{\"icon\":\"../x.png\"},\"Standard\":{\"icon\":\"icon-0.png\",\"difficulties\":{\"ExpertPlus\":{"
             "\"requirements\":[\"Noodle Extensions\",\"MappingExtensions-Precision Placement\",\"Cinema\"],\"suggestions\":[\"Chroma\"],\"warnings\":[\"Flashing lights\"],\"information\":[\"Hi\",7,\"\"],"
             "\"oneSaber\":true,\"colors\":{\"colorLeft\":[1,0.5,0,1],\"envColorRight\":[0,0,1,1],\"obstacleColor\":[0,1,0,1],\"envColorLeft\":[1,2],\"envColorWhite\":\"red\"}},\"Easy\":{}}}},"
             "\"contributors\":[{\"name\":\"Someone\",\"role\":\"Lighter\",\"icon\":\"icon-1.png\"},{\"role\":\"Mapper\",\"icon\":\"/etc/x\"},{}]}}");
    const struct details *d = details_of(ID);
    const struct diff *all = diff_of(d, "Standard", 4), *none = diff_of(d, "Standard", 1);
    assert(d->all_people == 2 && !strcmp(d->line[0].icon, "icon-1.png") && !d->line[1].icon[0] && !d->line[1].text[0] && !strcmp(d->line[1].more, "Mapper"));
    assert(all->count == 6 && all->colors == (1 | 8 | 256) && !none->count && !none->colors && !mode_of(d, "Lawless")->icon[0] && !strcmp(mode_of(d, "Standard")->icon, "icon-0.png"));
    g_works = MAP_NOODLE;
    collect(d, all, text("DefaultEnvironment"), &notes, &walls, &lights, &sabers);
    static const struct { enum icon icon; const char *text; } want[] = { { ICON_GreenCheck, "Noodle Extensions" }, { ICON_RedX, "MappingExtensions-Precision Placement" }, { ICON_RedX, "Cinema" }, { ICON_Info, "Someone" },
        { ICON_Info, "" }, { ICON_Colors, "Note colors <color=#FF8000>FF8000</color>" }, { ICON_Colors, "Wall colors <color=#00FF00>00FF00</color>" }, { ICON_Colors, "Light colors <color=#0000FF>0000FF</color>" },
        { ICON_Warning, "Flashing lights" }, { ICON_Info, "Hi" }, { ICON_YellowX, "Chroma" }, { ICON_OneSaber, "One saber" }, { ICON_Environment, "Environment" } };
    assert(g_entries == sizeof(want) / sizeof(*want));
    for (int i = 0; i < g_entries; i++) assert(g_entry[i].icon == want[i].icon && !strcmp(g_entry[i].text, want[i].text));
    assert(g_entry[5].option == &notes && g_entry[11].option == &sabers && !g_entry[8].option && !strcmp(g_entry[12].more, "DefaultEnvironment"));
    collect(details_of("bsd_additive_ffffffffffffffffffffffff"), NULL, text("DefaultEnvironment"), &notes, &walls, &lights, &sabers), assert(!g_entries);  // Nothing to say: no button.
    collect(NULL, NULL, NULL, &notes, &walls, &lights, &sabers), assert(!g_entries);

    struct scheme { void *head[2], *text[3]; bool own_name, editable, notes, lights, boost; float color[COLORS][4]; } base = { .editable = true };
    for (int i = 0; i < COLORS; i++) f_color[i] = (int)offsetof(struct scheme, color[i]), base.color[i][0] = (float)i / 10, base.color[i][3] = 1;
    f_scheme_id = offsetof(struct scheme, text[0]), f_scheme_key = offsetof(struct scheme, text[1]), f_scheme_name = offsetof(struct scheme, text[2]), f_scheme_own_name = offsetof(struct scheme, own_name);
    f_scheme_editable = offsetof(struct scheme, editable), f_scheme_notes = offsetof(struct scheme, notes), f_scheme_lights = offsetof(struct scheme, lights), f_scheme_boost = offsetof(struct scheme, boost);
    il2cpp_object_new = new_scheme;
    struct core { void *head[2], *scheme; } core = { .scheme = &base };
    struct scenes { void *head[2]; struct key key; void *scheme, *core; } scenes = { .scheme = &base, .core = &core };
    f_scenes_key = offsetof(struct scenes, key), f_scenes_scheme = offsetof(struct scenes, scheme), f_scenes_core = offsetof(struct scenes, core), f_core_scheme = offsetof(struct core, scheme), o_scenes = game_scenes;
#define PLAY(diff_) (core.scheme = scenes.scheme = &base, scenes.key = (struct key){ &standard, diff_, 0, text(ID) }, hk_scenes(&scenes, NULL, NULL, true, NULL), (struct scheme *)scenes.scheme)
    struct scheme *s = PLAY(4);
    assert(s != &base && core.scheme == s && s->notes && s->lights && s->boost && s->own_name && !s->editable && is(s->text[0], "SongCoreOverrideColorScheme"));
    assert(s->color[0][1] == 0.5f && s->color[1][0] == 0.1f && s->color[2][1] == 0.5f && s->color[3][2] == 1 && s->color[4][0] == 0.4f && s->color[8][1] == 1);  // Left lights take the color of the left notes.
    notes.now = lights.now = 0, s = PLAY(4), assert(s->color[0][0] == 0 && s->color[3][2] == 0 && s->color[8][1] == 1), walls.now = 0;
    assert(PLAY(4) == &base && core.scheme == &base), notes.now = walls.now = lights.now = 1;
    assert(PLAY(1) == &base && PLAY(9) == &base && played == 5);

    o_mode_named = game_mode_named, g_extra_mode[0] = &lawless;
    assert(hk_mode_named(NULL, text("Standard"), NULL) == &standard && hk_mode_named(NULL, text("Lawless"), NULL) == &lawless && !hk_mode_named(NULL, text("Lightshow"), NULL) && !hk_mode_named(NULL, NULL, NULL));
    file(ID, "{\"songcore\":{\"characteristics\":{\"Lawless\":{\"difficulties\":{\"ExpertPlus\":{\"oneSaber\":true}}},\"Standard\":{\"difficulties\":{\"ExpertPlus\":{\"oneSaber\":false,\"rotationLines\":false}}}}}}");

    // In the song.
    struct setup setup = { .key = { &standard, 4, 0, text(ID) } };
    struct installer installer = { .setup = &setup };
    struct init init = { .one = true };
    struct sabers manager = { .init = &init };
    hk_install(&installer, NULL), hk_sabers(&manager, NULL), hk_line(NULL, NULL, NULL);
    assert(!init.one && started == 1 && !lines);
    init.one = true, hk_sabers(&manager, NULL), assert(init.one);  // The tutorial comes without this installer.
    setup.key = (struct key){ &lawless, 4, 0, text(ID) }, init.one = false;
    hk_install(&installer, NULL), hk_sabers(&manager, NULL), hk_line(NULL, NULL, NULL), assert(init.one && lines == 1);
    sabers.now = 0, init.one = false, hk_install(&installer, NULL), hk_sabers(&manager, NULL), assert(!init.one), sabers.now = 1;
    setup.key.difficulty = 7, hk_install(&installer, NULL), hk_sabers(&manager, NULL), assert(!init.one);
    static void *above_code = (void *)above;
    il2cpp_class_get_type = same_type, il2cpp_type_get_object = same_type, orb_room.above = (void *)&above_code, orb_room.other = &other_player;
    manager.alive = &manager, setup.key.difficulty = 4, started = 0;
    foreign = true, hk_install(&installer, NULL), hk_sabers(&manager, NULL), assert(!init.one && started == 1);  // Another player in a room starts first. The map's wish is for this one.
    foreign = false, hk_sabers(&manager, NULL), assert(init.one && started == 2), init.one = false;
    installer.setup = NULL, hk_install(&installer, NULL), hk_sabers(&manager, NULL), manager.init = NULL, hk_sabers(&manager, NULL), assert(!init.one);

    // Files that are damaged, cut off or far too long. Nothing of them is shown, and no memory is kept.
    static char big[MOST_INFO + 10];
    memset(big, ' ', sizeof(big) - 1);
    const char *const bad[] = { "", "{\"songcore\":", "{\"songcore\":7}", "{\"songcore\":{\"characteristics\":[{}]}}", "{\"songcore\":{\"characteristics\":{\"Standard\":{\"difficulties\":{\"ExpertPlus\":{\"label\":7}}}}}}", big };
    for (size_t i = 0; i < sizeof(bad) / sizeof(*bad); i++) {
        file(OTHER, bad[i]), show(OTHER, &standard);
        assert(is(names.at[1], "Expert+") && !remakes && !mapped);
    }
    char longer[1000] = "{\"songcore\":{\"characteristics\":{\"Standard\":{\"difficulties\":{\"ExpertPlus\":{\"label\":\"";
    for (int i = 0; i < 100; i++) strcat(longer, "\xC3\x9C");
    file(OTHER, strcat(longer, "\"}}}}}}"));
    const struct diff *cut = diff_of(details_of(OTHER), "Standard", 4);
    assert(cut && strlen(cut->label) == 158 && !strncmp(cut->label + 156, "\xC3\x9C", 2));
    no_memory = true, details_of(ID), assert(!details_of(OTHER)->modes), no_memory = false;
    puts("names, sabers, lines and damaged files: all good");
}
