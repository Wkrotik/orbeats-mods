// Helpers for larger mods, on top of orbeats_mod.h: the game's names, managed objects and small files. Everything here is in the mod itself.
// The names are those of OrBeats' own parts (plugin/addons/base.h), so code can move between the two.
// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <orbis/libkernel.h>
#include <stdarg.h>
#include <stdio.h>
#include "orbeats_mod.h"

#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-function"

#define ORB_HOME "/data/orbeats"
#define ORB_CHOSEN ORB_HOME "/chosen"

typedef void BsClass;
typedef const void BsMethod;
#define BS_FIELD ORB_FIELD
#define BS_CODE(m, ret, ...) ((ret (*)(__VA_ARGS__, BsMethod *))*(void *const *)(m))  // BS_CODE(m, void, void *, float)(self, 1.0f, m)

__attribute__((format(printf, 1, 2))) static void bs_log(const char *format, ...) {
    char line[400];
    va_list ap;
    va_start(ap, format);
    vsnprintf(line, sizeof(line), format, ap);
    va_end(ap);
    orb_log(line);
}

// ---- Names. What is missing is in OrBeats' log.
static BsClass *bs_class(const char *path) { return orb->class_named(path); }
static int bs_field(const char *cls, const char *name) { return orb->field(cls, name); }
static BsMethod *bs_method(const char *cls, const char *name, unsigned argc) { return orb->method(cls, name, argc); }
static bool bs_hook(const char *cls, const char *name, unsigned argc, void *hook, void **original) { return orb->hook(cls, name, argc, hook, original); }

// ---- The runtime. Call bs_runtime_ready() first in start().
#define BS_IL2CPP(X) \
    X(int32_t, class_instance_size, (BsClass *)) \
    X(void *, string_new, (const char *)) \
    X(void *, object_new, (BsClass *)) \
    X(void *, array_new, (BsClass *, uintptr_t)) \
    X(void *, class_get_type, (BsClass *)) \
    X(void *, type_get_object, (void *)) \
    X(uint32_t, gchandle_new, (void *, bool)) \
    X(void, gchandle_free, (uint32_t)) \
    X(void, gc_wbarrier_set_field, (void *, void **, void *)) \
    X(void *, resolve_icall, (const char *))
#define X(ret, name, args) static ret (*il2cpp_##name) args;
BS_IL2CPP(X)
#undef X
static bool bs_runtime_ready(void) {
#define X(ret, name, args) if (!(il2cpp_##name = (ret (*) args)orb->runtime("il2cpp_" #name))) { bs_log("not in this game: il2cpp_" #name); return false; }
    BS_IL2CPP(X)
#undef X
    return true;
}
// A Unity object that the game has destroyed keeps its C# half, with an empty pointer.
static inline bool bs_alive(void *obj) { return obj && BS_FIELD(void *, obj, 0x10); }
// Say this after writing an object of the game to a variable of your own: a pointer, or a struct or array with some in it. The garbage collector does not look
// there. Without it, the C# half of a button or a text can be thrown away although it is still on the screen, and the pointer then leads into something else.
#define BS_KEEP(variable) bs_keep(&(variable), sizeof(variable))
static void bs_keep(const void *variable, size_t size) {
    enum { MOST = 64 };
    static struct { const void *variable; void *copy; } kept[MOST];  // Each has an array of the game with the same content, which stays until the game ends.
    const size_t n = size / sizeof(void *);
    int i = 0;
    while (i < MOST && kept[i].variable && kept[i].variable != variable) i++;
    if (i == MOST) { bs_log("no room to keep an object"); return; }
    if (!kept[i].variable) {
        kept[i].copy = il2cpp_array_new(bs_class("System.Object"), n), kept[i].variable = variable;
        il2cpp_gchandle_new(kept[i].copy, false);
    }
    for (size_t k = 0; k < n; k++) {
        void *now = ((void *const *)variable)[k], **slot = &BS_FIELD(void *, kept[i].copy, 0x20 + 8 * k);
        if (*slot != now) il2cpp_gc_wbarrier_set_field(kept[i].copy, slot, now);
    }
}
// Puts an object into a field of another object. The garbage collector has to hear of it.
#define BS_SET(obj, offset, value) il2cpp_gc_wbarrier_set_field(obj, &BS_FIELD(void *, obj, offset), value)
#define BS_SET_ITEM(array, i, value) BS_SET(array, 0x20 + 8 * (size_t)(i), value)

// ---- Files
static int bs_create(const char *path) {
    const int fd = sceKernelOpen(path, 0x0001 | 0x0200 | 0x0400, 0666);  // Write, create, start empty.
    if (fd >= 0) sceKernelFchmod(fd, 0666);  // The game's umask removes every permission.
    return fd;
}
static bool bs_folder(const char *path) {  // False when it was there already.
    if (sceKernelMkdir(path, 0777) < 0) return false;
    sceKernelChmod(path, 0777);
    return true;
}
#pragma clang diagnostic pop
