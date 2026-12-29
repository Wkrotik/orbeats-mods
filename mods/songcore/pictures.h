// SongCore's pictures (icons/, from Quest SongCore, MIT), the small ones that come with a map, and the two modes that the game does not have.
// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "details.h"
#include "orbeats_panel.h"

#define ICONS(X) X(GreenCheck) X(RedX) X(YellowCheck) X(YellowX) X(Warning) X(Info) X(Colors) X(Environment) X(OneSaber) X(Standard) X(Lawless) X(Lightshow)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wc23-extensions"
static const uint8_t png_GreenCheck[] = {
#embed "icons/GreenCheck.png"
};
static const uint8_t png_RedX[] = {
#embed "icons/RedX.png"
};
static const uint8_t png_YellowCheck[] = {
#embed "icons/YellowCheck.png"
};
static const uint8_t png_YellowX[] = {
#embed "icons/YellowX.png"
};
static const uint8_t png_Warning[] = {
#embed "icons/Warning.png"
};
static const uint8_t png_Info[] = {
#embed "icons/Info.png"
};
static const uint8_t png_Colors[] = {
#embed "icons/Colors.png"
};
static const uint8_t png_Environment[] = {
#embed "icons/Environment.png"
};
static const uint8_t png_OneSaber[] = {
#embed "icons/OneSaber.png"
};
static const uint8_t png_Standard[] = {
#embed "icons/Standard.png"
};
static const uint8_t png_Lawless[] = {
#embed "icons/Lawless.png"
};
static const uint8_t png_Lightshow[] = {
#embed "icons/Lightshow.png"
};
#pragma clang diagnostic pop
enum icon {
#define X(name) ICON_##name,
    ICONS(X)
#undef X
    ICON_COUNT
};
static const struct { const uint8_t *data; size_t size; } g_png[ICON_COUNT] = {
#define X(name) { png_##name, sizeof(png_##name) },
    ICONS(X)
#undef X
};

#define PICTURE_FIELDS(X) \
    X(mode_icon, "BeatmapCharacteristicSO", "_icon") \
    X(mode_about, "BeatmapCharacteristicSO", "_descriptionLocalizationKey") \
    X(mode_title, "BeatmapCharacteristicSO", "_characteristicNameLocalizationKey") \
    X(mode_name, "BeatmapCharacteristicSO", "_serializedName") \
    X(mode_part, "BeatmapCharacteristicSO", "_compoundIdPartName") \
    X(mode_order, "BeatmapCharacteristicSO", "_sortingOrder") \
    X(mode_colors, "BeatmapCharacteristicSO", "_numberOfColors")
#define X(id, cls, name) static int f_##id;
PICTURE_FIELDS(X)
#undef X
static BsClass *k_mode;
static BsMethod *m_mode_new;
static bool g_pictures;  // Everything for them was found.

static bool pictures_ready(void) {
    bool ok = ui_ready() && (k_mode = bs_class("BeatmapCharacteristicSO")) && (m_mode_new = bs_method("UnityEngine.ScriptableObject", "CreateScriptableObjectInstanceFromType", 2));
#define X(id, cls, name) ok = ok && (f_##id = bs_field(cls, name)) >= 0;
    PICTURE_FIELDS(X)
#undef X
    return g_pictures = ok;
}
static void *icon(enum icon which) {
    static struct picture made[ICON_COUNT];
    return g_pictures ? picture_of(&made[which], g_png[which].data, g_png[which].size) : NULL;
}
// One that the app has put next to the song. The ones that were not used for the longest time make room for others.
static void *map_picture(const char *level, const char *name) {
    enum { KEPT = 40, MOST = 1 << 20 };  // A page never shows as many.
    static struct { char path[160]; struct picture picture; uint32_t used; } kept_ones[KEPT];
    static uint32_t now;
    char path[160];
    if (!g_pictures || !name[0]) return NULL;
    snprintf(path, sizeof(path), ORB_HOME "/songs/%s-media/%s", level, name);
    int at = 0;
    for (int i = 0; i < KEPT; i++) {
        if (!strcmp(kept_ones[i].path, path)) { at = i; break; }
        if (kept_ones[i].used < kept_ones[at].used) at = i;
    }
    kept_ones[at].used = ++now;
    if (!strcmp(kept_ones[at].path, path)) return kept_ones[at].picture.sprite;  // NULL when it could not be read.
    forget_picture(&kept_ones[at].picture);
    strcpy(kept_ones[at].path, path);
    void *room = NULL;
    const int fd = sceKernelOpen(path, 0, 0);
    if (fd < 0) return NULL;
    if (sceKernelMmap(0, MOST, 3, 0x1000 | 0x2, -1, 0, &room) >= 0) {
        size_t size = 0;
        int64_t n;
        while (size < MOST && (n = (int64_t)sceKernelRead(fd, (char *)room + size, MOST - size)) > 0) size += (size_t)n;
        if (size < MOST) make_picture(&kept_ones[at].picture, room, size);
        sceKernelMunmap(room, MOST);
    }
    sceKernelClose(fd);
    return kept_ones[at].picture.sprite;
}

// Quest SongCore, src/main.cpp: the same names, order and pictures.
static const struct { const char *name, *about; int order; enum icon icon; } g_extra[] = {
    { "Lawless", "Lawless - Anything Goes", 101, ICON_Lawless }, { "Lightshow", "Lightshow", 100, ICON_Lightshow }
};
static void *g_extra_mode[2];
static void make_modes(void) {
    for (int i = 0; g_pictures && i < 2; i++) {
        if (bs_alive(g_extra_mode[i])) continue;
        void *mode = BS_CODE(m_mode_new, void *, void *, bool)(il2cpp_type_get_object(il2cpp_class_get_type(k_mode)), true, m_mode_new), *picture = icon(g_extra[i].icon);
        if (!bs_alive(mode) || !picture) { bs_log("no mode %s", g_extra[i].name); continue; }
        hold(mode);
        BS_SET(mode, f_mode_icon, picture);
        BS_SET(mode, f_mode_about, il2cpp_string_new(g_extra[i].about));
        BS_SET(mode, f_mode_title, il2cpp_string_new(g_extra[i].name));
        BS_SET(mode, f_mode_name, il2cpp_string_new(g_extra[i].name));
        BS_SET(mode, f_mode_part, il2cpp_string_new(g_extra[i].name));
        BS_FIELD(int, mode, f_mode_order) = g_extra[i].order;
        BS_FIELD(int, mode, f_mode_colors) = 2;
        g_extra_mode[i] = mode;
    }
}
void *extra_characteristic(const char *name) {
    for (int i = 0; i < 2; i++) if (!strcmp(g_extra[i].name, name)) return bs_alive(g_extra_mode[i]) ? g_extra_mode[i] : NULL;
    return NULL;
}
