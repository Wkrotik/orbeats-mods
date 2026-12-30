#include <assert.h>
#define MOD_ID "bomb-qolorer"
#define MOD_VERSION "test"
#include "../mods/bomb-qolorer/mod.c"
static struct { void *header[2], *alive; } obj;
static struct { void *header[3]; uintptr_t length; void *items[3]; } array;
static struct color colors[2];
static int calls, writes, reads;
static void base(void *self, void *data, void *spawn, BsMethod *m) {
    assert(self == &obj && data == &array && spawn == &colors && !m);
    ++calls;
}
static void *identity(void *p) { return p; }
static void *string(const char *s) { return (void *)s; }
static int property(void *s, BsMethod *m) { return strcmp(s, "_Color") == 0; }
static void *child(void *self, void *type, bool inactive, BsMethod *m) {
    assert(calls && !inactive && type == &obj); return self;
}
static void *materials(void *self, BsMethod *m) { ++reads; return &array; }
static bool has(void *self, int p, BsMethod *m) { return true; }
static int instance(void *self, BsMethod *m) { return -42; }
static void get(void *self, int p, struct color *out, BsMethod *m) { *out = colors[p]; }
static void put(void *self, int p, struct color *in, BsMethod *m) { colors[p] = *in; ++writes; }
static void spawn(int value) { colored.now = value != 0; if (value) own.now = value; init(&obj, &array, &colors, NULL); }
int main(void) {
#define BIND(name, fn) static void *code_##name = (void *)fn; m_##name = &code_##name
    BIND(property, property); BIND(renderer, child); BIND(materials, materials); BIND(has, has);
    BIND(instance, instance); BIND(read, get); BIND(write, put);
    il2cpp_string_new = string;
    il2cpp_class_get_type = il2cpp_type_get_object = identity;
    renderer = obj.alive = array.items[1] = &obj; original = base;
    array.length = 3; colors[0].r = .1f; colors[1].r = .2f;
    assert(colored.now); spawn(0); assert(calls == 1 && !reads);
    spawn(0xFF6600); assert(writes == 2 && colors[0].r == 1 && colors[1].g == .4f);
    spawn(0x00FF00); assert(writes == 4 && colors[0].r == 0 && colors[0].g == 1);
    spawn(0x336699); assert(writes == 6 && colors[0].r == .2f && colors[0].g == .4f && colors[0].b == .6f && colors[0].a == 1);
    spawn(0xFFFFFF); assert(writes == 8 && colors[1].b == 1);  // Changed between two songs.
    colors[1].r = .6f;
    spawn(0); assert(writes == 9 && colors[0].r == .1f && colors[1].r == .6f);
    array.length = 33; spawn(3); obj.alive = NULL; spawn(4);
    assert(calls == 8 && writes == 9);
}
