// One floor in each song, without a collider, and none without the dark material.
#define MOD_ID "anti-vertigo"
#define MOD_VERSION "test"
#include "game.h"
#include "../mods/anti-vertigo/mod.c"
static int made, removed, painted;
static struct vec3 at, scale;
static const char *material = "Something";
static void *primitive(int kind) { return assert(kind == (shape.now ? 2 : 3)), made++, game_new("floor"); }
static void *materials(void *type) { void *a = game_array(type, 2); ITEM(a, 0, void *) = game_new("UnityEngine.Material"), ITEM(a, 1, void *) = game_new("UnityEngine.Material"); return a; }
static void *name_of(void *o) { return assert(o), game_string(material); }
static void *children(void *tr, void *type, bool all) { void *a = game_array(type, 1); assert(all), ITEM(a, 0, void *) = tr; return a; }
static void removes(void *o) { assert(o), removed++; }
static void paint(void *renderer, void *m) { assert(renderer && m), painted++; }
static void set_at(void *tr, const struct vec3 *v) { assert(tr), at = *v; }
static void set_scale(void *tr, const struct vec3 *v) { assert(tr), scale = *v; }
int main(void) {
    orb = &game_api;
    DEF("UnityEngine.GameObject", "CreatePrimitive", 1, primitive), DEF("UnityEngine.Resources", "FindObjectsOfTypeAll", 1, materials), DEF("UnityEngine.Object", "get_name", 0, name_of), DEF("UnityEngine.GameObject", "get_transform", 0, game_same);
    DEF("UnityEngine.Component", "GetComponentsInChildren", 2, children), DEF("UnityEngine.Object", "DestroyImmediate", 1, removes), DEF("UnityEngine.Renderer", "set_sharedMaterial", 1, paint);
    DEF("UnityEngine.Transform", "set_position_Injected", 1, set_at), DEF("UnityEngine.Transform", "set_localScale_Injected", 1, set_scale);
    assert(start());
    void *song = game_new("AudioTimeSyncController");
#define SONG() GAME("AudioTimeSyncController", "Start", (void *, void *), song, NULL)
    SONG(), assert(!made && strstr(game_log, "NOT SHOWN"));
    material = "DarkEnvironmentSimple", SONG(), assert(made == 1 && removed == 1 && painted == 1 && scale.x == 7 && scale.z == 12 && at.z == 3 && at.y + scale.y / 2 < 0);
    SONG(), assert(made == 1);
    ((struct object *)g_floor)->alive = NULL, shape.now = 1, size.now = 2, SONG(), assert(made == 2 && scale.x == 2 && scale.y == 0.1f && at.z == 0);
    puts("floor: all good");
}
