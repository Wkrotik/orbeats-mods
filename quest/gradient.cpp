// SPDX-License-Identifier: GPL-3.0-only
#include "gradient.h"
#include "platform.hpp"

// The game owns the light effects. A slot is an adapter ID, not a managed
// pointer. The controller never holds references into PS4 or level memory.
namespace Sombrero = quest;
namespace GlobalNamespace {
struct BasicBeatmapEventType {
    int value__;
    constexpr BasicBeatmapEventType(int key) : value__(key) {}
};
}
using namespace GlobalNamespace;
using quest::FastColor;
// Tracks' original functions call the float overloads of <cmath>. Supply
// these locally rather than importing a second C++ runtime into Beat Saber.
namespace tracks {
namespace std {
inline float floor(float x) { return __builtin_floorf(x); }
inline float sin(float x) { return __builtin_sinf(x); }
inline float cos(float x) { return __builtin_cosf(x); }
inline float sqrt(float x) { return __builtin_sqrtf(x); }
inline float pow(float x, float y) { return __builtin_powf(x, y); }
}
#define fM_PI_2 1.5707963267948966f
#define fM_PI 3.141592653589793f
#include "tracks_easing.inc"
#undef fM_PI_2
#undef fM_PI
}
using tracks::Functions;
namespace Easings = tracks::Easings;
extern "C" float an_ease(int id, float t) { return Easings::Interpolate(t, Functions(id)); }
struct Clock { float currentBpm, _songTime; };
static Clock clockData;
namespace TracksStatic { static constexpr Clock *bpmController = &clockData; }
namespace ChromaController { static constexpr Clock *CallbacksController = &clockData; }
namespace ChromaEventData {
struct GradientObjectData { float Duration; FastColor StartColor, EndColor; Functions Easing; };
}
namespace Chroma {
#include "gradient_event.inc"
}
using namespace Chroma;

// Dense fixed-capacity equivalent of the controller's map. Only valid slot
// IDs enter the controller, and AddGradient cancels its previous key first.
struct Placement { void *address; };
inline void *operator new(__SIZE_TYPE__, Placement at) noexcept { return at.address; }
struct GradientMap {
    struct Entry {
        int first;
        union { char unused; ChromaGradientEvent second; };
        constexpr Entry() : first(-1), unused(0) {}
    } entries[QUEST_GRADIENTS];
    unsigned count = 0;
    Entry *begin() { return entries; }
    Entry *end() { return entries + count; }
    bool empty() const { return !count; }
    bool contains(int key) { for (auto &e : *this) if (e.first == key) return true; return false; }
    Entry *erase(Entry *it) {
        --count;
        if (it != end()) *it = entries[count];
        return it;
    }
    void erase(int key) { for (auto &e : *this) if (e.first == key) { erase(&e); return; } }
    quest::pair<Entry*, bool> try_emplace(int key, ChromaGradientEvent value) {
        Entry *out = &entries[count++];
        out->first = key;
        new (Placement{&out->second}) ChromaGradientEvent(value);
        return {out, true};
    }
};
static FastColor pending[QUEST_GRADIENTS];
static unsigned ready;
namespace LightColorizer {
struct Colors { FastColor a,b,c,d; };
static void ColorizeLight(BasicBeatmapEventType type, bool, Colors colors) {
    pending[type.value__] = colors.a;
    ready |= 1u << type.value__;
}
}
namespace Chroma {
struct ChromaGradientController {
    GradientMap Gradients;
    static ChromaGradientController *getInstance();
    static bool IsGradientActive(BasicBeatmapEventType);
    static void CancelGradient(BasicBeatmapEventType);
    static FastColor AddGradient(const ChromaEventData::GradientObjectData&, BasicBeatmapEventType, float);
    void Update();
};
static ChromaGradientController controller{};
ChromaGradientController *ChromaGradientController::getInstance() { return &controller; }
}
#include "gradient_methods.inc"

static bool valid(int slot) { return slot >= 0 && slot < QUEST_GRADIENTS; }
extern "C" void quest_grad_reset() { controller.Gradients.count = 0; }
extern "C" void quest_grad_cancel(int slot) { if (valid(slot)) controller.CancelGradient(slot); }
extern "C" int quest_grad_active(int slot) { return valid(slot) && controller.IsGradientActive(slot); }
extern "C" void quest_grad_add(int slot, const float *a, const float *b, float start, float now, float beats, float bpm, int easing, float *result) {
    if (!valid(slot)) return;
    if (!(beats > 0 && bpm > 0)) {
        quest_grad_cancel(slot);
        for (int i=0; i<4; ++i) result[i] = b[i];
        return;
    }
    clockData = {bpm, now};
    auto c = controller.AddGradient({beats, {a[0],a[1],a[2],a[3]}, {b[0],b[1],b[2],b[3]}, Functions(easing)}, slot, start);
    result[0]=c.r; result[1]=c.g; result[2]=c.b; result[3]=c.a;
}
extern "C" void quest_grad_update(float now, quest_apply apply) {
    if (!apply || controller.Gradients.empty()) return;
    clockData._songTime = now;
    ready = 0;
    controller.Update();
    // Unity calls may dispatch events; finish iterating the map first.
    for (int i = 0; i < QUEST_GRADIENTS; ++i) if (ready & (1u << i)) {
        const auto &c = pending[i];
        float v[] = {c.r, c.g, c.b, c.a};
        apply(i, v);
    }
}
