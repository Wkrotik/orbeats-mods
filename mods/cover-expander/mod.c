// Cover Expander: the cover of a song fills the background of its page.
// It does what ImageCoverExpander for Quest does (vcmikuu/ImageCoverExpander 6a7e90c, which has no license); the code is our own.
// SPDX-License-Identifier: GPL-3.0-only
#include "orbeats_ui.h"

ORB_NUMBER(brightness, "Brightness", 50, 10, 100, 5, 0, "%")
ORB_NUMBER(solid, "Opacity", 80, 10, 100, 5, 0, "%")

#define FIELDS(X) \
    X(view, "StandardLevelDetailViewController", "_standardLevelDetailView") X(bar, "StandardLevelDetailView", "_levelBar") X(cover, "LevelBar", "_songArtworkImageView") \
    X(one_line, "LevelBar", "_singleLineSongInfoContainer") X(more_lines, "LevelBar", "_multiLineSongInfoContainer") X(skew, "HMUI.ImageView", "_skew")
#define METHODS(X) \
    X(place, "UnityEngine.Transform", "get_localPosition", 0) X(put, "UnityEngine.Transform", "set_localPosition", 1) X(first, "UnityEngine.Transform", "SetAsFirstSibling", 0) \
    X(keep_shape, "UnityEngine.UI.Image", "set_preserveAspect", 1) X(refresh, "HMUI.ImageView", "__Refresh", 0)
#define X(id, cls, name) static int f_##id;
FIELDS(X)
#undef X
#define X(id, cls, name, argc) static BsMethod *m_##id;
METHODS(X)
#undef X

static void *g_done;  // The cover that was changed. The page is made once.
static void move_left(void *go) {  // Where the cover was.
    if (!bs_alive(go)) return;
    void *tr = CALL(go_tr, void *, (void *), go);
    struct vec3 at = CALL(place, struct vec3, (void *), tr);
    at.x -= 14, CALL(put, void, (void *, struct vec3), tr, at);
}
static void (*o_page)(void *, bool, bool, bool, BsMethod *);
static void hk_page(void *self, bool first, bool added, bool enabling, BsMethod *method) {
    o_page(self, first, added, enabling, method);
    void *view = BS_FIELD(void *, self, f_view), *bar = bs_alive(view) ? BS_FIELD(void *, view, f_bar) : NULL, *cover = bs_alive(bar) ? BS_FIELD(void *, bar, f_cover) : NULL;
    if (!bs_alive(cover)) return;
    const float light = orb_number(&brightness) / 100;
    CALL(tint, void, (void *, struct rgba), cover, (struct rgba){ light, light, light, orb_number(&solid) / 100 });
    if (g_done == cover) return;
    void *tr = CALL(comp_tr, void *, (void *), cover);
    g_done = cover, BS_KEEP(g_done);
    move_left(BS_FIELD(void *, bar, f_one_line)), move_left(BS_FIELD(void *, bar, f_more_lines));
    CALL(size, void, (void *, struct vec2), tr, (struct vec2){ 70.5f, 58 }), CALL(put, void, (void *, struct vec3), tr, (struct vec3){ -34.4f, -56, 0 });
    CALL(first, void, (void *), tr);  // Behind everything else.
    CALL(keep_shape, void, (void *, bool), cover, false);
    BS_FIELD(float, cover, f_skew) = 0, CALL(refresh, void, (void *), cover);
}

static bool start(void) {
    bool ok = bs_runtime_ready() && ui_ready();
#define X(id, cls, name) ok = ok && (f_##id = bs_field(cls, name)) >= 0;
    FIELDS(X)
#undef X
#define X(id, cls, name, argc) ok = ok && (m_##id = bs_method(cls, name, argc));
    METHODS(X)
#undef X
    return ok && bs_hook("StandardLevelDetailViewController", "DidActivate", 3, (void *)hk_page, (void **)&o_page);
}
ORB_MOD("Cover Expander", start, &brightness.option, &solid.option)
