// The rounded background of the game's own windows, for pages that lie on top of others. Include orbeats_ui.h first.
// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "orbeats_ui.h"

#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-function"
// After BeatSaberMarkupLanguage's "round-rect-panel": the sprite RoundRect10, whose corners keep their size. A plain dark page where the game has none.
static void panel_look(void *image) {
    static const char want[] = "RoundRect10";
    BsClass *k_sprite = bs_class("UnityEngine.Sprite");
    BsMethod *m_type = bs_method("UnityEngine.UI.Image", "set_type", 1);
    void *all = k_sprite && m_type ? CALL(all_of_type, void *, (void *), type_object(k_sprite)) : NULL, *round = NULL;
    for (int i = 0; all && !round && i < BS_FIELD(int, all, 0x18); i++) {
        void *one = BS_FIELD(void *, all, 0x20 + 8 * (size_t)i), *name = CALL(name_of, void *, (void *), one);
        if (!name || BS_FIELD(int, name, 0x10) != (int)sizeof(want) - 1) continue;
        size_t k = 0;
        while (k < sizeof(want) - 1 && BS_FIELD(uint16_t, name, 0x14 + 2 * k) == want[k]) k++;
        if (k == sizeof(want) - 1) round = one;
    }
    if (round) CALL(sprite, void, (void *, void *), image, round), BS_CODE(m_type, void, void *, int)(image, 1, m_type);  // Sliced
    else {
        void *white = white_picture();
        if (white) CALL(sprite, void, (void *, void *), image, white);
        bs_log("NOT FOUND the game's picture RoundRect10");
    }
    CALL(tint, void, (void *, struct rgba), image, (struct rgba){ 0.07f, 0.08f, 0.1f, 1 });  // Not clear, so that the page below can't be seen.
}
#pragma clang diagnostic pop
