// SPDX-License-Identifier: GPL-3.0-only
#include "legacy.h"
#include "platform.hpp"

// A window contains at most one marker for each of the 64 event types.
// The caller advances it in beat order before querying. These are NOT general
// vector/map replacements; only this unit sees them. No dynamic allocation.
namespace legacy_window {
using namespace quest;
template<class T> struct vector {
    T last{};
    bool occupied{};
    void push_back(T v) { last = v; occupied = true; }
    template<class A, class B> void emplace_back(A a, B b) { push_back({a, b}); }
    T *begin() { return &last; }
    T *end() { return &last + occupied; }
    bool empty() const { return !occupied; }
    T &back() { return last; }
};
template<class K, class V> struct unordered_map {
    struct slot { V second; } entries[QUEST_TYPES]{};
    constexpr unordered_map(unsigned = 0) {}
    pair<slot*, bool> try_emplace(K k) { return {&entries[k], true}; }
    slot *find(K k) { return entries[k].second.empty() ? end() : &entries[k]; }
    slot *end() { return entries + QUEST_TYPES; }
};
}

namespace native_chroma {
namespace std = legacy_window;
namespace Sombrero = quest;
namespace GlobalNamespace = quest;
namespace UnityEngine {}
namespace System::Collections {}
// Inputs are typed native records, never untrusted managed instances.
struct ChromaController { static bool GetChromaLegacy() { return true; } };
#define ASSIGNMENT_CHECK(...) true
#define debugSpamLog(...) ((void)0)
struct Silent { void debug(...) {} };
namespace ChromaLogger { static Silent Logger; }
namespace il2cpp_utils { struct ClassStandardName { explicit ClassStandardName(void*) {} const char *c_str() const { return ""; } }; }
#include "chroma_legacy.inc"
#undef debugSpamLog
#undef ASSIGNMENT_CHECK
}
using Helper = native_chroma::Chroma::LegacyLightHelper;
static_assert(Helper::RGB_INT_OFFSET == QUEST_RGB);
extern "C" void quest_activate(const quest_marker markers[QUEST_TYPES]) {
    quest::BasicBeatmapEventData events[QUEST_TYPES], *refs[QUEST_TYPES];
    unsigned n = 0;
    for (int i = 0; i < QUEST_TYPES; ++i) if (markers[i].value) {
        events[n] = {{i}, markers[i].value, markers[i].beat};
        refs[n] = &events[n];
        ++n;
    }
    Helper::Activate({refs, n});
}
extern "C" int quest_color(int type, float beat, float rgba[4]) {
    if (type < 0 || type >= QUEST_TYPES) return 0;
    quest::BasicBeatmapEventData event{{type}, 0, beat};
    auto color = Helper::GetLegacyColor(&event);
    if (!color) return 0;
    auto c = *color;
    rgba[0] = c.r; rgba[1] = c.g; rgba[2] = c.b; rgba[3] = c.a;
    return 1;
}
