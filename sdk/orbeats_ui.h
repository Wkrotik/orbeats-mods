// For mods with buttons, texts and pictures in the game's menus. They are copies of the game's own, so they look and work the same.
// Call bs_runtime_ready() and ui_ready() first in start(), and hook "UnityEngine.UI.Button" "OnPointerClick" to hear of clicks.
// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "orbeats_helpers.h"

#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-function"

struct vec2 { float x, y; };
struct rgba { float r, g, b, a; };
#define UI_METHODS(X) \
    X(clone, "UnityEngine.Object", "Internal_CloneSingleWithParent", 3) \
    X(all_of_type, "UnityEngine.Resources", "FindObjectsOfTypeAll", 1) \
    X(name_of, "UnityEngine.Object", "get_name", 0) \
    X(go_new, "UnityEngine.GameObject", ".ctor", 1) \
    X(go_add, "UnityEngine.GameObject", "AddComponent", 1) \
    X(go_active, "UnityEngine.GameObject", "SetActive", 1) \
    X(go_layer, "UnityEngine.GameObject", "set_layer", 1) \
    X(go_tr, "UnityEngine.GameObject", "get_transform", 0) \
    X(comp_go, "UnityEngine.Component", "get_gameObject", 0) \
    X(comp_tr, "UnityEngine.Component", "get_transform", 0) \
    X(comp_children, "UnityEngine.Component", "GetComponentsInChildren", 2) \
    X(tr_parent, "UnityEngine.Transform", "get_parent", 0) \
    X(tr_attach, "UnityEngine.Transform", "SetParent", 2) \
    X(tr_last, "UnityEngine.Transform", "SetAsLastSibling", 0) \
    X(tr_scale, "UnityEngine.Transform", "set_localScale_Injected", 1) \
    X(anchor_min, "UnityEngine.RectTransform", "set_anchorMin", 1) \
    X(anchor_max, "UnityEngine.RectTransform", "set_anchorMax", 1) \
    X(pivot, "UnityEngine.RectTransform", "set_pivot", 1) \
    X(position, "UnityEngine.RectTransform", "set_anchoredPosition", 1) \
    X(size, "UnityEngine.RectTransform", "set_sizeDelta", 1) \
    X(material, "UnityEngine.UI.Graphic", "set_material", 1) \
    X(tint, "UnityEngine.UI.Graphic", "set_color", 1) \
    X(sprite, "UnityEngine.UI.Image", "set_sprite", 1) \
    X(text, "TMPro.TMP_Text", "set_text", 1) \
    X(text_color, "TMPro.TMP_Text", "set_color", 1) \
    X(text_align, "TMPro.TMP_Text", "set_alignment", 1) \
    X(text_rich, "TMPro.TMP_Text", "set_richText", 1) \
    X(text_wrap, "TMPro.TMP_Text", "set_enableWordWrapping", 1) \
    X(text_cut, "TMPro.TMP_Text", "set_overflowMode", 1) \
    X(text_fit, "TMPro.TMP_Text", "set_enableAutoSizing", 1) \
    X(text_min, "TMPro.TMP_Text", "set_fontSizeMin", 1) \
    X(text_max, "TMPro.TMP_Text", "set_fontSizeMax", 1) \
    X(tex_new, "UnityEngine.Texture2D", ".ctor", 2) \
    X(tex_wrap, "UnityEngine.Texture", "set_wrapMode", 1) \
    X(tex_load, "UnityEngine.ImageConversion", "LoadImage", 2) \
    X(sprite_new, "UnityEngine.Sprite", "Create", 5) \
    X(remove, "UnityEngine.Object", "DestroyImmediate", 1) \
    X(flags, "UnityEngine.Object", "set_hideFlags", 1)
#define UI_CLASSES(X) \
    X(go, "UnityEngine.GameObject") X(material, "UnityEngine.Material") X(image, "HMUI.ImageView") X(button, "UnityEngine.UI.Button") \
    X(tmp, "TMPro.TextMeshProUGUI") X(localized, "BGLib.Polyglot.LocalizedTextMeshProUGUI") X(texture, "UnityEngine.Texture2D") X(byte, "System.Byte")
#define X(id, cls, name, argc) static BsMethod *m_##id;
UI_METHODS(X)
#undef X
#define X(id, name) static BsClass *k_##id;
UI_CLASSES(X)
#undef X
#define CALL(id, ret, types, ...) BS_CODE(m_##id, ret, BS_ARGS types)(__VA_ARGS__, m_##id)  // CALL(tr_scale, void, (void *, struct vec3 *), tr, &small)
#define BS_ARGS(...) __VA_ARGS__

static bool ui_ready(void) {
    bool ok = true;
#define X(id, cls, name, argc) ok = ok && (m_##id = bs_method(cls, name, argc));
    UI_METHODS(X)
#undef X
#define X(id, name) ok = ok && (k_##id = bs_class(name));
    UI_CLASSES(X)
#undef X
    return ok;
}

// ---- Objects
static void *type_object(BsClass *k) { return il2cpp_type_get_object(il2cpp_class_get_type(k)); }
static void *within(void *component, BsClass *k) {
    void *all = CALL(comp_children, void *, (void *, void *, bool), component, type_object(k), true);
    return all && BS_FIELD(int, all, 0x18) > 0 ? BS_FIELD(void *, all, 0x20) : NULL;
}
static void activate(void *go, bool on) { if (bs_alive(go)) CALL(go_active, void, (void *, bool), go, on); }
static void put(void *tr, float x, float y, float w, float h) {  // From the middle of the parent.
    const struct vec2 middle = { 0.5f, 0.5f };
    CALL(anchor_min, void, (void *, struct vec2), tr, middle);
    CALL(anchor_max, void, (void *, struct vec2), tr, middle);
    CALL(pivot, void, (void *, struct vec2), tr, middle);
    CALL(position, void, (void *, struct vec2), tr, (struct vec2){ x, y });
    CALL(size, void, (void *, struct vec2), tr, (struct vec2){ w, h });
}
static void *flat_material(void) {  // The others would glow.
    void *all = CALL(all_of_type, void *, (void *), type_object(k_material));
    static const char want[] = "UINoGlow";
    for (int i = 0; all && i < BS_FIELD(int, all, 0x18); i++) {
        void *one = BS_FIELD(void *, all, 0x20 + 8 * (size_t)i), *name = CALL(name_of, void *, (void *), one);
        if (!name || BS_FIELD(int, name, 0x10) != (int)sizeof(want) - 1) continue;
        size_t k = 0;
        while (k < sizeof(want) - 1 && BS_FIELD(uint16_t, name, 0x14 + 2 * k) == want[k]) k++;
        if (k == sizeof(want) - 1) return one;
    }
    return NULL;
}
static void *new_image(void *parent, void *material, const char *name, void **go) {
    *go = il2cpp_object_new(k_go);
    CALL(go_new, void, (void *, void *), *go, il2cpp_string_new(name));
    void *image = CALL(go_add, void *, (void *, void *), *go, type_object(k_image));
    CALL(go_layer, void, (void *, int), *go, 5);
    CALL(tr_attach, void, (void *, void *, bool), CALL(go_tr, void *, (void *), *go), parent, false);
    CALL(material, void, (void *, void *), image, material);
    return image;
}
static void *copy_of(void *component, void *parent, void **go) {
    *go = CALL(clone, void *, (void *, void *, bool), CALL(comp_go, void *, (void *), component), parent, false);
    void *tr = CALL(go_tr, void *, (void *), *go), *old = within(tr, k_localized);
    if (old) CALL(remove, void, (void *), old);  // It would write the game's own text again.
    return tr;
}
// The game's button keeps room for its own words, so shorter ones would be beside it. It may also be off at this moment. After BeatSaberMarkupLanguage.
static void free_button(void *tr, void *button) {
    static BsClass *k_room;
    static BsMethod *m_usable;
    if (!k_room) k_room = bs_class("UnityEngine.UI.LayoutElement"), m_usable = bs_method("UnityEngine.UI.Selectable", "set_interactable", 1);
    void *all = k_room ? CALL(comp_children, void *, (void *, void *, bool), tr, type_object(k_room), true) : NULL;
    for (int i = 0; all && i < BS_FIELD(int, all, 0x18); i++) {
        void *room = BS_FIELD(void *, all, 0x20 + 8 * (size_t)i);
        if (room && CALL(comp_tr, void *, (void *), room) != tr) CALL(remove, void, (void *), room);
    }
    if (m_usable && button) CALL(usable, void, (void *, bool), button, true);
}
static void *new_button(void *from, void *parent, const char *text, float x, float y, float w, float h, void **go, void **label) {
    void *made, *tr = copy_of(from, parent, go ? go : &made), *tmp = within(tr, k_tmp);
    put(tr, x, y, w, h);
    if (tmp) CALL(text, void, (void *, void *), tmp, il2cpp_string_new(text));
    if (label) *label = tmp;
    void *button = within(tr, k_button);
    free_button(tr, button);
    return button;
}

// ---- Pictures
// Neither the garbage collector nor a change of scenes takes it away.
static uint32_t hold(void *object) {
    CALL(flags, void, (void *, int), object, 32);  // DontUnloadUnusedAsset
    return il2cpp_gchandle_new(object, false);
}
struct picture { void *sprite, *texture; uint32_t sprite_handle, texture_handle; };
static void forget_picture(struct picture *p) {
    if (bs_alive(p->sprite)) CALL(remove, void, (void *), p->sprite);
    if (bs_alive(p->texture)) CALL(remove, void, (void *), p->texture);
    if (p->sprite_handle) il2cpp_gchandle_free(p->sprite_handle), il2cpp_gchandle_free(p->texture_handle);
    *p = (struct picture){ 0 };
}
static uint32_t big_endian(const uint8_t *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }
static bool picture_with_size(struct picture *p, const uint8_t *png, size_t size, uint32_t wide, uint32_t high) {  // Of a PNG or JPEG.
    void *texture = il2cpp_object_new(k_texture), *bytes = il2cpp_array_new(k_byte, size);
    if (!texture || !bytes) return false;
    BS_CODE(m_tex_new, void, void *, int, int)(texture, 2, 2, m_tex_new);
    memcpy(&BS_FIELD(uint8_t, bytes, 0x20), png, size);
    if (!BS_CODE(m_tex_load, bool, void *, void *)(texture, bytes, m_tex_load)) { CALL(remove, void, (void *), texture); return false; }
    BS_CODE(m_tex_wrap, void, void *, int)(texture, 1, m_tex_wrap);  // Clamp
    struct { float x, y, w, h; } rect = { 0, 0, (float)wide, (float)high };
    struct { float x, y; } middle = { 0.5f, 0.5f };
    void *sprite = ((void *(*)(void *, __typeof__(rect), __typeof__(middle), float, uint32_t, BsMethod *))*(void *const *)m_sprite_new)(texture, rect, middle, 100, 0, m_sprite_new);
    if (!sprite) { CALL(remove, void, (void *), texture); return false; }
    *p = (struct picture){ sprite, texture, hold(sprite), hold(texture) };
    return true;
}
static bool make_picture(struct picture *p, const uint8_t *png, size_t size) {
    if (size < 24 || memcmp(png, "\x89PNG\r\n\x1a\n", 8)) return false;
    const uint32_t wide = big_endian(png + 16), high = big_endian(png + 20);
    return wide && high && wide <= 512 && high <= 512 && picture_with_size(p, png, size, wide, high);
}
// The picture in `p`, made again when the game has thrown it away. For a PNG that is a part of the mod.
static void *picture_of(struct picture *p, const uint8_t *png, size_t size) {
    if (!bs_alive(p->sprite)) forget_picture(p), make_picture(p, png, size);
    return p->sprite;
}
static void *white_picture(void) {  // An image without a sprite is not bent like the rest of a page.
    static struct picture white;
    static const uint8_t dot[] = {  // A white PNG of 1 x 1.
        0x89, 'P', 'N', 'G', '\r', '\n', 0x1a, '\n', 0, 0, 0, 13, 'I', 'H', 'D', 'R', 0, 0, 0, 1, 0, 0, 0, 1, 8, 0, 0, 0, 0, 0x3a, 0x7e, 0x9b, 0x55,
        0, 0, 0, 10, 'I', 'D', 'A', 'T', 0x78, 0xda, 0x63, 0xf8, 0x0f, 0x00, 0x01, 0x01, 0x01, 0x00, 0x1c, 0xb0, 0x8c, 0x99, 0, 0, 0, 0, 'I', 'E', 'N', 'D', 0xae, 0x42, 0x60, 0x82 };
    return picture_of(&white, dot, sizeof(dot));
}
#pragma clang diagnostic pop
