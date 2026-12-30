// Mod Settings: a page with a button for every mod that has options (orbeats_mod.h, and struct bs_settings in orbeats_files.h). A button opens them. It is left of
// the main menu, as on PC and Quest, and beside the songs, behind the button "Mods" above the game's own tabs. Made of copies of the game's own controls.
// Layout and behaviour follow BeatSaberMarkupLanguage for PC (MIT, LICENSE.upstream), bf33f2e132c5a26f61024516fb6a36809006956c: Tags/Settings/GenericSliderSettingTag.cs and
// ColorSettingTag.cs, Tags/ModalColorPickerTag.cs, Views/gameplay-setup.bsml.
// SPDX-License-Identifier: GPL-3.0-only
#include "orbeats_files.h"
#include "orbeats_panel.h"

#define PROMPT "SimpleDialogPromptViewController"
#define SLIDER "HMUI.RangeValuesTextSlider"
#define FLOW "HMUI.FlowCoordinator"
#define MAIN "MainFlowCoordinator"
#define METHODS(X) \
    X(destroy, "UnityEngine.Object", "Destroy", 1) \
    X(is_on, "UnityEngine.GameObject", "get_activeSelf", 0) \
    X(tr_find, "UnityEngine.Transform", "Find", 1) \
    X(tr_count, "UnityEngine.Transform", "get_childCount", 0) \
    X(tr_child, "UnityEngine.Transform", "GetChild", 1) \
    X(can_hit, "UnityEngine.UI.Graphic", "set_raycastTarget", 1) \
    X(usable, "UnityEngine.UI.Selectable", "set_interactable", 1) \
    X(set_on, "UnityEngine.UI.Toggle", "SetIsOnWithoutNotify", 1) \
    X(raycaster, "HMUI.ViewController", "get_graphicRaycaster", 0) \
    X(set_left, "HMUI.FlowCoordinator", "SetLeftScreenViewController", 2) \
    X(youngest, "HMUI.FlowCoordinator", "YoungestChildFlowCoordinatorOrSelf", 0) \
    X(prompt_init, "SimpleDialogPromptViewController", "Init", 6) \
    X(slider_usable, "HMUI.RangeValuesTextSlider", "set_interactable", 1) \
    X(slider_steps, "HMUI.TextSlider", "set_numberOfSteps", 1) \
    X(slider_set, "HMUI.TextSlider", "set_normalizedValue", 1) \
    X(slider_draw, "HMUI.TextSlider", "Refresh", 0) \
    X(rgb_set, "RGBPanelController", "set_color", 1) \
    X(hsv_set, "HSVPanelController", "set_color", 1) \
    X(hsv_get, "HSVPanelController", "get_color", 0)
#define X(id, cls, name, argc) static BsMethod *m_##id;
METHODS(X)
#undef X

#define FIELDS(X) \
    X(main_menu, MAIN, "_mainMenuViewController") \
    X(prompt, MAIN, "_simpleDialogPromptViewController") \
    X(left, FLOW, "_providedLeftScreenViewController") \
    X(left_now, FLOW, "_leftScreenViewController") \
    X(screens, FLOW, "_screenSystem") \
    X(left_screen, "HMUI.ScreenSystem", "_leftScreen") \
    X(on_screen, "HMUI.Screen", "_rootViewController") \
    X(active, "HMUI.ViewController", "_isActivated") \
    X(physics, "VRUIControls.VRGraphicRaycaster", "_physicsRaycaster") \
    X(buttons, PROMPT, "_buttons") \
    X(less, "StepValuePicker", "_decButton") \
    X(more, "StepValuePicker", "_incButton") \
    X(value, "StepValuePicker", "_valueText") \
    X(slider_now, "HMUI.TextSlider", "_normalizedValue") \
    X(slider_drag, "HMUI.TextSlider", "_enableDragging") \
    X(slider_low, SLIDER, "_minValue") \
    X(slider_high, SLIDER, "_maxValue") \
    X(colors_rgb, "EditColorSchemeController", "_rgbPanelController") \
    X(colors_hsv, "EditColorSchemeController", "_hsvPanelController") \
    X(rgb, "RGBPanelController", "_color")
#define X(id, cls, name) static int f_##id;
FIELDS(X)
#undef X

#define CLASSES(X) \
    X(prompt, "SimpleDialogPromptViewController") \
    X(rect, "UnityEngine.RectTransform") \
    X(raw_image, "UnityEngine.UI.RawImage") \
    X(stepper, "NamedIntListSettingsController") \
    X(picker, "StepValuePicker") \
    X(switch, "HMUI.AnimatedSwitchView") \
    X(toggle, "HMUI.ToggleWithCallbacks") \
    X(slider, "HMUI.RangeValuesTextSlider") \
    X(slider_format, "HMUI.CustomFormatRangeValuesSlider") \
    X(slider_percent, "HMUI.PercentSlider") \
    X(colors, "EditColorSchemeController") \
    X(rgb, "RGBPanelController") \
    X(hsv, "HSVPanelController")
#define X(id, name) static BsClass *k_##id;
CLASSES(X)
#undef X

static void *str(const char *text) { return il2cpp_string_new(text); }
static int array_len(void *a) { return a ? BS_FIELD(int, a, 0x18) : 0; }
static void *item(void *a, int i) { return i < array_len(a) ? BS_FIELD(void *, a, 0x20 + 8 * i) : NULL; }
static void *go_of(void *component) { return CALL(comp_go, void *, (void *), component); }
static void *tr_of(void *component) { return CALL(comp_tr, void *, (void *), component); }
static void *tr_of_go(void *go) { return CALL(go_tr, void *, (void *), go); }
static void *all_of(BsClass *k) { return CALL(all_of_type, void *, (void *), type_object(k)); }
static void set_text(void *tmp, const char *text) { if (bs_alive(tmp)) CALL(text, void, (void *, void *), tmp, str(text)); }
static void press_on(void *button) { if (bs_alive(button)) CALL(usable, void, (void *, bool), button, true); }

static bool is_named(void *obj, const char *want) {
    void *s = CALL(name_of, void *, (void *), obj);
    int len = (int)strlen(want), i = 0;
    if (!s || BS_FIELD(int, s, 0x10) != len) return false;
    while (i < len && BS_FIELD(uint16_t, s, 0x14 + 2 * i) == (uint8_t)want[i]) i++;
    return i == len;
}

// ---------------------------------------------------------------- the loaded mods that have settings

enum { MAX_MODS = 66, MAX_ROWS = 34, MODS_SHOWN = 12, ROWS_SHOWN = 8, LONG_LIST = 8 };  // LONG_LIST: a choice with more values gets a slider.
static const char *const presets[] = { "Game default", "Balanced", "Performance", "Custom" };
static const struct bs_settings *g_mod[MAX_MODS];
static int g_mods;

static void add_mod(const struct bs_settings *mod) {
    for (int i = 0; i < g_mods; i++) if (g_mod[i] == mod || (g_mod[i]->list[0].name && mod->list[0].value && g_mod[i]->list[0].value == mod->list[0].value)) return;  // OrBeats has put its rows and its options together.
    if (g_mods == MAX_MODS) { bs_log("NOT SHOWN %s: too many mods", mod->title); return; }
    int at = g_mods++;
    for (; at > 0 && strcmp(g_mod[at - 1]->title, mod->title) > 0; at--) g_mod[at] = g_mod[at - 1];
    g_mod[at] = mod;
}
static void find_mods(void) {  // Once: the pages count on the order.
    const struct bs_settings *mod;
    if (g_mods) return;
    for (int i = 0; (mod = orb->rows(i)); i++) add_mod(mod);
    // Mods with rows of their own, and other plugins. The system's list of modules does not have them (2026-12-27), but their handles answer.
    for (int h = 0; h < 1024; h++)
        if (mod = NULL, sceKernelDlsym(h, BS_SETTINGS_NAME, (void **)&mod) == 0 && mod && !memcmp(mod->mark, BS_SETTINGS_MARK, sizeof(BS_SETTINGS_MARK)) && mod->title && mod->list[0].name) add_mod(mod);
}

// ---------------------------------------------------------------- the pages

struct row {
    const struct bs_setting *setting;
    const struct orb_option *option;  // NULL when only the functions of `setting` know the values.
    int number;                       // In the list of its mod.
    void *go, *name;
    void *text, *less, *more;         // For < value >
    void *view, *toggle;              // For a switch
    void *image;                      // For a picture
    void *slider;                     // For a number and a long list
    void *sample, *change;            // For a color
};
struct part { void *go, *button; };
static struct page {
    void *owner;                      // The flow coordinator that it was made for.
    void *view, *tr, *look;           // look: the button that the others are copies of.
    struct part mod[MAX_MODS], prev, next, back, reset, more, picker, choice[4];
    struct row row[MAX_ROWS];
    int rows, open, first_mod, first_row;  // open: which mod, or -1 for the list.
    bool expanded;                    // The list of presets.
    struct {                          // The page for a color.
        void *go, *rgb, *hsv, *sample, *ok, *cancel;
        int row, before;              // row: whose color, or -1.
        struct rgba seen, seen_hsv;   // What both parts said in the last frame.
    } color;
} g_main, g_beside;                   // Left of the main menu, and beside the songs.
static struct { void *view, *button, *flow; } g_tab;  // The game's page beside the songs, and our button on it. flow: where g_beside is shown.
static void keep_pages(void) { BS_KEEP(g_main), BS_KEEP(g_beside), BS_KEEP(g_tab); }

// A slider changes with every step of the hand. The file is written when it has been still for a moment.
static struct { const struct bs_settings *mod; int row; uint64_t due; } g_unsaved;
static void save_now(void) {
    if (!g_unsaved.mod) return;
    const struct orb_option *o = orb->option(g_unsaved.mod, g_unsaved.row);
    if (o) orb->option_set(g_unsaved.mod, g_unsaved.row, o->now, true);
    g_unsaved.mod = NULL;
}
static void save_soon(const struct bs_settings *mod, int row) {
    if (g_unsaved.mod != mod) save_now();
    g_unsaved.mod = mod, g_unsaved.row = row, g_unsaved.due = sceKernelGetProcessTime() + 500000;
}

// Sizes are the game's: a side screen is 120 x 80. x counts from the middle, y down from the top.
static void corners(void *tr, struct vec2 low, struct vec2 high, struct vec2 pivot, struct vec2 at, struct vec2 size) {
    CALL(anchor_min, void, (void *, struct vec2), tr, low);
    CALL(anchor_max, void, (void *, struct vec2), tr, high);
    CALL(pivot, void, (void *, struct vec2), tr, pivot);
    CALL(position, void, (void *, struct vec2), tr, at);
    CALL(size, void, (void *, struct vec2), tr, size);
}
static void place(void *tr, float x, float y, float w, float h) {
    const struct vec2 top = { 0.5f, 1 };
    corners(tr, top, top, (struct vec2){ 0.5f, 0.5f }, (struct vec2){ x, -y }, (struct vec2){ w, h });
}
static void *new_box(void *parent, const char *name, void **go) {
    *go = il2cpp_object_new(k_go);
    CALL(go_new, void, (void *, void *), *go, str(name));
    CALL(go_add, void *, (void *, void *), *go, type_object(k_rect));
    CALL(go_layer, void, (void *, int), *go, 5);
    void *tr = tr_of_go(*go);
    CALL(tr_attach, void, (void *, void *, bool), tr, parent, false);
    return tr;
}
// Long texts get smaller, then are cut off with dots.
static void fit(void *tmp) {
    CALL(text_wrap, void, (void *, bool), tmp, false);
    CALL(text_min, void, (void *, float), tmp, 2);
    CALL(text_max, void, (void *, float), tmp, 4);
    CALL(text_fit, void, (void *, bool), tmp, true);
    CALL(text_cut, void, (void *, int), tmp, 1);
}
static struct part add_button(void *look, void *parent, const char *text, float x, float y, float w, float h) {
    struct part made;
    made.go = CALL(clone, void *, (void *, void *, bool), go_of(look), parent, false);
    void *tr = tr_of_go(made.go), *tmp = within(tr, k_tmp);
    place(tr, x, y, w, h);
    if (tmp) fit(tmp), set_text(tmp, text);
    made.button = within(tr, k_button);
    free_button(tr, made.button);
    activate(made.go, true);  // The one of the game may be hidden.
    return made;
}

// ---------------------------------------------------------------- rows

// The game's own rows, copied from its settings. For a switch: one that no code of the game is attached to.
static void *find_row(bool is_switch) {
    void *all = all_of(is_switch ? k_switch : k_stepper);
    for (int i = 0; i < array_len(all); i++) {
        void *tr = tr_of(item(all, i));
        if (is_switch) tr = CALL(tr_parent, void *, (void *), tr);
        if (tr && is_named(tr, is_switch ? "EnableFPSCounterSetting" : "AntialiasingLevel")) return go_of(tr);
    }
    bs_log("NOT FOUND the game's %s row", is_switch ? "switch" : "value");
    return NULL;
}
// The sliders for the angle of the sabers, or another one with < and >. The time in practice looks different, so it is not among them.
static void *find_slider(void) {
    static void *g_slider;  // Once: later there are our own copies among them.
    if (bs_alive(g_slider)) return g_slider;
    BsClass *const kinds[] = { k_slider_format, k_slider_percent };
    for (int k = 0; k < 2; k++) {
        void *all = all_of(kinds[k]);
        for (int i = 0; i < array_len(all); i++) if (bs_alive(item(all, i))) { g_slider = item(all, i), BS_KEEP(g_slider); return g_slider; }
    }
    static bool said;
    if (!said) bs_log("NOT FOUND a slider of the game, long lists have < and >");
    said = true;
    return NULL;
}

// The few settings that the game reads only when it starts: a word about it appears next to one that was changed, and goes away when it is changed back.
static void name_row(struct row *r, const char *value) {
    static struct { const struct bs_setting *setting; char value[8]; } first[8];
    char label[128];
    int i = 0;
    while (i < 8 && first[i].setting && first[i].setting != r->setting) i++;
    if (i < 8 && !first[i].setting) first[i].setting = r->setting, snprintf(first[i].value, sizeof(first[i].value), "%s", value);
    snprintf(label, sizeof(label), "%s%s", r->setting->name, i < 8 && strcmp(first[i].value, value) ? " <size=75%><color=#FFD42A>from the next start</color></size>" : "");
    set_text(r->name, label);
}
static struct rgba color_of(const struct orb_option *o) { return (struct rgba){ orb_part(o, 0), orb_part(o, 1), orb_part(o, 2), 1 }; }
static void (*o_switch)(void *, bool, BsMethod *);
static BsMethod *g_switch_method;

static void refresh(struct row *r) {
    if (!bs_alive(r->go)) return;
    if (r->image) { r->setting->picture(r->image); return; }
    if (r->sample) { CALL(tint, void, (void *, struct rgba), r->sample, color_of(r->option)); return; }
    if (r->slider) {
        CALL(slider_set, void, (void *, float), r->slider, (float)r->option->now / (float)(r->option->count - 1));
        CALL(slider_draw, void, (void *), r->slider);  // The value may be the same as in the game's slider, whose text is still there.
        return;
    }
    char value[96] = "";
    r->setting->value(value, sizeof(value));
    if (r->setting->at_start && r->name) name_row(r, value);
    if (r->text) { set_text(r->text, value); return; }
    bool on = !strcmp(value, "On");
    CALL(set_on, void, (void *, bool), r->toggle, on);
    o_switch(r->view, on, g_switch_method);  // Moves the knob.
}

// Takes the space between the rows and the Back button.
static void add_picture(struct page *p, struct row *r, float top) {
    void *look = flat_material();  // Others would light up the menu.
    if (!look) { bs_log("NOT SHOWN %s: no UINoGlow material", r->setting->name); return; }
    r->go = il2cpp_object_new(k_go);
    CALL(go_new, void, (void *, void *), r->go, str(r->setting->name));
    r->image = CALL(go_add, void *, (void *, void *), r->go, type_object(k_raw_image));
    void *tr = tr_of_go(r->go);
    CALL(go_layer, void, (void *, int), r->go, 5);
    CALL(tr_attach, void, (void *, void *, bool), tr, p->tr, false);
    CALL(material, void, (void *, void *), r->image, look);
    CALL(can_hit, void, (void *, bool), r->image, false);
    const float h = 68 - top;
    place(tr, 0, top + h / 2, h * 16 / 9, h);
    p->rows++;
}
static void add_slider(struct row *r, void *tr, void *from) {
    const struct vec2 low = { 1, 0 }, high = { 1, 1 };
    void *go = CALL(clone, void *, (void *, void *, bool), go_of(from), tr, false), *own = tr_of_go(go);
    r->slider = within(own, k_slider);
    corners(own, low, high, (struct vec2){ 1, 0.5f }, (struct vec2){ 0, 0 }, (struct vec2){ 58, 0 });
    BS_FIELD(float, r->slider, f_slider_low) = 0, BS_FIELD(float, r->slider, f_slider_high) = (float)(r->option->count - 1);
    BS_FIELD(bool, r->slider, f_slider_drag) = true;
    CALL(go_active, void, (void *, bool), go, true);
    CALL(slider_usable, void, (void *, bool), r->slider, true);
    CALL(slider_steps, void, (void *, int), r->slider, r->option->count);
}
static void add_row(struct page *p, struct row *r, void *from, void *slider, float y) {
    r->go = CALL(clone, void *, (void *, void *, bool), from, p->tr, false);
    void *tr = tr_of_go(r->go), *old;
    // These would write the game's own setting and name into the row.
    if ((old = within(tr, k_stepper))) CALL(remove, void, (void *), old);
    if ((old = within(tr, k_localized))) CALL(remove, void, (void *), old);
    void *name = CALL(tr_find, void *, (void *, void *), tr, str("NameText"));
    r->name = name ? within(name, k_tmp) : NULL;
    if (r->name) fit(r->name), set_text(r->name, r->setting->name);
    place(tr, 0, y, 106, 7);
    p->rows++;
    if (r->setting->is_switch) {
        r->view = within(tr, k_switch);
        r->toggle = within(tr, k_toggle);  // The view itself looks for it only when it is first shown.
        return;
    }
    if (name) CALL(size, void, (void *, struct vec2), name, (struct vec2){ -60, 0 });
    void *picker = within(tr, k_picker);
    const bool is_color = r->option && orb_is_color(r->option);
    if (is_color || slider) {
        activate(go_of(picker), false);
        if (!is_color) { add_slider(r, tr, slider); return; }
        void *go;
        r->sample = new_image(tr, flat_material(), "Color", &go);
        panel_look(r->sample);
        CALL(can_hit, void, (void *, bool), r->sample, false);
        place(tr_of_go(go), 19, 3.5f, 12, 5);
        r->change = add_button(p->look, tr, "Change", 40, 3.5f, 26, 6.4f).button;
        return;
    }
    r->text = BS_FIELD(void *, picker, f_value), r->less = BS_FIELD(void *, picker, f_less), r->more = BS_FIELD(void *, picker, f_more);
    fit(r->text);
    CALL(size, void, (void *, struct vec2), tr_of(picker), (struct vec2){ 58, 0 });  // File names are longer than numbers.
    press_on(r->less), press_on(r->more);
}
static void make_rows(struct page *p) {  // Of the open mod. Those of the one before go.
    for (int i = 0; i < p->rows; i++) if (bs_alive(p->row[i].go)) activate(p->row[i].go, false), CALL(destroy, void, (void *), p->row[i].go);
    memset(p->row, 0, sizeof(p->row)), p->rows = 0;
    if (p->open < 0) return;
    const struct bs_settings *mod = g_mod[p->open];
    void *from[2] = { NULL, NULL }, *slider = NULL;
    bool looked[2] = { false, false }, looked_slider = false;
    const bool preset = orb->preset(mod) >= 0;  // Then the first row is the list of presets.
    for (int i = preset, n = 0; mod->list[i].name; i++) {
        const struct bs_setting *s = &mod->list[i];
        if (p->rows == MAX_ROWS) { bs_log("NOT SHOWN %s: %s", mod->title, s->name); break; }
        struct row *r = &p->row[p->rows];
        *r = (struct row){ .setting = s, .option = orb->option(mod, i), .number = i };
        if (s->is_picture) { add_picture(p, r, 16 + (float)(n % ROWS_SHOWN) * 8); break; }
        const bool on = s->is_switch, slides = r->option && (orb_is_number(r->option) || (r->option->values && r->option->count > LONG_LIST));
        if (!looked[on]) from[on] = find_row(on), looked[on] = true;
        if (slides && !looked_slider) slider = find_slider(), looked_slider = true;
        if (!from[on]) { bs_log("NOT SHOWN %s: %s", mod->title, s->name); continue; }
        add_row(p, r, from[on], slides ? slider : NULL, (preset ? 24 : 16) + (float)(n % ROWS_SHOWN) * 7);
        n++;
    }
}

// ---------------------------------------------------------------- what is shown

static void color_end(struct page *p, bool keep) {
    if (p->color.row < 0) return;
    const struct row *r = &p->row[p->color.row];
    orb->option_set(g_mod[p->open], r->number, keep ? r->option->now : p->color.before, true);
    p->color.row = -1;
}
static void show(struct page *p, int mod) {
    save_now(), color_end(p, false);
    if (mod != p->open || (mod >= 0 && !p->rows)) p->expanded = false, p->first_row = 0, p->open = mod, make_rows(p);
    const int preset = mod < 0 ? -1 : orb->preset(g_mod[mod]);
    const bool rows = mod >= 0 && (preset < 0 || (preset == 3 && !p->expanded)), more = rows && p->rows > ROWS_SHOWN;
    char title[96];
    if (preset >= 0) {
        snprintf(title, sizeof(title), "Preset: %s %s", presets[preset], p->expanded ? "▲" : "▼");
        set_text(within(tr_of_go(p->picker.go), k_tmp), title);
    }
    activate(p->picker.go, preset >= 0);
    for (int i = 0; i < 4; i++) activate(p->choice[i].go, preset >= 0 && p->expanded);
    snprintf(title, sizeof(title), "%s", mod < 0 ? "MODS" : g_mod[mod]->title);
    const int first = mod < 0 ? p->first_mod / MODS_SHOWN : p->first_row / ROWS_SHOWN, of = mod < 0 ? (g_mods + MODS_SHOWN - 1) / MODS_SHOWN : more ? (p->rows + ROWS_SHOWN - 1) / ROWS_SHOWN : 1;
    if (of > 1) snprintf(title + strlen(title), sizeof(title) - strlen(title), "   %d / %d", first + 1, of);
    CALL(prompt_init, void, (void *, void *, void *, void *, void *, void *, void *), p->view, str(title), str(g_mods ? "" : "None of your installed mods have settings"), NULL, NULL, NULL, NULL);
    for (int i = 0; i < g_mods; i++) activate(p->mod[i].go, mod < 0 && i >= p->first_mod && i < p->first_mod + MODS_SHOWN);
    activate(p->prev.go, mod < 0 && p->first_mod > 0);
    activate(p->next.go, mod < 0 && p->first_mod + MODS_SHOWN < g_mods);
    activate(p->back.go, mod >= 0 || p == &g_beside);
    activate(p->reset.go, mod >= 0 && orb->defaults(g_mod[mod], false));
    activate(p->more.go, more);
    activate(p->color.go, false);
    for (int i = 0; i < p->rows; i++) {
        const bool visible = rows && i >= p->first_row && i < p->first_row + ROWS_SHOWN;
        activate(p->row[i].go, visible);
        if (visible) refresh(&p->row[i]);
    }
    keep_pages();
}

// A copy of the game's message window. The game makes new menus after some changes, then so does this.
static bool make_page(struct page *p, void *flow) {
    if (bs_alive(p->view) && p->owner == flow) return true;
    void *prompt = BS_FIELD(void *, flow, f_prompt);
    if (!bs_alive(prompt)) { bs_log("NOT FOUND the window to copy"); return false; }
    void *parent = CALL(tr_parent, void *, (void *), tr_of(prompt));
    void *go = CALL(clone, void *, (void *, void *, bool), go_of(prompt), parent ? parent : tr_of(flow), false);
    activate(go, false);  // Nothing in it may start before it is complete.
    memset(p, 0, sizeof(*p));
    p->open = p->color.row = -1;
    void *tr = tr_of_go(go), *view = within(tr, k_prompt), *own = view ? BS_FIELD(void *, view, f_buttons) : NULL;
    if (array_len(own) != 3) { bs_log("REFUSED: the copied window looks different"); return false; }
    p->owner = flow, p->view = view, p->tr = tr, p->look = item(own, 1);  // Its own three buttons stay hidden.
    find_mods();
    for (int i = 0; i < g_mods; i++) p->mod[i] = add_button(p->look, tr, g_mod[i]->title, (float)(i % 3 - 1) * 37, 18 + (float)(i % MODS_SHOWN / 3) * 11, 35, 9);
    p->prev = add_button(p->look, tr, "Previous", -37, 64, 35, 9);
    p->next = add_button(p->look, tr, "Next", 37, 64, 35, 9);
    p->back = add_button(p->look, tr, "Back", 0, 74, 35, 9);
    p->reset = add_button(p->look, tr, "Reset to defaults", 38, 74, 35, 9);
    p->more = add_button(p->look, tr, "More options", -38, 74, 35, 9);
    p->picker = add_button(p->look, tr, "Preset", 0, 15, 70, 8);
    for (int i = 0; i < 4; i++) p->choice[i] = add_button(p->look, tr, presets[i], 0, 26 + (float)i * 10, 35, 9);
    // The game gives this to its own windows at start; without it the copy cannot be pointed at.
    void *had = CALL(raycaster, void *, (void *), prompt), *needs = CALL(raycaster, void *, (void *), view);
    if (had && needs) BS_SET(needs, f_physics, BS_FIELD(void *, had, f_physics));
    keep_pages();
    bs_log("page %s made: %d mods (raycaster %p)", p == &g_main ? "left of the menu" : "beside the songs", g_mods, needs ? BS_FIELD(void *, needs, f_physics) : NULL);
    return true;
}

// ---------------------------------------------------------------- a color

static struct rgba read_hsv(struct page *p) { return CALL(hsv_get, struct rgba, (void *), p->color.hsv); }
static int byte_of(float part) { return part <= 0 ? 0 : part >= 1 ? 255 : (int)(part * 255 + 0.5f); }

// Copies of the two parts of the game's own color page, at the places that BeatSaberMarkupLanguage gives them in a window of 135 x 70. Ours has less room.
static bool make_colors(struct page *p) {
    void *all = all_of(k_colors), *from = NULL, *go;
    if (bs_alive(p->color.go)) return true;
    for (int i = 0; i < array_len(all) && !from; i++) if (bs_alive(item(all, i))) from = item(all, i);
    void *rgb = from ? BS_FIELD(void *, from, f_colors_rgb) : NULL, *hsv = from ? BS_FIELD(void *, from, f_colors_hsv) : NULL;
    if (!bs_alive(rgb) || !bs_alive(hsv)) { bs_log("NOT FOUND the game's page for colors"); return false; }
    struct vec3 scale = { 0.86f, 0.86f, 0.86f };
    const struct vec2 low = { 0, 0.25f }, right = { 0.6f, 0.15f }, middle = { 0.53f, 0.53f }, half = { 0.5f, 0.5f }, at = { 0, 3 };
    void *box = new_box(p->tr, "Colors", &p->color.go);
    place(box, 0, 42, 135, 70), CALL(tr_scale, void, (void *, struct vec3 *), box, &scale);
    activate(p->color.go, false);
    void *part = CALL(clone, void *, (void *, void *, bool), go_of(rgb), box, false), *tr = tr_of_go(part);
    p->color.rgb = within(tr, k_rgb), activate(part, true);
    CALL(anchor_min, void, (void *, struct vec2), tr, low), CALL(anchor_max, void, (void *, struct vec2), tr, low), CALL(position, void, (void *, struct vec2), tr, at);
    part = CALL(clone, void *, (void *, void *, bool), go_of(hsv), box, false), tr = tr_of_go(part);
    p->color.hsv = within(tr, k_hsv), activate(part, true);
    CALL(anchor_min, void, (void *, struct vec2), tr, right), CALL(anchor_max, void, (void *, struct vec2), tr, right), CALL(position, void, (void *, struct vec2), tr, at);
    p->color.sample = new_image(box, flat_material(), "Color", &go), panel_look(p->color.sample);
    corners(tr_of_go(go), middle, middle, half, (struct vec2){ 0, 0 }, (struct vec2){ 6, 6 });
    p->color.cancel = add_button(p->look, box, "Cancel", -18, 63, 34, 10).button;
    p->color.ok = add_button(p->look, box, "OK", 18, 63, 34, 10).button;
    return true;
}
static void color_open(struct page *p, int row) {
    save_now();
    if (!make_colors(p)) return;
    p->color.row = row, p->color.before = p->row[row].option->now;
    CALL(prompt_init, void, (void *, void *, void *, void *, void *, void *, void *), p->view, str(p->row[row].setting->name), str(""), NULL, NULL, NULL, NULL);
    for (int i = 0; i < p->rows; i++) activate(p->row[i].go, false);
    activate(p->back.go, false), activate(p->reset.go, false), activate(p->more.go, false), activate(p->picker.go, false);
    activate(p->color.go, true);  // Before the color is set: only now its sliders are ready.
    const struct rgba now = color_of(p->row[row].option);
    CALL(rgb_set, void, (void *, struct rgba), p->color.rgb, now), CALL(hsv_set, void, (void *, struct rgba), p->color.hsv, now);
    CALL(tint, void, (void *, struct rgba), p->color.sample, now);
    p->color.seen = BS_FIELD(struct rgba, p->color.rgb, f_rgb), p->color.seen_hsv = read_hsv(p);
    keep_pages();
}
static bool same(struct rgba a, struct rgba b) { return a.r == b.r && a.g == b.g && a.b == b.b; }
static void color_frame(struct page *p) {  // What was moved in one part goes to the other one, and to the mod at once.
    struct rgba rgb = BS_FIELD(struct rgba, p->color.rgb, f_rgb), hsv = read_hsv(p), now;
    if (!same(rgb, p->color.seen)) now = rgb, CALL(hsv_set, void, (void *, struct rgba), p->color.hsv, now);
    else if (!same(hsv, p->color.seen_hsv)) now = hsv, CALL(rgb_set, void, (void *, struct rgba), p->color.rgb, now);
    else return;
    now.a = 1;
    p->color.seen = BS_FIELD(struct rgba, p->color.rgb, f_rgb), p->color.seen_hsv = read_hsv(p);
    CALL(tint, void, (void *, struct rgba), p->color.sample, now);
    orb->option_set(g_mod[p->open], p->row[p->color.row].number, byte_of(now.r) << 16 | byte_of(now.g) << 8 | byte_of(now.b), false);
}

// ---------------------------------------------------------------- beside the songs

// The game's tabs take the whole width. As BeatSaberMarkupLanguage does it, everything there moves down by 8, and our own button is above. The names of its parts are not needed.
static void make_tab(void *view) {
    void *tr = tr_of(view), *go, *box;
    if (g_tab.view == view && bs_alive(g_tab.button)) return;
    if (!bs_alive(g_main.view)) return;
    const int parts = CALL(tr_count, int, (void *), tr);
    int left = 0;
    if (parts < 1 || parts > 64) { bs_log("REFUSED: the page beside the songs has %d parts", parts); return; }
    box = new_box(tr, "GameSettings", &go);
    corners(box, (struct vec2){ 0, 0 }, (struct vec2){ 1, 1 }, (struct vec2){ 0.5f, 0.5f }, (struct vec2){ 0, -4 }, (struct vec2){ 0, -8 });
    for (int i = 0; i < parts; i++) {
        void *part = CALL(tr_child, void *, (void *, int), tr, left);
        if (part == box || is_named(part, "HeaderPanel")) left++;
        else CALL(tr_attach, void, (void *, void *, bool), part, box, false);
    }
    g_tab.view = view, g_tab.button = add_button(g_main.look, tr, "Mods", 0, 3, 34, 6.4f).button;
    keep_pages();
    bs_log("button beside the songs made, %d parts moved", parts - left);
}
static void open_beside(void) {
    void *flow = bs_alive(g_main.owner) ? CALL(youngest, void *, (void *), g_main.owner) : NULL;
    if (!flow || BS_FIELD(void *, flow, f_left_now) != g_tab.view) { bs_log("REFUSED: the songs are shown by something else"); return; }
    if (!make_page(&g_beside, g_main.owner)) return;
    g_tab.flow = flow;
    show(&g_beside, g_beside.open);
    CALL(set_left, void, (void *, void *, int), flow, g_beside.view, 0);
    keep_pages();
}
static void close_beside(void) {
    save_now();
    if (bs_alive(g_tab.flow) && bs_alive(g_tab.view) && BS_FIELD(void *, g_tab.flow, f_left_now) == g_beside.view) CALL(set_left, void, (void *, void *, int), g_tab.flow, g_tab.view, 0);
}
// Seen with the BeatSaver page: when two pages follow each other quickly, the game can forget the first one, which then stays under the other.
static void leave_beside(uint64_t time) {
    static uint64_t gone;
    if (!bs_alive(g_beside.view) || !bs_alive(g_main.owner)) return;
    void *screens = BS_FIELD(void *, g_main.owner, f_screens), *left = bs_alive(screens) ? BS_FIELD(void *, screens, f_left_screen) : NULL;
    if (!bs_alive(left) || BS_FIELD(void *, left, f_on_screen) == g_beside.view) { gone = 0; return; }
    if (!gone) gone = time;
    void *go = go_of(g_beside.view);
    if (time - gone > 1000000 && CALL(is_on, bool, (void *), go)) activate(go, false);
}

// ---------------------------------------------------------------- what is pressed

static void step(struct page *p, struct row *r, int direction) { save_now(), r->setting->step(direction), refresh(r); (void)p; }
static void clicked(struct page *p, void *button) {
    if (!bs_alive(p->view)) return;
    if (p->color.row >= 0) {
        if (button == p->color.ok || button == p->color.cancel) color_end(p, button == p->color.ok), show(p, p->open);
        return;
    }
    if (button == p->back.button) { if (p->open >= 0) show(p, -1); else if (p == &g_beside) close_beside(); return; }
    if (p->open < 0) {
        const int first = p->first_mod + (button == p->next.button ? MODS_SHOWN : button == p->prev.button ? -MODS_SHOWN : 0);
        if (first != p->first_mod && first >= 0 && first < g_mods) { p->first_mod = first, show(p, -1); return; }
        for (int i = 0; i < g_mods; i++) if (button == p->mod[i].button) { show(p, i); return; }
        return;
    }
    if (button == p->more.button) { p->first_row = p->first_row + ROWS_SHOWN < p->rows ? p->first_row + ROWS_SHOWN : 0, show(p, p->open); return; }
    if (button == p->reset.button) { save_now(), p->expanded = false; if (orb->defaults(g_mod[p->open], true)) show(p, p->open); return; }
    if (orb->preset(g_mod[p->open]) >= 0) {
        if (button == p->picker.button) { p->expanded = !p->expanded, show(p, p->open); return; }
        for (int i = 0; i < 4 && p->expanded; i++) if (button == p->choice[i].button) { orb->choose_preset(i), p->expanded = false, show(p, p->open); return; }
    }
    for (int i = 0; i < p->rows; i++) {
        struct row *r = &p->row[i];
        if (r->text && (button == r->less || button == r->more)) { step(p, r, button == r->more ? 1 : -1); return; }
        if (r->change && button == r->change) { color_open(p, i); return; }
    }
}
static void (*o_click)(void *, void *, BsMethod *);
static void hk_click(void *self, void *event, BsMethod *method) {
    o_click(self, event, method);
    if (!bs_alive(self)) return;
    if (self == g_tab.button) { open_beside(); return; }
    clicked(&g_main, self), clicked(&g_beside, self);
}
static void hk_switch(void *self, bool on, BsMethod *method) {
    o_switch(self, on, method);
    struct page *const both[] = { &g_main, &g_beside };
    for (int k = 0; k < 2; k++)
        for (int i = 0; bs_alive(both[k]->view) && i < both[k]->rows; i++) if (both[k]->row[i].view == self) { step(both[k], &both[k]->row[i], 1); return; }
}
static void slider_frame(struct page *p) {  // Moving one is only a number in it.
    for (int i = p->first_row; i < p->rows && i < p->first_row + ROWS_SHOWN; i++) {
        struct row *r = &p->row[i];
        if (!r->slider || !bs_alive(r->slider)) continue;
        const float at = BS_FIELD(float, r->slider, f_slider_now);
        const int now = at >= 0 && at <= 1 ? (int)(at * (float)(r->option->count - 1) + 0.5f) : r->option->now;
        if (now != r->option->now) orb->option_set(g_mod[p->open], r->number, now, false), save_soon(g_mod[p->open], r->number);
    }
}
static void (*o_frame)(void *, BsMethod *);
static void hk_frame(void *self, BsMethod *method) {  // The pointer of the menus, in every frame.
    o_frame(self, method);
    struct page *const both[] = { &g_main, &g_beside };
    const uint64_t time = sceKernelGetProcessTime();
    for (int k = 0; k < 2; k++) {
        struct page *p = both[k];
        if (!bs_alive(p->view) || !BS_FIELD(bool, p->view, f_active) || p->open < 0) continue;
        if (p->color.row >= 0) color_frame(p); else slider_frame(p);
    }
    if (g_unsaved.mod && time >= g_unsaved.due) save_now();
    leave_beside(time);
}
static void *(*o_text)(void *, float, BsMethod *);
static void *hk_text(void *self, float at, BsMethod *method) {  // The words on a slider of ours.
    struct page *const both[] = { &g_main, &g_beside };
    for (int k = 0; k < 2; k++)
        for (int i = 0; i < both[k]->rows; i++) {
            const struct row *r = &both[k]->row[i];
            if (r->slider != self || !self) continue;
            char text[64];
            orb->option_text(g_mod[both[k]->open], r->number, at >= 0 && at <= 1 ? (int)(at * (float)(r->option->count - 1) + 0.5f) : r->option->now, text, sizeof(text));
            return str(text);
        }
    return o_text(self, at, method);
}

// ---------------------------------------------------------------- when the menus open

static void (*o_activate)(void *, bool, bool, bool, BsMethod *);
static void hk_activate(void *self, bool first, bool added, bool enabling, BsMethod *method) {
    o_activate(self, first, added, enabling, method);
    if (!first || !make_page(&g_main, self)) return;
    show(&g_main, g_main.open);
    BS_SET(self, f_left, g_main.view);
}
// The game empties the side screens here on every change, so the page is put back for the main menu.
static void (*o_change)(void *, void *, void *, int, BsMethod *);
static void hk_change(void *self, void *from, void *to, int animation, BsMethod *method) {
    o_change(self, from, to, animation, method);
    if (!to || to != BS_FIELD(void *, self, f_main_menu) || !make_page(&g_main, self)) return;
    show(&g_main, g_main.open);
    CALL(set_left, void, (void *, void *, int), self, g_main.view, animation);
}
static void (*o_setup)(void *, bool, bool, bool, BsMethod *);
static void hk_setup(void *self, bool first, bool added, bool enabling, BsMethod *method) {
    o_setup(self, first, added, enabling, method);
    make_tab(self);
}

static bool start(void) {
    if (!ORB_HAS(option_set) || !bs_runtime_ready() || !ui_ready()) return false;
    bool ok = true;
#define X(id, cls, name, argc) ok &= (m_##id = bs_method(cls, name, argc)) != NULL;
    METHODS(X)
#undef X
#define X(id, cls, name) ok &= (f_##id = bs_field(cls, name)) >= 0;
    FIELDS(X)
#undef X
#define X(id, name) ok &= (k_##id = bs_class(name)) != NULL;
    CLASSES(X)
#undef X
    g_switch_method = bs_method("HMUI.AnimatedSwitchView", "HandleOnValueChanged", 1);
    if (!ok || !g_switch_method) return false;
    return bs_hook("UnityEngine.UI.Button", "OnPointerClick", 1, (void *)hk_click, (void **)&o_click)
        && bs_hook("HMUI.AnimatedSwitchView", "HandleOnValueChanged", 1, (void *)hk_switch, (void **)&o_switch)
        && bs_hook("HMUI.RangeValuesTextSlider", "TextForNormalizedValue", 1, (void *)hk_text, (void **)&o_text)
        && bs_hook("VRUIControls.VRInputModule", "Process", 0, (void *)hk_frame, (void **)&o_frame)
        && bs_hook("GameplaySetupViewController", "DidActivate", 3, (void *)hk_setup, (void **)&o_setup)
        && bs_hook("MainFlowCoordinator", "TopViewControllerWillChange", 3, (void *)hk_change, (void **)&o_change)
        && bs_hook("MainFlowCoordinator", "DidActivate", 3, (void *)hk_activate, (void **)&o_activate);
}
ORB_MOD("Mod Settings", start, NULL)
