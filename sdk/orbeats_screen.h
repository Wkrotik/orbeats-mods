// For mods with texts and pictures that float in the room: a flat screen of your own, and pictures from pixels. Call bs_runtime_ready(), ui_ready() and screen_ready() first in start().
// Pointers reach it after screen_pointer(), as they do on a FloatingScreen of BeatSaberMarkupLanguage. Without that it is only to look at.
// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <math.h>
#include "orbeats_ui.h"

#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-function"

#define SCREEN_METHODS(X) \
    X(canvas_mode, "UnityEngine.Canvas", "set_renderMode", 1) X(canvas_channels, "UnityEngine.Canvas", "set_additionalShaderChannels", 1) X(canvas_radius, "HMUI.CurvedCanvasSettings", "SetRadius", 1) \
    X(tr_at, "UnityEngine.Transform", "set_position", 1) X(tr_turn, "UnityEngine.Transform", "set_localEulerAngles", 1) X(font_size, "TMPro.TMP_Text", "set_fontSize", 1) \
    X(tex_pixels, "UnityEngine.Texture2D", "SetPixels32", 1) X(tex_apply, "UnityEngine.Texture2D", "Apply", 0)
#define X(id, cls, name, argc) static BsMethod *m_##id;
SCREEN_METHODS(X)
#undef X
static BsClass *k_canvas, *k_curve, *k_pixel;
static bool screen_ready(void) {
    bool ok = (k_canvas = bs_class("UnityEngine.Canvas")) && (k_curve = bs_class("HMUI.CurvedCanvasSettings")) && (k_pixel = bs_class("UnityEngine.Color32"));
#define X(id, cls, name, argc) ok = ok && (m_##id = bs_method(cls, name, argc));
    SCREEN_METHODS(X)
#undef X
    return ok;
}

struct screen { void *go, *tr; };
// Lets the laser of the menus point at the buttons on it. False when this game has no such part. Nothing in the room can be in its way.
static bool screen_pointer(struct screen *s) {
    BsClass *k = bs_class("VRUIControls.VRGraphicRaycaster"), *k_rays = bs_class("VRUIControls.PhysicsRaycasterWithCache");
    BsMethod *m_new = bs_method("VRUIControls.PhysicsRaycasterWithCache", ".ctor", 0);
    const int f_rays = bs_field("VRUIControls.VRGraphicRaycaster", "_physicsRaycaster"), f_mask = bs_field("VRUIControls.VRGraphicRaycaster", "_blockingMask");
    if (!k || !k_rays || !m_new || f_rays < 0 || f_mask < 0) return false;
    void *rays = il2cpp_object_new(k_rays);
    BS_CODE(m_new, void, void *)(rays, m_new);
    void *caster = CALL(go_add, void *, (void *, void *), s->go, type_object(k));
    if (!caster) return false;
    BS_SET(caster, f_rays, rays);
    BS_FIELD(int, caster, f_mask) = 0;
    return true;
}
static void remove_screen(struct screen *s) { if (bs_alive(s->go)) CALL(remove, void, (void *), s->go); *s = (struct screen){ 0 }; }
// It goes away with the scene that is open now. `turn` is in degrees, `scale` is the size of one unit in meters.
static struct screen new_screen(const char *name, struct vec3 at, struct vec3 turn, float scale, float w, float h) {
    struct screen s = { il2cpp_object_new(k_go), NULL };
    CALL(go_new, void, (void *, void *), s.go, il2cpp_string_new(name));
    void *canvas = CALL(go_add, void *, (void *, void *), s.go, type_object(k_canvas)), *curve = CALL(go_add, void *, (void *, void *), s.go, type_object(k_curve));
    CALL(canvas_mode, void, (void *, int), canvas, 2);  // In the world.
    CALL(canvas_channels, void, (void *, int), canvas, 3);  // What the game's pictures and texts need.
    CALL(canvas_radius, void, (void *, float), curve, 0);
    CALL(go_layer, void, (void *, int), s.go, 5);
    s.tr = CALL(go_tr, void *, (void *), s.go);  // Only now: the canvas gave it another one.
    CALL(size, void, (void *, struct vec2), s.tr, (struct vec2){ w, h });
    CALL(tr_at, void, (void *, struct vec3), s.tr, at), CALL(tr_turn, void, (void *, struct vec3), s.tr, turn);
    CALL(tr_scale, void, (void *, const struct vec3 *), s.tr, &(struct vec3){ scale, scale, scale });
    return s;
}
// A copy of a text of the game, on one line, with a size of its own.
static void *new_text(void *from, void *parent, const char *text, float x, float y, float size, void **go) {
    void *made, *tr = copy_of(from, parent, go ? go : &made), *tmp = within(tr, k_tmp);
    static BsClass *k_score;
    if (!k_score) k_score = bs_class("ScoreUIController");
    void *counts = k_score ? within(tr, k_score) : NULL;
    if (counts) CALL(remove, void, (void *), counts);  // On the text of the score. It would write "0" a moment later, and mods would take the copy for the game's display.
    put(tr, x, y, 100, size * 1.5f);
    CALL(tr_scale, void, (void *, const struct vec3 *), tr, &(struct vec3){ 1, 1, 1 });
    CALL(text_rich, void, (void *, bool), tmp, true), CALL(text_wrap, void, (void *, bool), tmp, false), CALL(text_cut, void, (void *, int), tmp, 0), CALL(text_fit, void, (void *, bool), tmp, false);
    CALL(font_size, void, (void *, float), tmp, size), CALL(text_align, void, (void *, int), tmp, 514);  // The middle
    CALL(text, void, (void *, void *), tmp, il2cpp_string_new(text));
    return tmp;
}
// ---- A page of your own: boxes, words and keys. `from` is any text of the game.
static void *screen_box(void *parent, const char *name, void *sprite, struct rgba color, float x, float y, float w, float h, void **go) {
    void *made, *image = new_image(parent, flat_material(), name, go ? go : (go = &made));
    if (sprite) CALL(sprite, void, (void *, void *), image, sprite);
    CALL(tint, void, (void *, struct rgba), image, color), put(CALL(go_tr, void *, (void *), *go), x, y, w, h);
    return image;
}
static void *screen_words(void *from, void *parent, float x, float y, float size) { return new_text(from, parent, "", x, y, size, NULL); }
static void *screen_key(void *from, void *parent, const char *name, float x, float y, float w, float h, void **label, float size) {  // Something to click on.
    void *go;
    screen_box(parent, name, white_picture(), (struct rgba){ 0.25f, 0.25f, 0.28f, 0.8f }, x, y, w, h, &go);
    void *button = CALL(go_add, void *, (void *, void *), go, type_object(k_button));
    *label = screen_words(from, CALL(go_tr, void *, (void *), go), 0, 0, size);
    return button;
}
// Beside a menu that stands anywhere, and turned to who looks at it. `x` in meters to the right, or below 0 to the left.
static void screen_beside(struct screen *s, void *menu, float x, float y) {
    static BsMethod *m_tr_where, *m_tr_turned;
    if (!m_tr_where) m_tr_where = bs_method("UnityEngine.Transform", "get_position", 0), m_tr_turned = bs_method("UnityEngine.Transform", "get_eulerAngles", 0);
    if (!m_tr_where || !m_tr_turned) return;
    const struct vec3 middle = CALL(tr_where, struct vec3, (void *), menu), turn = CALL(tr_turned, struct vec3, (void *), menu);
    const float way = turn.y * 0.01745329f, z = -0.6f;
    CALL(tr_at, void, (void *, struct vec3), s->tr, (struct vec3){ middle.x + x * cosf(way) + z * sinf(way), middle.y + y, middle.z - x * sinf(way) + z * cosf(way) });
    CALL(tr_turn, void, (void *, struct vec3), s->tr, (struct vec3){ 0, turn.y + (x < 0 ? -40 : 40), 0 });
}
static bool picture_from_pixels(struct picture *p, const uint32_t *abgr, int w, int h) {  // The lowest row first.
    void *texture = il2cpp_object_new(k_texture), *pixels = il2cpp_array_new(k_pixel, (uintptr_t)(w * h));
    if (!texture || !pixels) return false;
    CALL(tex_new, void, (void *, int, int), texture, w, h);
    memcpy(&BS_FIELD(uint32_t, pixels, 0x20), abgr, 4 * (size_t)(w * h));
    CALL(tex_pixels, void, (void *, void *), texture, pixels), CALL(tex_wrap, void, (void *, int), texture, 1), CALL(tex_apply, void, (void *), texture);
    struct { float x, y, w, h; } rect = { 0, 0, (float)w, (float)h };
    struct { float x, y; } middle = { 0.5f, 0.5f };
    void *sprite = ((void *(*)(void *, __typeof__(rect), __typeof__(middle), float, uint32_t, BsMethod *))*(void *const *)m_sprite_new)(texture, rect, middle, 100, 0, m_sprite_new);
    if (!sprite) { CALL(remove, void, (void *), texture); return false; }
    *p = (struct picture){ sprite, texture, hold(sprite), hold(texture) };
    return true;
}
#pragma clang diagnostic pop
