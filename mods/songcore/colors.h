// The colours that a map brings in its custom data. After Quest SongCore, src/Hooks/OverrideColorsAndRotationEventsHooks.cpp (GetOverrideColorScheme).
// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "details.h"

#define SCHEME "ColorScheme"
#define COLOR_FIELDS(X) \
    X(0, "_saberAColor") X(1, "_saberBColor") X(2, "_environmentColor0") X(3, "_environmentColor1") X(4, "_environmentColorW") \
    X(5, "_environmentColor0Boost") X(6, "_environmentColor1Boost") X(7, "_environmentColorWBoost") X(8, "_obstaclesColor")
enum { NOTE_COLORS = 3, LIGHT_COLORS = 0xFC, WALL_COLORS = 0x100 };  // Of struct diff's `colors`.
static BsClass *k_scheme;
static int f_color[COLORS], f_scheme_id, f_scheme_key, f_scheme_own_name, f_scheme_name, f_scheme_editable, f_scheme_notes, f_scheme_lights, f_scheme_boost;

static bool colors_ready(void) {
    bool ok = (k_scheme = bs_class(SCHEME)) != NULL;
#define X(i, name) ok = ok && (f_color[i] = bs_field(SCHEME, name)) >= 0;
    COLOR_FIELDS(X)
#undef X
    return ok && (f_scheme_id = bs_field(SCHEME, "_colorSchemeId")) >= 0 && (f_scheme_key = bs_field(SCHEME, "_colorSchemeNameLocalizationKey")) >= 0
        && (f_scheme_own_name = bs_field(SCHEME, "_useNonLocalizedName")) >= 0 && (f_scheme_name = bs_field(SCHEME, "_nonLocalizedName")) >= 0
        && (f_scheme_editable = bs_field(SCHEME, "_isEditable")) >= 0 && (f_scheme_notes = bs_field(SCHEME, "_overrideNotes")) >= 0
        && (f_scheme_lights = bs_field(SCHEME, "_overrideLights")) >= 0 && (f_scheme_boost = bs_field(SCHEME, "_supportsEnvironmentColorBoost")) >= 0;
}
// allowed: the parts that the player leaves to maps. NULL: the colours stay as they are.
static void *map_scheme(void *base, const struct diff *own, unsigned allowed) {
    if (!base || !own || !own->colors || !allowed) return NULL;
    float color[COLORS][4];
    for (int i = 0; i < COLORS; i++) {
        const int from = own->colors & allowed & 1u << i ? i : (i == 2 || i == 3) && own->colors & 1u << (i - 2) ? i - 2 : -1;  // Lights without a colour of their own take the one of the notes.
        memcpy(color[i], from < 0 ? &BS_FIELD(float, base, f_color[i]) : own->color[from], sizeof(color[i]));
    }
    void *scheme = il2cpp_object_new(k_scheme);
    if (!scheme) return NULL;
    void *name = il2cpp_string_new("SongCoreOverrideColorScheme");
    BS_SET(scheme, f_scheme_id, name), BS_SET(scheme, f_scheme_key, name), BS_SET(scheme, f_scheme_name, name);
    for (int i = 0; i < COLORS; i++) memcpy(&BS_FIELD(float, scheme, f_color[i]), color[i], sizeof(color[i]));
    static const float none[4];
    BS_FIELD(bool, scheme, f_scheme_own_name) = BS_FIELD(bool, scheme, f_scheme_notes) = BS_FIELD(bool, scheme, f_scheme_lights) = true;
    BS_FIELD(bool, scheme, f_scheme_editable) = false;
    BS_FIELD(bool, scheme, f_scheme_boost) = memcmp(color[5], none, sizeof(none)) && memcmp(color[6], none, sizeof(none));
    return scheme;
}
