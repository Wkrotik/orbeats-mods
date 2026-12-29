// PracticeViewControllerDidActivate from NSGolova/PracticeTweaqs v0.1.0
// 59e453918f9e0ca16cc2afdd7e10f1ce1a5c1e33 src/main.cpp. See LICENSE.upstream.
// PS4 already has increment/decrement controls. Keep its callbacks and selected speed.
#include "orbeats_helpers.h"
ORB_SWITCH(extended, "Practice speed 1% to 300%", false)
#define RANGE "HMUI.RangeValuesTextSlider"
#define METHODS(X) \
    X(id, "UnityEngine.Object", "GetInstanceID", 0) \
    X(steps, "HMUI.TextSlider", "get_numberOfSteps", 0) \
    X(set_steps, "HMUI.TextSlider", "set_numberOfSteps", 1) \
    X(min, RANGE, "get_minValue", 0) X(max, RANGE, "get_maxValue", 0) \
    X(set_min, RANGE, "set_minValue", 1) X(set_max, RANGE, "set_maxValue", 1) \
    X(value, RANGE, "get_value", 0) X(set_value, RANGE, "set_value", 1)
#define X(id, cls, name, n) static BsMethod *m_##id;
METHODS(X)
#undef X
static int slider;
static void (*original)(void *, bool, bool, bool, BsMethod *);
struct range { int steps; float min, max; };
static struct range stock;
static int changed;
static void activate(void *self, bool first, bool added, bool enabling, BsMethod *method) {
    original(self, first, added, enabling, method);
    if ((!extended.now && !changed) || !bs_alive(self)) return;
    void *s = BS_FIELD(void *, self, slider);
    if (!bs_alive(s)) return;
#define GET(name, ret) BS_CODE(m_##name, ret, void *)(s, m_##name)
#define SET(name, type, v) BS_CODE(m_set_##name, void, void *, type)(s, v, m_set_##name)
    int id = GET(id, int);
    if (!id || (!extended.now && id != changed)) return;
    struct range current = {GET(steps, int), GET(min, float), GET(max, float)};
    float speed = GET(value, float);
    if (!(current.min > 0 && current.max > current.min && current.max <= 3 && speed >= current.min && speed <= current.max)) return;
    if (extended.now && id != changed) stock = current;
    struct range target = extended.now ? (struct range){599, 0.01f, 3.0f} : stock;
    changed = extended.now ? id : 0;
    if (current.steps == target.steps && current.min == target.min && current.max == target.max) return;
    SET(steps, int, target.steps);
    SET(min, float, target.min);
    SET(max, float, target.max);
    SET(value, float, speed < target.min ? target.min : speed > target.max ? target.max : speed);
#undef GET
#undef SET
}
static bool start(void) {
    if ((slider = bs_field("PracticeViewController", "_speedSlider")) < 0) return false;
#define X(id, cls, name, n) if (!(m_##id = bs_method(cls, name, n))) return false;
    METHODS(X)
#undef X
    return bs_hook("PracticeViewController", "DidActivate", 3, (void *)activate, (void **)&original);
}
ORB_MOD("PracticeTweaqs", start, &extended)
