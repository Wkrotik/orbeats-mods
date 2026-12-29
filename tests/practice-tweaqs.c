#include <assert.h>
#define MOD_ID "practice-tweaqs"
#define MOD_VERSION "test"
#include "../mods/practice-tweaqs/mod.c"
struct object { void *header[2], *alive, *child; } view, control;
static int calls, writes;
static struct range r = {21, .5f, 1.5f};
static float speed = .85f;
static void base(void *obj, bool first, bool added, bool enabling, BsMethod *method) {
    assert(obj == &view && first == !calls && added && !enabling); calls++;
}
static int id(void *s, BsMethod *m) { assert(s == &control && calls); return 4; }
#define ACCESSOR(name, type, field) \
    static type name(void *s, BsMethod *m) { return field; } \
    static void set_##name(void *s, type v, BsMethod *m) { field = v; ++writes; }
ACCESSOR(steps, int, r.steps)
ACCESSOR(min, float, r.min)
ACCESSOR(max, float, r.max)
ACCESSOR(value, float, speed)
static void open_view(int on) { extended.now = on; activate(&view, !calls, true, false, NULL); }
int main(void) {
#define X(name, cls, fn, argc) static void *code_##name = (void *)name; m_##name = &code_##name;
    METHODS(X)
#undef X
    original = base; slider = offsetof(struct object, child);
    view.alive = &view; view.child = control.alive = &control;
    open_view(0); assert(!writes);
    open_view(1); assert(r.steps == 599 && r.min == .01f && r.max == 3 && speed == .85f);
    open_view(1); assert(writes == 4);
    speed = 2; open_view(0); assert(r.steps == 21 && r.min == .5f && r.max == 1.5f && speed == 1.5f);
    speed = 0; open_view(1); control.alive = NULL; open_view(1);
    assert(calls == 6 && writes == 8);
}
