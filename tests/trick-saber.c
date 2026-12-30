// Drive the real hooks with two independent PS Move triggers and a small Unity hierarchy.
#include <assert.h>
#include <stdio.h>
#define MOD_ID "trick-saber"
#define MOD_VERSION "test"
#include "../mods/trick-saber/mod.c"

struct object {
    void *header[2], *alive;
    int id;
    struct object *parent, *model, *saber, *trail, *top, *bottom, *handle, *left, *right;
    void *devices, *moves;
    bool focus, vr;
    struct pose pose;
};
struct element { float time, angle; struct vec3 top, bottom, normal; };
static struct { void *header[2]; int next; void *all; } blade_moves[2];
static struct { char header[0x18]; int count, pad; struct element at[3]; } blade_data[2];
static struct vec3 seen_top[2], seen_bottom[2];
static struct object helper, manager, root[2], model[2], trail[2], blade[2][3];
static int frame, writes, reads, updates, originals, disables;
static float dt = .025f, pressure[2];
static int get_frame(BsMethod *m) { (void)m; return frame; }
static float get_delta(BsMethod *m) { (void)m; return dt; }
static float trigger(void *obj, int node, BsMethod *m) {
    (void)m;
    assert(obj == &helper && (node == 4 || node == 5));
    reads++;
    return pressure[node - 4];
}
static int get_id(void *obj, BsMethod *m) { (void)m; return ((struct object *)obj)->id; }
static bool custom, refuse_required;
static int hook_calls;
static bool hook_test(const char *cls, const char *name, unsigned argc, void *hook, void **original) {
    (void)argc; (void)hook; (void)original;
    ++hook_calls;
    return strcmp(cls, "SaberManager") || (strcmp(name, "OnDisable") && !refuse_required);
}
static bool enabled(void *obj, BsMethod *m) { (void)m; return bs_alive(obj) && !(custom && obj == &trail[0]); }
static void quiet(const char *id, const char *line) { (void)id; (void)line; }
static void *identity(void *obj) { return obj; }
static void *tr(void *obj, BsMethod *m) { (void)m; return obj; }
static void *parent(void *obj, void *type, bool inactive, BsMethod *m) {
    (void)m;
    assert(inactive && (type == k_model || type == k_saber));
    struct object *t = obj;
    return type == k_model ? t->model : t->saber;
}
static bool child(void *obj, void *of, BsMethod *m) {
    (void)m;
    for (struct object *o = obj; o; o = o->parent) if (o == of) return true;
    return false;
}
static void local(void *obj, struct vec3 *p, struct quat *q, BsMethod *m) {
    (void)m;
    struct pose a = ((struct object *)obj)->pose;
    *p = a.p, *q = a.q;
}
static void set(void *obj, struct vec3 *p, struct quat *q, BsMethod *m) {
    (void)m;
    assert(obj == &model[0] || obj == &model[1]);  // No writes to roots, markers or input objects.
    ((struct object *)obj)->pose = (struct pose){ *p, *q };
    writes++;
}
static void update(void *obj, BsMethod *m) { (void)obj, (void)m; updates++; }
static struct pose whole(struct object *o) { return o->parent ? join(o->parent->pose, o->pose) : o->pose; }
static void world_p(void *obj, struct vec3 *p, BsMethod *m) { (void)m; *p = whole(obj).p; }
static void world_q(void *obj, struct quat *q, BsMethod *m) { (void)m; *q = whole(obj).q; }
static int newest(int i) { return (blade_moves[i].next + 2) % 3; }
static void late(void *obj, BsMethod *m) {
    (void)m;
    int i = obj == &trail[1];
    seen_top[i] = blade_data[i].at[newest(i)].top, seen_bottom[i] = blade_data[i].at[newest(i)].bottom;
    originals++;
}
static void disable(void *obj, BsMethod *m) { (void)obj, (void)m; disables++; }
static void tick(void) {
    frame++;
    hk_input(&helper, NULL);
    hk_sabers(&manager, NULL);
    hk_late(&trail[0], NULL);
    hk_late(&trail[1], NULL);
}
static bool at(struct vec3 a, struct vec3 b) { return fabsf(a.x-b.x) < 1e-4f && fabsf(a.y-b.y) < 1e-4f && fabsf(a.z-b.z) < 1e-4f; }
// The trail gets the ends of the blade where the model shows them, and the game's own data is as it was afterwards.
static void check_trail(int i, struct pose rest, bool turned) {
    struct pose hand = join(root[i].pose, rest), shown = join(root[i].pose, model[i].pose);
    struct vec3 low = { 0, 0, .1f }, high = { 0, 0, 1 };
    for (int k = 0; k < 3; k++) blade_data[i].at[k] = (struct element){ .top = put(hand, high), .bottom = put(hand, low) };
    blade_moves[i].next = (blade_moves[i].next + 1) % 3;
    struct element before[3];
    memcpy(before, blade_data[i].at, sizeof(before));
    hk_late(&trail[i], NULL);
    assert(at(seen_top[i], put(shown, high)) && at(seen_bottom[i], put(shown, low)) && at(seen_top[i], put(hand, high)) != turned);
    assert(!memcmp(before, blade_data[i].at, sizeof(before)));
}
static struct object make(int id) { return (struct object){ .alive = &manager, .id = id }; }
static void swing(float x, float z) { root[1].pose.p.x += x * dt, root[1].pose.p.z += z * dt; }
static float apart(struct vec3 a, struct vec3 b) { return sqrtf((a.x-b.x)*(a.x-b.x) + (a.y-b.y)*(a.y-b.y) + (a.z-b.z)*(a.z-b.z)); }
// The right hand moves forwards with 2 m/s, lets go, stops, and calls the saber back while it moves on.
static void fly(struct pose rest) {
    dt = 1 / 90.f;
    const struct pose start = root[1].pose;
    pressure[1] = 0;
    for (int i = 0; i < 8; i++) swing(0, 2), tick();
    assert(same(model[1].pose, rest));
    pressure[1] = 1, swing(0, 2), tick();
    struct vec3 from = whole(&model[1]).p;
    assert(hands[1].trail && hands[1].leg == OUT && fabsf(hands[1].speed.z - 6) < .01f && fabsf(hands[1].rate) >= .5f);
    for (int i = 0; i < 45; i++) tick();
    struct pose out = whole(&model[1]);
    assert(fabsf(out.p.z - from.z - 3) < .02f && fabsf(out.p.x - from.x) < .01f && !same_rotation(out.q, whole(&root[1]).q));  // Half a second with 6 m/s.
    check_trail(1, rest, true);
    // The hand turns away: a thrown saber does not care.
    const struct quat q = root[1].pose.q;
    root[1].pose.q = (struct quat){ 0, 0, 0, 1 }, tick();
    assert(fabsf(whole(&model[1]).p.z - out.p.z - 6 * dt) < .001f && fabsf(whole(&model[1]).p.x - out.p.x) < .001f);
    struct vec3 last = whole(&model[1]).p;
    root[1].pose.q = q, pressure[1] = 0;
    float before = apart(last, join(root[1].pose, rest).p) + .02f, most = 0;
    int frames = 0;
    while (hands[1].trail) {
        swing(1, 0), tick();
        const struct vec3 at = whole(&model[1]).p;
        const float left = apart(at, join(root[1].pose, rest).p);
        assert(left < before + .001f && ++frames < 90);
        most = fmaxf(most, apart(at, last)), before = left, last = at;
    }
    assert(frames > 10 && most < .5f && same(model[1].pose, rest));  // Never a jump, and it ends in the hand.
    // Let go of at once: straight back.
    pressure[1] = 1, tick(), pressure[1] = 0;
    for (int i = 0; i < 12; i++) tick();
    assert(!hands[1].trail && same(model[1].pose, rest));
    root[1].pose = start, dt = .025f, tick(), tick();
}
// The same throw on a map that carries the player: the saber is seen from the player as without it.
static struct object carrier;
static void carried(struct pose rest) {
    struct vec3 seen[2];
    dt = 1 / 90.f;
    const struct pose start = root[1].pose;
    for (int turn = 0; turn < 2; turn++) {
        root[1].pose = start, pressure[1] = 0;
        orb_player.root = turn ? &carrier : NULL;
        carrier.pose = (struct pose){ .q = { 0, 0, 0, 1 } };
        for (int i = 0; i < 40; i++) {
            pressure[1] = i > 8;
            if (i <= 8) swing(0, 2);
            if (turn && i) carrier.pose.p.x += 5, root[1].pose.p.x += 5;
            tick();
        }
        seen[turn] = whole(&model[1]).p, seen[turn].x -= carrier.pose.p.x;
        pressure[1] = 0;
        for (int i = 0; i < 90 && hands[1].trail; i++) tick();
        assert(!hands[1].trail && same(model[1].pose, rest));
    }
    assert(apart(seen[0], seen[1]) < .002f);
    orb_player.root = NULL, orb_player.left = 0, g_player.p.x = 0, root[1].pose = start, dt = .025f, tick(), tick();
}
static struct object stranger;  // Another player in a room.
static void *room_parent(void *obj, void *type, bool inactive, BsMethod *m) { (void)m; assert(inactive && type == &stranger); return obj == &stranger ? &stranger : NULL; }
int main(void) {
#define BIND(name, fn) static void *code_##name = (void *)fn; m_##name = &code_##name
    BIND(frame, get_frame); BIND(delta, get_delta); BIND(id, get_id); BIND(trigger, trigger);
    static const struct orb_api api = { .log = quiet, .hook = hook_test };
    orb = &api;
    assert(install_hooks() && hook_calls == 5);
    refuse_required = true;
    assert(!install_hooks());
    BIND(descendant, parent); BIND(world_p, world_p); BIND(world_q, world_q);
    BIND(active, enabled); BIND(transform, tr); BIND(parent, parent); BIND(child, child); BIND(local, local); BIND(place, set);
#undef BIND
#define FIELD(id, member) f_##id = offsetof(struct object, member)
    FIELD(input, focus); FIELD(vr, vr); FIELD(devices, devices); FIELD(left, left); FIELD(right, right);
    FIELD(top, top); FIELD(bottom, bottom); FIELD(handle, handle); FIELD(trail, trail); FIELD(moves, moves);
#undef FIELD
    f_moves_next = 0x10, f_moves_all = 0x18, f_move_top = 0x18, f_move_bottom = 0x24, move_size = sizeof(struct element);
    k_moves = (BsClass *)&frame;
    o_sabers = o_input = update, o_late = late, o_disable = disable;
    k_model = model, k_saber = root;
    il2cpp_class_get_type = il2cpp_type_get_object = identity;
    helper = make(1), manager = make(2), carrier = make(20);
    helper.devices = &helper, helper.focus = helper.vr = true;
    manager.left = &root[0], manager.right = &root[1];
    const float r = sqrtf(.5f);
    struct pose rest = { { .1f, .2f, .3f }, { 0, r, 0, r } };
    for (int i = 0; i < 2; i++) {
        root[i] = make(3+i), model[i] = make(5+i), trail[i] = make(7+i);
        root[i].model = &model[i];
        root[i].pose = (struct pose){ { i ? .4f : -.4f, 1, .3f }, { 0, .6f, 0, .8f } };
        blade_moves[i].header[0] = k_moves, blade_moves[i].all = &blade_data[i], blade_data[i].count = 3, trail[i].moves = &blade_moves[i];
        model[i].pose = rest, model[i].parent = &root[i], model[i].trail = &trail[i];
        trail[i].model = &model[i], trail[i].saber = &root[i];
        for (int j = 0; j < 3; j++) blade[i][j] = make(10+i*3+j), blade[i][j].parent = &root[i];
        root[i].top = &blade[i][0], root[i].bottom = &blade[i][1], root[i].handle = &blade[i][2];
    }
    pressure[0] = 1;
    tick();
    assert(!writes && !reads && updates == 2 && originals == 2);
    trick.now = SPIN;
    tick();
    assert(writes == 1 && reads == 2 && !same(model[0].pose, rest) && same(model[1].pose, rest));
    check_trail(0, rest, true), check_trail(1, rest, false);
    for (int i = 0; i < 200; i++) tick();
    assert(fabsf(hands[0].turns - .05f) < .0001f);
    for (int i = 0; i < 5; i++) tick();
    float before = hands[0].turns;
    pressure[0] = 0, pressure[1] = 1, tick();
    assert(!same(model[0].pose, rest) && hands[0].turns < before && !same(model[1].pose, rest));  // It turns back, the shorter way.
    check_trail(0, rest, true), check_trail(1, rest, true);
    for (int i = 0; i < 10; i++) tick();
    assert(same(model[0].pose, rest) && !hands[0].trail && !same(model[1].pose, rest));
    check_trail(0, rest, false);
    hk_disable(&trail[1], NULL);
    assert(disables == 1 && same(model[1].pose, rest));
    analog.now = 1, left_turns.option.now = 8, right_turns.option.now = 12, trigger_from.option.now = 3;
    assert(rate(0, .5f) == -.25f && rate(1, 1) == 0);
    pressure[0] = .3f, pressure[1] = 0, tick();
    assert(hands[0].turns > .99f && hands[0].turns < 1);
    trigger_from.option.now = 14;
    for (int i = 0; i < 10; i++) tick();
    assert(!hands[0].trail && same(model[0].pose, rest));
    analog.now = 0, left_turns.option.now = right_turns.option.now = 16, trigger_from.option.now = 8;
    pressure[0] = 0, pressure[1] = 1, trick.now = THROW;
    fly(rest), carried(rest);
    pressure[0] = 1, tick(), helper.focus = false, tick();
    assert(same(model[0].pose, rest));
    helper.focus = true, tick(), trick.now = OFF, tick();
    assert(same(model[0].pose, rest));
    trick.now = SPIN, tick(), frame++, hk_late(&trail[0], NULL);
    assert(same(model[0].pose, rest));  // Missing this frame's samples.
    tick(), model[0].pose = (struct pose){ { 1, 2, 3 }, { 0, 0, 0, 1 } };
    struct pose external = model[0].pose;
    tick();
    assert(same(model[0].pose, external));
    tick(), pressure[0] = NAN, tick();
    assert(same(model[0].pose, external));
    pressure[0] = 1, trick.now = THROW, tick();
    model[0].pose.q = rest.q, tick();  // An outside rotation must survive the return.
    external.q = rest.q;
    assert(same(model[0].pose, external));
    tick(), frame++, hk_input(&helper, NULL), hk_sabers(&manager, NULL), hk_sabers(&manager, NULL), hk_late(&trail[0], NULL);
    assert(same(model[0].pose, external));  // Ambiguous manager.
    writes = 0;
    pressure[0] = 1.1f, tick(), pressure[0] = 1;
    helper.devices = NULL, tick(), helper.devices = &helper;
    dt = 0, tick(), dt = NAN, tick(), dt = .025f;
    model[0].parent = NULL, tick(), model[0].parent = &root[0];
    model[0].trail = &trail[1], tick(), model[0].trail = &trail[0];
    root[0].top->alive = NULL, tick(), root[0].top->alive = &manager;
    for (int i = 0; i < 3; i++) blade[0][i].parent = &model[0], tick(), blade[0][i].parent = &root[0];
    model[0].pose.q.w = NAN, tick();
    assert(!writes);
    custom = true, model[0].pose = rest, trick.now = THROW;
    frame++, hk_input(&helper, NULL), hk_sabers(&manager, NULL);
    assert(writes == 1 && !same(model[0].pose, rest));  // No trail LateUpdate.
    frame++, hk_sabers(&manager, NULL);
    assert(writes == 2);
    frame++, hk_sabers(&manager, NULL);
    assert(same(model[0].pose, rest));  // Stale sample.
    frame++, hk_input(&helper, NULL), hk_sabers(&manager, NULL);
    o_manager_disable = disable, hk_manager_disable(&manager, NULL);
    assert(same(model[0].pose, rest) && !hands[0].trail);
    // The sabers of another player in a room are updated in the same frame. They stop no trick, and nothing happens to them.
    static void *room_code = (void *)room_parent;
    orb_room.above = (void *)&room_code, orb_room.other = &stranger, stranger = make(30), stranger.left = stranger.right = &root[1];
    custom = false, model[0].pose = rest, pressure[0] = 0, tick(), tick(), pressure[0] = 1, tick(), assert(hands[0].trail);
    for (int first = 0; first < 2; first++) {
        writes = updates = 0, frame++, hk_input(&helper, NULL), hk_sabers(first ? (void *)&stranger : &manager, NULL), hk_sabers(first ? (void *)&manager : &stranger, NULL), hk_late(&trail[0], NULL);
        assert(updates == 3 && writes == 1 && hands[0].trail);
    }
    disables = writes = 0, hk_manager_disable(&stranger, NULL), assert(disables == 1 && !writes && hands[0].trail);
    hk_manager_disable(&manager, NULL), assert(disables == 2 && !hands[0].trail && same(model[0].pose, rest));
    puts("independent triggers, disabled trails, bounded throw, restoration and unsafe hierarchies checked");
}
