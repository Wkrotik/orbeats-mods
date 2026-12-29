// The files, what they say about a cut, and the hooks with stand-ins for the game's objects.
#include <assert.h>
#include <stdio.h>
#define MOD_ID "hit-score-visualizer"
#define MOD_VERSION "test"
#include "../mods/hit-score-visualizer/mod.c"

static struct json_reader reader;
static char text[8000], line[600];
static float color[4];
static struct hsv c;
static const char *use(const char *json) { strcpy(text, json); return hsv_load(&c, &reader, text); }
static const char *judged(int before, int center, int after, int kind) {
    struct cut cut = { before, center, after, before + center + after, kind == LINK ? 20 : kind == HEAD ? 85 : 115, kind, { 1, 0, 0.25f }, { 0.2f, 0, 0 } };
    if (kind == LINK) cut.total = 20;
    hsv_judge(&c, &cut, line, sizeof(line), color);
    return line;
}
#define SAYS(expected) assert(!strcmp(line, expected))

static char saved[80], logged[400];
static void write_log(const char *id, const char *l) { (void)id; snprintf(logged, sizeof(logged), "%s", l); }
static bool option_read(const char *n, char *out, size_t size) { assert(!strcmp(n, CHOICE)); snprintf(out, size, "%s", saved); return saved[0]; }
static void option_write(const char *n, const char *t) { assert(!strcmp(n, CHOICE)); snprintf(saved, sizeof(saved), "%s", t); }
static const struct orb_api api = { .size = sizeof(api), .log = write_log, .option_read = option_read, .option_write = option_write };
static void *new_string(const char *s) { return (void *)s; }
static int klass, other_klass;
static struct { void *head[2]; void *alive; } text_object = { .alive = &text_object };
static struct { void *head[2]; int most_after, kind; } points = { .most_after = 30 }, note;
struct info { void *data; float normal[3], cut_at[3], note_at[3]; };
static struct { void *klass, *monitor; struct info info; void *points; int before, center, after; } buffer = { .klass = &klass, .info = { &note, { 1, 0, 0 }, { 0 }, { 0 } }, .points = &points };
static struct { void *head[2]; void *alive, *text, *mark; float color[4], fade; } effect = { .alive = &effect, .text = &text_object };
static char seen[600];
static struct vec3 to_place, moved_to;
static int stock;
static void set_text(void *o, void *t, BsMethod *m) { (void)m; assert(o == &text_object); snprintf(seen, sizeof(seen), "%s", (char *)t); }
static void set_flag(void *o, bool v, BsMethod *m) { (void)o, (void)v, (void)m; }
static void set_int(void *o, int v, BsMethod *m) { (void)o, (void)v, (void)m; }
static int total(void *b, BsMethod *m) { (void)b, (void)m; return buffer.before + buffer.center + buffer.after; }
static int most(void *b, BsMethod *m) { (void)b, (void)m; return 115; }
static void *get_tr(void *o, BsMethod *m) { (void)m; return o; }
static void place(void *o, struct vec3 *p, BsMethod *m) { (void)o, (void)m; moved_to = *p; }
static void present(void *s, void *b, float d, struct vec3 to, struct rgba k, BsMethod *m) { (void)s, (void)b, (void)k, (void)m; assert(d == 0.7f); stock++, to_place = to; }
static void changed(void *s, void *b, BsMethod *m) { (void)s, (void)b, (void)m; stock++; }
static void file(const char *name, const char *json) {
    char path[200];
    snprintf(path, sizeof(path), FOLDER "/%s.json", name);
    bs_write_text(path, json);
}

// Misses and bad cuts: which text comes when, and where.
static struct { void *head[2]; void *alive, *pool; float duration, spread, y, z, color[4], size; bool shake; } spawner = { .alive = &spawner }, sprites = { .alive = &sprites, .duration = 0.7f, .spread = 2, .y = 1.3f, .z = 14 };
static struct { void *head[2]; void *alive, *data, *tr, *sprites, *clock; float depth; bool hidden; } missed_note = { .alive = &missed_note, .data = &note, .tr = &missed_note }, own = { .alive = &own, .sprites = &sprites, .clock = &own, .depth = -0.5f };
static float song_now;
static int made, stock_signs;
static struct vec3 text_at;
static struct quat side = { 0, 0.70710678f, 0, 0.70710678f }, side_back = { 0, -0.70710678f, 0, 0.70710678f };  // A quarter turn, as in 360 degree maps.
static void *new_object(BsClass *k) { (void)k; return &spawner; }
static void *same(BsClass *k) { return (void *)k; }
static uint32_t handle(void *o, bool pinned) { (void)pinned; assert(o); return 1; }
static void unhandle(uint32_t h) { assert(h); }
static void set_object(void *o, void **slot, void *value) { (void)o; *slot = value; }
static void go_ctor(void *go, void *name, BsMethod *m) { (void)go, (void)name, (void)m; }
static void *add_part(void *go, void *type, BsMethod *m) { (void)go, (void)m; assert(type == &klass); return made++, &spawner; }
static bool no_pool;
static void *resolve(void *container, void *type, BsMethod *m) { (void)m; assert(container == &klass && type == &other_klass); return no_pool ? NULL : &klass; }
static void spawn_text(void *s, struct vec3 at, struct quat r, struct quat back, void *t, BsMethod *m) { (void)m; assert(s == &spawner && spawner.pool == &klass && r.y == side.y && back.y == side_back.y); text_at = at, snprintf(seen, sizeof(seen), "%s", (char *)t); }
static float note_time(void *n, BsMethod *m) { (void)n, (void)m; return 10; }
static float song_time(void *n, BsMethod *m) { (void)n, (void)m; return song_now; }
static struct quat world(void *n, BsMethod *m) { (void)n, (void)m; return side; }
static struct quat world_back(void *n, BsMethod *m) { (void)n, (void)m; return side_back; }
static struct vec3 note_at(void *n, BsMethod *m) { (void)n, (void)m; return (struct vec3){ 3, 1, 0.5f }; }
static void stock_missed(void *s, void *n, BsMethod *m) { (void)s, (void)n, (void)m; stock_signs++; }
static void stock_bad(void *s, void *n, const char *c_, BsMethod *m) { (void)s, (void)n, (void)c_, (void)m; stock_signs++; }
static void pools(void *s, void *container, bool quick, BsMethod *m) { (void)s, (void)container, (void)quick, (void)m; }
static bool near(struct vec3 a, float x, float y, float z) { return fabsf(a.x - x) < 1e-4f && fabsf(a.y - y) < 1e-4f && fabsf(a.z - z) < 1e-4f; }
static void fails(void) {
#define AT(o, field) (int)((char *)&(o).field - (char *)&(o))
    static struct { void *data; bool speed, way, hand, early; float cut_at[3]; } cut = { &note, true, true, true, false, { 5, 6, 7 } };
    static struct { void *head[2]; int kind, hand; } color_note = { .hand = 1 };
    static void *code[10] = { (void *)go_ctor, (void *)add_part, (void *)resolve, (void *)spawn_text, (void *)note_time, (void *)song_time, (void *)world, (void *)world_back, (void *)note_at };
    m_go_new = &code[0], m_add = &code[1], m_resolve = &code[2], m_spawn = &code[3], m_note_time = &code[4], m_song_time = &code[5], m_world = &code[6], m_world_back = &code[7], m_tr_at = &code[8];
    il2cpp_object_new = new_object, il2cpp_class_get_type = same, il2cpp_type_get_object = same, il2cpp_gchandle_new = handle, il2cpp_gchandle_free = unhandle, il2cpp_gc_wbarrier_set_field = set_object, k_spawner = &klass, k_pool = &other_klass;
    f_prefab = f_note_data = AT(own, data), f_note_tr = AT(own, tr), f_note_hidden = AT(own, hidden), f_miss_sprites = f_bad_sprites = AT(own, sprites), f_miss_clock = f_bad_clock = AT(own, clock), f_miss_depth = AT(own, depth), f_hand = AT(color_note, hand);
    f_from_duration = f_to_duration = AT(sprites, duration), f_from_spread = f_to_spread = AT(sprites, spread), f_from_y = f_to_y = AT(sprites, y), f_from_z = f_to_z = AT(sprites, z);
    f_to_color = AT(spawner, color), f_to_size = AT(spawner, size), f_to_shake = AT(spawner, shake), f_pool = AT(spawner, pool);
    f_speed_ok = HEADER + AT(cut, speed), f_way_ok = HEADER + AT(cut, way), f_hand_ok = HEADER + AT(cut, hand), f_early = HEADER + AT(cut, early), f_cut_at = HEADER + AT(cut, cut_at);
    o_missed = stock_missed, o_bad = stock_bad, o_pools = pools, missed_note.data = &color_note, g_on = true;
#define MISSED(expected, signs) (seen[0] = 0, stock_signs = 0, hk_missed(&own, &missed_note, NULL), assert(!strcmp(seen, expected) && stock_signs == (signs)))
#define BAD(expected, signs) (seen[0] = 0, stock_signs = 0, hk_bad(&own, &missed_note, (const char *)&cut, NULL), assert(!strcmp(seen, expected) && stock_signs == (signs)))

    // The default has none, so the game shows its own signs.
    strcpy(text, HSV_DEFAULT), assert(!hsv_load(&g_hsv, &reader, text)), hk_pools(&own, &klass, false, NULL), MISSED("", 1), BAD("", 1), assert(!made);
    strcpy(text, "{\"majorVersion\":3,\"judgments\":[{\"text\":\"%s\"}],\"randomizeMissDisplays\":false,\"missDisplays\":[{\"text\":\"MISS\",\"color\":[1,0.5,0,1]},7,{\"text\":\"MOSS\"}],\"randomizeBadCutDisplays\":false,"
        "\"badCutDisplays\":[{\"text\":\"Way\",\"type\":\"WrongDirection\"},{\"text\":\"Hand\",\"type\":2},{\"text\":\"Boom\",\"type\":\"bomb\"},{\"text\":\"Any\",\"color\":[1,1,1,1]}]}");
    assert(!hsv_load(&g_hsv, &reader, text));
    MISSED("MISS", 0), assert(made == 1 && spawner.duration == 0.7f && spawner.spread == 2 && spawner.y == 1.3f && spawner.z == 14 && spawner.size == 4.5f && spawner.color[1] == 0.5f);
    assert(near(text_at, -0.5f, 1, 0.5f));  // Turned with the lane, and as far away as the game's own sign.
    MISSED("MOSS", 0), MISSED("MISS", 0), assert(made == 1);
    missed_note.hidden = true, MISSED("", 1), missed_note.hidden = false, song_now = 10.6f, MISSED("", 1), BAD("", 1), song_now = 10.4f;
    BAD("", 1), cut.way = false, BAD("Way", 0), assert(near(text_at, 5, 6, 7)), BAD("Any", 0), cut.hand = false, BAD("Hand", 0), color_note.hand = -1, BAD("Boom", 0), MISSED("", 1);
    color_note.hand = 0, hk_pools(&own, &klass, false, NULL), assert(!g_scene.spawner), MISSED("MISS", 0), assert(made == 2);
    g_on = false, MISSED("", 1), BAD("", 1), g_on = true;
    no_pool = true, hk_pools(&own, &klass, false, NULL), MISSED("", 1), assert(strstr(logged, "no texts")), logged[0] = 0, MISSED("", 1), assert(!logged[0]);
    bool found[3] = { false };
    for (uint32_t i = 0; i < 3; i++) g_hsv.fail[MISS].random = true, found[hsv_fail(&g_hsv, MISS, i) == &g_hsv.fail[MISS].at[1]] = true;
    assert(found[0] && found[1]);
}

int main(void) {
    assert(!use(HSV_DEFAULT) && c.display == FORMAT && c.updates);
    judged(70, 15, 30, NORMAL), SAYS("<size=150%><u>115</u></size>"), assert(color[0] == 1 && color[2] == 1);
    judged(70, 12, 30, NORMAL), SAYS(" + <size=120%>112</u></size> + ");
    judged(60, 15, 30, NORMAL), SAYS("<color=#ff4f4f> - </color><u>105</u> + "), assert(color[0] == 0 && color[1] == 1);
    judged(40, 5, 30, NORMAL), SAYS("<color=#ff4f4f> - </color><size=80%>75</size> + "), assert(color[0] == 1 && color[1] == 0.5f);  // Half way to yellow.
    judged(70, 15, 0, HEAD), SAYS("<size=150%><u>85</u></size>"), judged(0, 0, 0, LINK), SAYS("<alpha=#80><size=80%>20");

    // Every sign, and texts that end in the middle of one.
    assert(!use("{\"majorVersion\":3,\"minorVersion\":7,\"displayMode\":1,\"timeDependenceDecimalOffset\":1,\"timeDependenceJudgments\":[{\"threshold\":0,\"text\":\"low%s\"},{\"threshold\":0.2,\"text\":\"<%t%%>%n%b\"}],"
                "\"judgments\":[{\"threshold\":0,\"text\":\"%b|%c|%a|%t|%B|%T|%d|%s|%p|%%|%n|%q|%\",\"color\":[1,2,3]}]}"));
    judged(70, 15, 7, NORMAL), SAYS("70|15|7|2.5||<2.5%>\n%b|→|92|80|%|\n|%q|% "), assert(color[0] == 0 && color[3] == 0);  // A colour needs four numbers.
    judged(1, 2, 3, HEAD), SAYS("6");
    static const char *const modes[][2] = { { "\"none\"", "A\n100\n" }, { "\"textOnly\"", "A" }, { "\"Numeric\"", "100" }, { "\"scoreOnTop\"", "100\nA\n" }, { "\"directions\"", "A\n→\n" }, { "7", "A\n100\n" } };
    for (int i = 0; i < 6; i++) {
        char json[300];
        snprintf(json, sizeof(json), "{\"majorVersion\":3,\"displayMode\":%s,\"judgments\":[{\"threshold\":0,\"text\":\"A\",\"color\":[1,1,1,1]}]}", modes[i][0]);
        assert(!use(json)), judged(70, 0, 30, NORMAL), SAYS(modes[i][1]);
    }
    // Older files: 110 was the most, places had other names, lists had any order.
    assert(!use("{\"majorVersion\":2,\"minorVersion\":1,\"useFixedPos\":true,\"fixedPosY\":2.5,\"doIntermediateUpdates\":false,\"judgments\":[{\"threshold\":0,\"text\":\"low\"},{\"threshold\":110,\"text\":\"best\"}]}"));
    assert(c.updates && c.has_place && c.place[1] == 2.5f && c.list[NORMAL].at[0].threshold == 115), judged(70, 14, 30, NORMAL), SAYS("low\n114\n");
    assert(use("{\"majorVersion\":1,\"judgments\":[]}") && use("{\"majorVersion\":3,\"judgments\":[]}") && use("[1]") && use("{\"majorVersion\":3") && use("{\"majorVersion\":3,\"judgments\":[{\"fade\":true}]}"));
    assert(use("{\"majorVersion\":3,\"judgments\":[{\"threshold\":5},{\"threshold\":5}]}") && use("{\"majorVersion\":3,\"timeDependenceDecimalOffset\":99,\"judgments\":[{}]}"));
    char many[8000] = "{\"majorVersion\":3,\"judgments\":[{\"threshold\":0}";
    for (int i = 1; i < 130; i++) sprintf(many + strlen(many), ",{\"threshold\":%d}", i);
    strcat(many, "]}"), assert(use(many));
    // A text that is far too long, and files that were cut off.
    static char longest[7000] = "{\"majorVersion\":3,\"displayMode\":\"format\",\"judgments\":[{\"text\":\"";
    for (int i = 0; i < 1500; i++) strcat(longest, "%s%b");
    strcat(longest, "\"}]}"), assert(!use(longest)), judged(70, 15, 30, NORMAL), assert(strlen(line) == sizeof(line) - 1);
    for (size_t n = 0; n < strlen(HSV_DEFAULT); n++) { char part[4000]; memcpy(part, HSV_DEFAULT, n), part[n] = 0; assert(use(part)); }

    orb = &api, il2cpp_string_new = new_string, k_buffer = &klass, o_present = present, o_change = o_finish = changed;
    assert(mkdtemp(disk));
    bs_folder("/data"), bs_folder(ORB_HOME), bs_folder(FOLDER);
    static void *code[9] = { (void *)set_text, (void *)set_flag, (void *)set_flag, (void *)set_int, (void *)total, (void *)most, (void *)set_flag, (void *)get_tr, (void *)place };
    m_set_text = &code[0], m_rich = &code[1], m_wrap = &code[2], m_cut_off = &code[3], m_total = &code[4], m_most = &code[5], m_enable = &code[6], m_tr = &code[7], m_place = &code[8];
    f_text = AT(effect, text), f_mark = AT(effect, mark), f_color = AT(effect, color), f_fade = AT(effect, fade), f_info = AT(buffer, info), f_points = AT(buffer, points), f_before = AT(buffer, before);
    f_center = AT(buffer, center), f_after = AT(buffer, after), f_most_after = AT(points, most_after), f_kind = AT(note, kind);
    f_data = HEADER, f_normal = HEADER + (int)offsetof(struct info, normal), f_cut_at = HEADER + (int)offsetof(struct info, cut_at), f_note_at = HEADER + (int)offsetof(struct info, note_at);
    file("Mine", "{\"majorVersion\":3,\"displayMode\":\"format\",\"assumeMaxPostSwing\":true,\"doIntermediateUpdates\":false,\"targetPositionOffset\":{\"x\":1,\"z\":-2},\"judgments\":[{\"text\":\"%a\",\"color\":[0,1,0,1]}]}");
    file("Broken", "{\"majorVersion\":3");
    load(), assert(g_on);
    buffer.before = 70, buffer.center = 15;
    const struct vec3 to = { 1, 2, 3 };
    const struct rgba white = { 1, 1, 1, 1 };
#define PRESENT() hk_present(&effect, &buffer, 0.7f, to, white, NULL)
    PRESENT(), assert(stock == 1 && strstr(seen, "85</size>") && effect.fade == 1 && to_place.x == 1);
    buffer.after = 30, hk_change(&effect, &buffer, NULL), assert(stock == 1 && !strcmp(seen, "<size=150%><u>115</u></size>"));
    choice_step(1), assert(!strcmp(g_pick.now, ORIGINAL) && !g_on), PRESENT(), hk_change(&effect, &buffer, NULL), hk_finish(&effect, &buffer, NULL), assert(stock == 4);
    choice_step(1), assert(!strcmp(g_pick.now, "Broken") && g_on && strstr(logged, "default is used"));
    choice_step(1), assert(!strcmp(saved, "Mine") && g_on), buffer.after = 4;
    PRESENT(), assert(!strcmp(seen, "30") && to_place.x == 2 && to_place.z == 1 && effect.color[1] == 1 && effect.color[0] == 0);
    seen[0] = 0, hk_change(&effect, &buffer, NULL), assert(!seen[0]), hk_finish(&effect, &buffer, NULL), assert(!strcmp(seen, "4"));
    g_hsv.has_place = true, g_hsv.place[1] = 7, PRESENT(), assert(moved_to.y == 7 && to_place.y == 7);
    seen[0] = 0, note.kind = 1, PRESENT(), assert(!seen[0]), note.kind = 0;  // A bomb.
    buffer.klass = &other_klass, stock = 0, PRESENT(), hk_change(&effect, &buffer, NULL), assert(!seen[0] && stock == 2), buffer.klass = &klass;
    text_object.alive = NULL, PRESENT(), assert(!seen[0]);
    defaults(), assert(!saved[0] && !g_pick.now[0] && g_on);
    fails();
    puts("files, judgments and hooks: all good");
}
