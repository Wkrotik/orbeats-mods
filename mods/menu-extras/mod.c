// Menu Extras: no health warning at the start, and no advertisement for music packs in the main menu.
// It was a part of OrBeats until 0.10.
// SPDX-License-Identifier: GPL-3.0-only
#include "orbeats_helpers.h"

ORB_SWITCH(health, "Skip the health warning", true)
ORB_SWITCH(banner, "Hide the music pack banner", true)

static int f_seconds, f_interaction, f_closing, f_banner, f_button;
static BsMethod *m_object, *m_active;
static void (*o_health)(void *, bool, bool, bool, BsMethod *);
static void (*o_menu)(void *, bool, bool, bool, BsMethod *);

// The warning still opens and closes itself by the game's own way. It only waits a moment instead of asking for a button.
static void hk_health(void *self, bool first, bool added, bool enabling, BsMethod *method) {
    const float seconds = BS_FIELD(float, self, f_seconds);
    if (orb_on(&health) && !BS_FIELD(void *, self, f_closing) && seconds >= 0 && seconds <= 120) {
        BS_FIELD(float, self, f_seconds) = 0.25f;
        BS_FIELD(bool, self, f_interaction) = false;
    }
    o_health(self, first, added, enabling, method);
}

static void show(void *component, bool on) {
    if (!bs_alive(component)) return;
    void *object = BS_CODE(m_object, void *, void *)(component, m_object);
    if (bs_alive(object)) BS_CODE(m_active, void, void *, bool)(object, on, m_active);
}
static void hk_menu(void *self, bool first, bool added, bool enabling, BsMethod *method) {
    static bool hidden;
    o_menu(self, first, added, enabling, method);
    if (!orb_on(&banner) && !hidden) return;  // Never touched: the game decides alone.
    hidden = orb_on(&banner);
    show(BS_FIELD(void *, self, f_button), !hidden);
    show(BS_FIELD(void *, self, f_banner), !hidden);
}

static bool start(void) {
    return (f_seconds = bs_field("HealthWarningViewController", "_duration")) >= 0 && (f_interaction = bs_field("HealthWarningViewController", "_requiresInteraction")) >= 0
        && (f_closing = bs_field("HealthWarningViewController", "_dismissCoroutine")) >= 0 && (f_banner = bs_field("MainMenuViewController", "_musicPackPromoBanner")) >= 0
        && (f_button = bs_field("MainMenuViewController", "_musicPackPromoButton")) >= 0
        && (m_object = bs_method("UnityEngine.Component", "get_gameObject", 0)) && (m_active = bs_method("UnityEngine.GameObject", "SetActive", 1))
        && bs_hook("HealthWarningViewController", "DidActivate", 3, (void *)hk_health, (void **)&o_health)
        && bs_hook("MainMenuViewController", "DidActivate", 3, (void *)hk_menu, (void **)&o_menu);
}
ORB_MOD("Menu Extras", start, &health, &banner)
