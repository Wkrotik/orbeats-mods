// The game's own text field for a page in the menus, with the keyboard it uses everywhere. After BeatSaberMarkupLanguage's "text-field". Include orbeats_ui.h first.
// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "orbeats_ui.h"

#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-function"
#define FIELD_VIEW "HMUI.InputFieldView"
static struct { int global, limit, upper, offset, hint, open; BsMethod *read, *write; } g_field;
static bool field_ready(void) {
    return (g_field.global = bs_field(FIELD_VIEW, "_useGlobalKeyboard")) >= 0 && (g_field.limit = bs_field(FIELD_VIEW, "_textLengthLimit")) >= 0 && (g_field.upper = bs_field(FIELD_VIEW, "_useUppercase")) >= 0
        && (g_field.offset = bs_field(FIELD_VIEW, "_keyboardPositionOffset")) >= 0 && (g_field.hint = bs_field(FIELD_VIEW, "_placeholderText")) >= 0 && (g_field.open = bs_field(FIELD_VIEW, "_hasKeyboardAssigned")) >= 0
        && (g_field.read = bs_method(FIELD_VIEW, "get_text", 0)) && (g_field.write = bs_method(FIELD_VIEW, "set_text", 1));
}
static void *field_of_game(void) {  // One to copy, or NULL.
    static const char *const where[2][2] = { { "EnterPlayerGuestNameViewController", "_nameInputFieldView" }, { "LevelSearchViewController", "_searchTextInputFieldView" } };
    for (int k = 0; k < 2; k++) {
        BsClass *owner = bs_class(where[k][0]);
        const int at = owner ? bs_field(where[k][0], where[k][1]) : -1;
        void *all = at >= 0 ? CALL(all_of_type, void *, (void *), type_object(owner)) : NULL;
        for (int i = 0; all && i < BS_FIELD(int, all, 0x18); i++) {
            void *view = BS_FIELD(void *, all, 0x20 + 8 * (size_t)i), *field = bs_alive(view) ? BS_FIELD(void *, view, at) : NULL;
            if (bs_alive(field)) return field;
        }
    }
    return NULL;
}
// hint: what an empty one says. The keyboard comes below it; `aside` moves it to the side. NULL when the game has none.
static void *new_field(void *parent, const char *hint, int longest, float x, float y, float w, float h, float aside, void **go) {
    void *from = field_of_game(), *made, *tr = from ? copy_of(from, parent, go ? go : &made) : NULL, *field = tr ? within(tr, bs_class(FIELD_VIEW)) : NULL;
    if (!field) return NULL;
    put(tr, x, y, w, h);
    BS_FIELD(bool, field, g_field.global) = true, BS_FIELD(bool, field, g_field.upper) = false, BS_FIELD(int, field, g_field.limit) = longest;
    BS_FIELD(struct vec3, field, g_field.offset) = (struct vec3){ aside, 0, 0 };
    void *empty = BS_FIELD(void *, field, g_field.hint), *label = bs_alive(empty) ? within(CALL(go_tr, void *, (void *), empty), k_tmp) : NULL;
    if (label) CALL(text, void, (void *, void *), label, il2cpp_string_new(hint));
    return field;
}
static bool field_is_open(void *field) { return BS_FIELD(bool, field, g_field.open); }  // The keyboard writes into it.
static void write_field(void *field, const char *text) { BS_CODE(g_field.write, void, void *, void *)(field, il2cpp_string_new(text), g_field.write); }
static void read_field(void *field, char *out, size_t room) {  // As UTF-8.
    void *string = BS_CODE(g_field.read, void *, void *)(field, g_field.read);
    const int n = string ? BS_FIELD(int, string, 0x10) : 0;
    size_t at = 0;
    for (int i = 0; i < n && at + 5 < room; i++) {
        uint32_t c = BS_FIELD(uint16_t, string, 0x14 + 2 * i), low = i + 1 < n ? BS_FIELD(uint16_t, string, 0x16 + 2 * i) : 0;
        if (c >= 0xD800 && c < 0xDC00 && low >= 0xDC00 && low < 0xE000) c = 0x10000 + ((c - 0xD800) << 10) + (low - 0xDC00), i++;
        else if (c >= 0xD800 && c < 0xE000) c = 0xFFFD;
        if (c < 0x80) out[at++] = (char)c;
        else if (c < 0x800) out[at++] = (char)(0xC0 | c >> 6), out[at++] = (char)(0x80 | (c & 63));
        else if (c < 0x10000) out[at++] = (char)(0xE0 | c >> 12), out[at++] = (char)(0x80 | (c >> 6 & 63)), out[at++] = (char)(0x80 | (c & 63));
        else out[at++] = (char)(0xF0 | c >> 18), out[at++] = (char)(0x80 | (c >> 12 & 63)), out[at++] = (char)(0x80 | (c >> 6 & 63)), out[at++] = (char)(0x80 | (c & 63));
    }
    out[at] = 0;
}
#pragma clang diagnostic pop
