// A song with a long intro and a long end, played with triggers.
#include <assert.h>
#include <math.h>
#define MOD_ID "intro-skip"
#define MOD_VERSION "test"
#include "../mods/intro-skip/mod.c"

static struct { void *cls; float time; int color; } item[6] = { { &item[5], 0, 0 }, { &item, 3, -1 }, { &item, 30, 0 }, { &item, 60, 1 }, { &item, 80, -1 }, { &item[5], 90, 0 } };
static struct list all = { .count = 6 };
static struct node node[6];
static struct { void *cls, *data; } map, spawner;
static struct { void *audio; float time; int state; } clock_ = { &all, 0, 0 };
static struct { float trigger; } hand[2];
static float jumped = -1;
static void log_(const char *id, const char *line) { (void)id, (void)line; }
static struct list *items(void *m, const void *i) { (void)m, (void)i; return &all; }
static float length(void *m, const void *i) { (void)m, (void)i; return 100; }
static float trigger(void *c, const void *i) { (void)i; return *(float *)c; }
static void seek(void *a, float to, const void *i) { (void)i; assert(a == &all); jumped = clock_.time = to; }
static void nothing(void *s, const void *i) { (void)s, (void)i; }
static void *code[] = { (void *)items, (void *)length, (void *)trigger, (void *)seek };
static float frame(float left, float right) {
    hand[0].trigger = left, hand[1].trigger = right, jumped = -1;
    hk_controller(&hand[0], NULL), hk_controller(&hand[1], NULL), hk_update(&clock_, NULL);
    return jumped;
}
static struct { void *header[2], *native; } players = { .native = &players };
static bool others;
static void *same_type(void *type) { return type; }
static void *found(void *type, const void *i) { (void)i; assert(type == &players); return others ? &players : NULL; }
int main(void) {
    static const struct orb_api api = { .size = sizeof(api), .log = log_ };
    orb = &api;
    k_map = &map, k_note = &item, m_items = &code[0], m_length = &code[1], m_trigger = &code[2], m_seek = &code[3], o_spawner = o_controller = o_update = nothing;
    f_data = offsetof(__typeof__(map), data), f_time = offsetof(__typeof__(item[0]), time), f_color = offsetof(__typeof__(item[0]), color);
    f_audio = 0, f_song_time = offsetof(__typeof__(clock_), time), f_state = offsetof(__typeof__(clock_), state);
    for (int i = 0; i < 6; i++) node[i] = (struct node){ .list = &all, .next = &node[(i + 1) % 6], .prev = &node[(i + 5) % 6], .item = &item[i] };
    all.head = node, map.cls = &map, spawner.data = &map;
    hk_spawner(&spawner, NULL);
    assert(g_first == 30 && g_last == 60);
    assert(frame(1, 0) < 0 && frame(1, 0) < 0 && frame(0, 0) < 0);  // Still held from the menu.
    assert(frame(0, 0) < 0 && frame(0, 0.9f) == 28 && frame(0, 0.9f) < 0 && frame(0, 0) < 0 && frame(1, 0) < 0);
    clock_.time = 70, frame(0, 0), frame(0, 0), clock_.state = 1;
    assert(frame(1, 0) < 0);  // Paused.
    clock_.state = 0, frame(0, 0), frame(0, 0);
    assert(frame(1, 0) == 98.5f && frame(0, 0) < 0);
    clock_.time = 0, intro.now = 0, frame(0, 0), frame(0, 0);
    assert(frame(1, 0) < 0);
    // A second level with two newly allocated controllers. Require a release,
    // then accept a fresh press even though neither object existed last level.
    intro.now = 1, hk_spawner(&spawner, NULL);
    float replacement[2] = {1, 0};
    jumped = -1;
    for (int i = 0; i < 4; i++) {
        replacement[0] = i == 2 ? 0 : 1;
        hk_controller(&replacement[0], NULL), hk_controller(&replacement[1], NULL), hk_update(&clock_, NULL);
        assert(jumped == (i == 3 ? 28 : -1));
    }
    gesture.now = 1, clock_.time = 0, hk_spawner(&spawner, NULL);
    frame(0, 0), frame(0, 0);
    assert(frame(0, 1) < 0 && frame(1, 0) < 0 && frame(1, 1) == 28);
    gesture.now = 0, clock_.time = 0;
    static void *find = (void *)found;
    il2cpp_type_get_object = same_type, orb_room.find = (void *)&find, orb_room.players = &players;
    others = true, hk_spawner(&spawner, NULL), frame(0, 0), frame(0, 0), assert(frame(1, 1) < 0 && frame(0, 0) < 0);  // In a room, the others would still hear the intro.
    clock_.time = 70, assert(frame(1, 1) < 0 && frame(0, 0) < 0), clock_.time = 0;
    others = false, hk_spawner(&spawner, NULL), frame(0, 0), frame(0, 0), assert(frame(0, 1) == 28);
    all.count = 0, hk_spawner(&spawner, NULL);
    assert(g_first < 0 && (frame(0, 0), frame(0, 0), frame(1, 1)) < 0);
    all.count = 6, node[1].list = NULL, hk_spawner(&spawner, NULL);  // Not laid out as expected.
    assert(g_first < 0);
    map.cls = NULL, hk_spawner(&spawner, NULL);
    assert(g_first < 0 && g_last < 0);
    puts("all good");
}
