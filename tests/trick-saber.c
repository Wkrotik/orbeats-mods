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
    void *devices;
    bool focus, vr;
    struct pose pose;
};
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
static void late(void *obj, BsMethod *m) { (void)obj, (void)m; originals++; }
static void disable(void *obj, BsMethod *m) { (void)obj, (void)m; disables++; }
static void tick(void) {
    frame++;
    hk_sabers(&manager, NULL);
    hk_input(&helper, NULL);
    hk_late(&trail[0], NULL);
    hk_late(&trail[1], NULL);
}
static struct object make(int id) { return (struct object){ .alive = &manager, .id = id }; }
int main(void) {
#define BIND(name, fn) static void *code_##name = (void *)fn; m_##name = &code_##name
    BIND(frame, get_frame); BIND(delta, get_delta); BIND(id, get_id); BIND(trigger, trigger);
    static const struct orb_api api = { .log = quiet, .hook = hook_test };
    orb = &api;
    assert(install_hooks() && hook_calls == 5);
    refuse_required = true;
    assert(!install_hooks());
    BIND(descendant, parent);
    BIND(active, enabled); BIND(transform, tr); BIND(parent, parent); BIND(child, child); BIND(local, local); BIND(place, set);
#undef BIND
#define FIELD(id, member) f_##id = offsetof(struct object, member)
    FIELD(input, focus); FIELD(vr, vr); FIELD(devices, devices); FIELD(left, left); FIELD(right, right);
    FIELD(top, top); FIELD(bottom, bottom); FIELD(handle, handle); FIELD(trail, trail);
#undef FIELD
    o_sabers = o_input = update, o_late = late, o_disable = disable;
    k_model = model, k_saber = root;
    il2cpp_class_get_type = il2cpp_type_get_object = identity;
    helper = make(1), manager = make(2);
    helper.devices = &helper, helper.focus = helper.vr = true;
    manager.left = &root[0], manager.right = &root[1];
    const float r = sqrtf(.5f);
    struct pose rest = { { .1f, .2f, .3f }, { 0, r, 0, r } };
    for (int i = 0; i < 2; i++) {
        root[i] = make(3+i), model[i] = make(5+i), trail[i] = make(7+i);
        root[i].model = &model[i];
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
    for (int i = 0; i < 200; i++) tick();
    assert(fabsf(hands[0].turns - .05f) < .0001f);
    pressure[0] = 0, pressure[1] = 1, tick();
    assert(same(model[0].pose, rest) && !same(model[1].pose, rest));
    hk_disable(&trail[1], NULL);
    assert(disables == 1 && same(model[1].pose, rest));
    analog.now = 1, left_spin.now = 3, right_spin.now = 5, pull.now = 1;
    assert(rate(0, .5f) == -.25f && rate(1, 1) == 0);
    pressure[0] = .3f, pressure[1] = 0, tick();
    assert(hands[0].turns > .99f && hands[0].turns < 1);
    pull.now = 2, tick();
    assert(!hands[0].trail && same(model[0].pose, rest));
    analog.now = left_spin.now = right_spin.now = pull.now = 0;
    pressure[0] = 0, pressure[1] = 1, trick.now = THROW;
    for (int i = 0; i < 25; i++) tick();
    assert(fabsf(model[1].pose.p.x - .55f) < 1e-5f && fabsf(model[1].pose.p.z - rest.p.z) < 1e-5f);
    pressure[1] = 0, tick();
    assert(model[1].pose.p.x > rest.p.x && model[1].pose.p.x < .55f);
    for (int i = 0; i < 10; i++) tick();
    assert(same(model[1].pose, rest) && !hands[1].trail);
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
    puts("independent triggers, disabled trails, bounded throw, restoration and unsafe hierarchies checked");
}
