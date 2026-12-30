// A tiny stand-in for the game and for OrBeats, for tests of mods that build something in the menus. Include it after MOD_ID and before the mod.
// Methods that a test does not define do nothing and return 0. Fields get a place when the mod asks for them: AT(object, "Class", "field", type).
#pragma once
#include <assert.h>
#include <stdio.h>
#include <orbis/libkernel.h>
#include "orbeats_mod.h"

const char *__asan_default_options(void);
const char *__asan_default_options(void) { return "detect_leaks=0"; }  // The game has a garbage collector, this has none.

struct object { const void *klass, *monitor; void *alive; char fields[0x2200]; };  // Every object has room for all fields.
static struct { char cls[120], name[80]; } game_fields[260];
static int game_field_count;
static int game_field(const char *cls, const char *name) {
    for (int i = 0; i < game_field_count; i++) if (!strcmp(game_fields[i].cls, cls) && !strcmp(game_fields[i].name, name)) return 0x20 + 0x20 * i;
    assert(game_field_count < 260);
    snprintf(game_fields[game_field_count].cls, 120, "%s", cls), snprintf(game_fields[game_field_count].name, 80, "%s", name);
    return 0x20 + 0x20 * game_field_count++;
}
#define AT(object_, cls, name, type) ORB_FIELD(type, object_, game_field(cls, name))
static char game_classes[120][80];
static void *game_class(const char *path) {
    for (int i = 0; i < 120; i++) {
        if (!game_classes[i][0]) snprintf(game_classes[i], 80, "%s", path);
        if (!strcmp(game_classes[i], path)) return game_classes[i];
    }
    return assert(!"room for a class"), NULL;
}
static void *game_new(const char *cls) {
    struct object *o = calloc(1, sizeof(*o));
    return o->klass = game_class(cls), o->alive = o, o;
}

static struct game_method { void *code; char cls[120], name[80]; unsigned argc; } game_methods[260];
static struct { const struct game_method *m; void *hook; } game_hooks[90];
static int64_t game_nothing(void) { return 0; }
static struct game_method *game_method(const char *cls, const char *name, unsigned argc) {
    int i = 0;
    for (; i < 260 && game_methods[i].code; i++) if (!strcmp(game_methods[i].cls, cls) && !strcmp(game_methods[i].name, name) && game_methods[i].argc == argc) return &game_methods[i];
    assert(i < 260);
    game_methods[i].code = (void *)game_nothing, game_methods[i].argc = argc;
    snprintf(game_methods[i].cls, 120, "%s", cls), snprintf(game_methods[i].name, 80, "%s", name);
    return &game_methods[i];
}
#define DEF(cls, name, argc, function) (game_method(cls, name, argc)->code = (void *)(function))
static bool game_hook(const char *cls, const char *name, unsigned argc, void *hook, void **original) {
    for (int i = 0; i < 90; i++) {
        if (game_hooks[i].m) continue;
        game_hooks[i].m = game_method(cls, name, argc), game_hooks[i].hook = hook, *original = game_hooks[i].m->code;
        return true;
    }
    return false;
}
static void *game_code(const char *cls, const char *name) {  // What a call of the game reaches: the hook, or its own code.
    for (int i = 0; i < 90; i++) if (game_hooks[i].m && !strcmp(game_hooks[i].m->cls, cls) && !strcmp(game_hooks[i].m->name, name)) return game_hooks[i].hook;
    for (int i = 0; i < 260; i++) if (!strcmp(game_methods[i].cls, cls) && !strcmp(game_methods[i].name, name)) return game_methods[i].code;
    return assert(!"a method of the game"), NULL;
}
#define GAME(cls, name, types, ...) ((void (*) types)game_code(cls, name))(__VA_ARGS__)

static void *game_string(const char *s) {
    char *o = calloc(1, 0x16 + 2 * strlen(s));
    ORB_FIELD(int, o, 0x10) = (int)strlen(s);
    for (size_t i = 0; s[i]; i++) ORB_FIELD(uint16_t, o, 0x14 + 2 * i) = (unsigned char)s[i];
    return o;
}
static const char *game_text(const void *s) {
    static char out[200];
    int n = s ? ORB_FIELD(int, s, 0x10) : 0;
    for (int i = 0; i < n; i++) out[i] = (char)ORB_FIELD(uint16_t, s, 0x14 + 2 * i);
    return out[n] = 0, out;
}
static void *game_array(void *cls, uintptr_t n) {
    char *a = calloc(1, 0x20 + 8 * n + 8), name[80];
    if (cls) snprintf(name, sizeof(name), "%.77s[]", (char *)cls), cls = game_class(name);
    return ORB_FIELD(void *, a, 0) = cls, ORB_FIELD(uint64_t, a, 0x18) = n, a;
}
#define ITEM(array, i, type) ORB_FIELD(type, array, 0x20 + sizeof(type) * (size_t)(i))
static int32_t game_size(void *c) { (void)c; return sizeof(struct object); }
static void *game_object(void *c) { struct object *o = calloc(1, sizeof(*o)); return o->klass = c, o; }  // Its constructor brings it to life.
static void *game_same(void *c) { return c; }
static const char *game_name(void *c) { const char *slash = c ? strrchr(c, '/') : NULL, *dot = c ? strrchr(c, '.') : NULL; return !c ? "" : slash ? slash + 1 : dot ? dot + 1 : c; }
static int32_t game_element(void *c) { return strstr(c, "Entry") ? 40 : 8; }
static void *game_handles[600];
static uint32_t game_handle(void *o, bool pinned) { (void)pinned; assert(o); uint32_t i = 0; while (game_handles[i]) assert(++i < 600); return game_handles[i] = o, i + 1; }
static void game_unhandle(uint32_t h) { assert(h && game_handles[h - 1]), game_handles[h - 1] = NULL; }
// Whether the garbage collector knows that the mod still uses this. Ask it for everything that the mod remembers.
__attribute__((unused)) static bool game_kept(const void *o) {
    for (int i = 0; i < 600; i++) {
        const char *one = game_handles[i];
        if (one && one == o) return true;
        if (one && ORB_FIELD(const char *, one, 0) == (const char *)game_class("System.Object[]")) for (uint64_t k = 0; k < ORB_FIELD(uint64_t, one, 0x18); k++) if (ORB_FIELD(void *, one, 0x20 + 8 * k) == o) return true;
    }
    return false;
}
static void game_set(void *o, void **slot, void *value) { assert(o && (char *)slot > (char *)o); *slot = value; }
static const void *game_method_of(void *cls, const char *name, int argc) { return game_method(cls, name, (unsigned)argc); }
static void *game_invoke(const void *m, void *self, void **with, void **thrown) { *thrown = NULL; return ((void *(*)(void *, void *, const void *))((const struct game_method *)m)->code)(self, with[0], m); }
static void *game_runtime(const char *name) {
    static const struct { const char *name; void *code; } all[] = { { "class_instance_size", (void *)game_size }, { "string_new", (void *)game_string }, { "object_new", (void *)game_object }, { "array_new", (void *)game_array },
        { "class_get_type", (void *)game_same }, { "type_get_object", (void *)game_same }, { "gchandle_new", (void *)game_handle }, { "gchandle_free", (void *)game_unhandle }, { "gc_wbarrier_set_field", (void *)game_set },
        { "class_get_name", (void *)game_name }, { "array_element_size", (void *)game_element },
        { "class_get_method_from_name", (void *)game_method_of }, { "runtime_invoke", (void *)game_invoke } };
    for (size_t i = 0; i < sizeof(all) / sizeof(*all); i++) if (!strcmp(all[i].name, name + strlen("il2cpp_"))) return all[i].code;
    return (void *)game_nothing;
}
static char game_log[8000], game_option[2][40000];  // Its name and its text.
static void game_logs(const char *id, const char *line) { (void)id; snprintf(game_log + strlen(game_log), sizeof(game_log) - strlen(game_log), "%s\n", line); }
static bool game_read(const char *name, char *out, size_t size) {
    if (strcmp(name, game_option[0]) || strlen(game_option[1]) >= size - 1) return false;  // As bs_read_text.
    return strcpy(out, game_option[1]), out[0];
}
static void game_write(const char *name, const char *text) { snprintf(game_option[0], sizeof(game_option[0]), "%s", name), snprintf(game_option[1], sizeof(game_option[1]), "%s", text); }
static const void *game_method_api(const char *cls, const char *name, unsigned argc) { return game_method(cls, name, argc); }
static const struct orb_api game_api = { .size = sizeof(game_api), .log = game_logs, .class_named = game_class, .field = game_field, .method = game_method_api, .hook = game_hook, .runtime = game_runtime, .option_read = game_read, .option_write = game_write };

// Menus: a component, its GameObject and its Transform are one object here, and a copy knows what it was copied from.
struct menu { void *parent, *from, *sprite; bool on, usable, loose; float x, y, w, h; const char *name; };  // loose: nothing in it keeps more room than it needs.
#define MENU(o) ORB_FIELD(struct menu, o, 0x20 + 0x20 * 260)
static void *menu_made[400];
static int menu_count;
static void *menu_new(void *parent, void *from) { void *o = game_new("menu"); assert(menu_count < 400); MENU(o) = (struct menu){ .parent = parent, .from = from, .on = true }; return menu_made[menu_count++] = o; }
static void *menu_copy(void *from, void *parent, bool stays) { assert(from && parent && !stays); return menu_new(parent, from); }
static void menu_go(void *o, void *name) { ((struct object *)o)->alive = o; assert(menu_count < 400), menu_made[menu_count++] = o, MENU(o).name = strdup(game_text(name)), MENU(o).on = true; }
static void menu_on(void *o, bool on) { MENU(o).on = on; }
static void menu_attach(void *o, void *parent, bool stays) { (void)stays; MENU(o).parent = parent; }
struct pair { float x, y; };
static void menu_place(void *o, struct pair p) { MENU(o).x = p.x, MENU(o).y = p.y; }
static void menu_size(void *o, struct pair p) { MENU(o).w = p.x, MENU(o).h = p.y; }
static void menu_sprite(void *o, void *sprite) { assert(sprite); MENU(o).sprite = sprite; }
static void menu_sliced(void *o, int type) { assert(MENU(o).sprite && type == 1); }
static void *menu_parts(void *o, void *type, bool all) {
    if (!strcmp(type, "UnityEngine.UI.LayoutElement")) {  // Its own, which stays, and that of what is in it.
        void *two = game_array(NULL, 2), *inner = game_new("inner room");
        return MENU(inner).parent = o, ITEM(two, 0, void *) = o, ITEM(two, 1, void *) = inner, two;
    }
    if (!strcmp(type, "ScoreUIController")) {  // What writes the score, on a copy of its text.
        void *one = game_array(NULL, 1);
        return ITEM(one, 0, void *) = game_new("score writer"), one;
    }
    void *a = game_array(NULL, 1); (void)all; ITEM(a, 0, void *) = strstr(type, "Localized") ? NULL : o; return a; }
static int menu_writers;  // How many of those were removed.
static void menu_remove(void *o) { if (!strcmp(((struct object *)o)->klass, "score writer")) { menu_writers++; return; } if (!strcmp(((struct object *)o)->klass, "inner room")) MENU(MENU(o).parent).loose = true; else assert(strcmp(((struct object *)o)->klass, "menu")); }
static void menu_use(void *o, bool on) { MENU(o).usable = on; }
static void *menu_materials(void *type) { void *a = game_array(type, 1); ITEM(a, 0, void *) = game_new(!strcmp(type, "UnityEngine.Sprite") ? type : "UnityEngine.Material"); return a; }
static void *menu_name(void *o) { return game_string(strcmp(((struct object *)o)->klass, "UnityEngine.Sprite") ? "UINoGlow" : "RoundRect10"); }
static void menu_texture(void *o, int w, int h) { (void)w, (void)h; ((struct object *)o)->alive = o; }
static bool menu_png(void *o, void *bytes) { return o && ORB_FIELD(uint64_t, bytes, 0x18) > 24; }
static void *menu_make_sprite(void *texture) { assert(texture); return game_new("UnityEngine.Sprite"); }
static void game_menus(void) {
    DEF("UnityEngine.Object", "Internal_CloneSingleWithParent", 3, menu_copy), DEF("UnityEngine.Resources", "FindObjectsOfTypeAll", 1, menu_materials), DEF("UnityEngine.Object", "get_name", 0, menu_name);
    DEF("UnityEngine.GameObject", ".ctor", 1, menu_go), DEF("UnityEngine.GameObject", "AddComponent", 1, game_same), DEF("UnityEngine.GameObject", "SetActive", 1, menu_on), DEF("UnityEngine.GameObject", "get_transform", 0, game_same);
    DEF("UnityEngine.Component", "get_gameObject", 0, game_same), DEF("UnityEngine.Component", "get_transform", 0, game_same), DEF("UnityEngine.Component", "GetComponentsInChildren", 2, menu_parts);
    DEF("UnityEngine.Transform", "SetParent", 2, menu_attach), DEF("UnityEngine.RectTransform", "set_anchoredPosition", 1, menu_place), DEF("UnityEngine.RectTransform", "set_sizeDelta", 1, menu_size);
    DEF("UnityEngine.UI.Image", "set_sprite", 1, menu_sprite), DEF("UnityEngine.UI.Image", "set_type", 1, menu_sliced), DEF("UnityEngine.Texture2D", ".ctor", 2, menu_texture), DEF("UnityEngine.ImageConversion", "LoadImage", 2, menu_png), DEF("UnityEngine.Sprite", "Create", 5, menu_make_sprite);
    DEF("UnityEngine.Object", "DestroyImmediate", 1, menu_remove), DEF("UnityEngine.UI.Selectable", "set_interactable", 1, menu_use);
}
