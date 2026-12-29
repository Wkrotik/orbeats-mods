// SPDX-License-Identifier: GPL-3.0-only
// Host oracle: compile the same pinned source against full C++20 containers,
// then compare state transitions with the freestanding PRX implementation.
#include <array>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <optional>
#include <span>
#include <string>
#include <unordered_map>
#include <vector>
#include "gradient.h"
#include "legacy.h"
#include "platform.hpp"

namespace reference {
namespace Sombrero = quest;
namespace GlobalNamespace {
using quest::BasicBeatmapEventData;
struct BasicBeatmapEventType { int value__; BasicBeatmapEventType(int i) : value__(i) {} };
}
namespace UnityEngine {}
namespace System::Collections {}
struct Clock { float currentBpm, _songTime; } clockData;
namespace TracksStatic { auto *bpmController = &clockData; }
namespace ChromaController {
auto *CallbacksController = &clockData;
bool GetChromaLegacy() { return true; }
}
namespace ChromaLogger { struct { void debug(...) {} } Logger; }
namespace il2cpp_utils { std::string ClassStandardName(void*) { return {}; } }
#define ASSIGNMENT_CHECK(...) true
#define debugSpamLog(...) ((void)0)
#include "chroma_legacy.inc"
#undef debugSpamLog
#undef ASSIGNMENT_CHECK
using quest::FastColor;
#define fM_PI float(M_PI)
#define fM_PI_2 float(M_PI_2)
#include "tracks_easing.inc"
namespace ChromaEventData {
struct GradientObjectData { float Duration; FastColor StartColor, EndColor; Functions Easing; };
}
std::unordered_map<int, FastColor> expected;
namespace LightColorizer {
void ColorizeLight(BasicBeatmapEventType type, bool, std::array<FastColor,4> colors) {
    assert(expected.emplace(type.value__, colors[0]).second);
}
}
namespace Chroma {
#include "gradient_event.inc"
struct ChromaGradientController {
    std::unordered_map<int, ChromaGradientEvent> Gradients;
    static ChromaGradientController *getInstance() { static ChromaGradientController c; return &c; }
    static bool IsGradientActive(BasicBeatmapEventType);
    static void CancelGradient(BasicBeatmapEventType);
    static FastColor AddGradient(const ChromaEventData::GradientObjectData&, BasicBeatmapEventType, float);
    void Update();
};
}
#include "gradient_methods.inc"
void same(FastColor c, const float *v) {
    assert(std::abs(c.r-v[0])<1e-5f && std::abs(c.g-v[1])<1e-5f && std::abs(c.b-v[2])<1e-5f && std::abs(c.a-v[3])<1e-5f);
}
void verify(int slot, const float *v) { same(expected.at(slot),v); expected.erase(slot); }
void gradients() {
    auto *ref = ChromaGradientController::getInstance();
    const float a[]={0,1,2,3}, b[]={3,2,1,0};
    for (int i=0;i<4096;i++) {
        float now = i / 32.f;
        int slot = i % QUEST_GRADIENTS;
        clockData = {float(60+30*(i%5)),now};
        if (i%137==0) { ref->Gradients.clear(); quest_grad_reset(); }
        if (i%7==0) { ref->CancelGradient(slot); quest_grad_cancel(slot); }
        else {
            float start = now + (i%5-2)*.0625f, beats = (i%9+1)*.5f, first[4];
            auto c = ref->AddGradient({beats,{0,1,2,3},{3,2,1,0},Functions(i%32)},slot,start);
            quest_grad_add(slot,a,b,start,now,beats,clockData.currentBpm,i%32,first);
            same(c,first);
        }
        ref->Update(); quest_grad_update(now,verify); assert(expected.empty());
        for (int j=0;j<QUEST_GRADIENTS;j++) assert(ref->IsGradientActive(j)==quest_grad_active(j));
    }
}
void legacy() {
    std::vector<BasicBeatmapEventData> data;
    for (int i=0;i<512;i++) data.push_back({{i%64}, QUEST_RGB+(i*32131)%16777216, float(i/7)});
    std::vector<BasicBeatmapEventData*> ptrs;
    for(auto &e:data) ptrs.push_back(&e);
    LegacyLightHelper::Activate(ptrs);
    quest_marker window[QUEST_TYPES]{};
    unsigned cursor=0;
    for (int i=-1;i<80;i++) {
        while(cursor<data.size() && data[cursor].time<=i) {
            auto &e=data[cursor++]; window[e.basicBeatmapEventType.value__]={e.value,e.time};
        }
        quest_activate(window);
        for(int type=0;type<QUEST_TYPES;type++) {
            BasicBeatmapEventData query{{type},1,float(i)};
            auto c=LegacyLightHelper::GetLegacyColor(&query);
            float result[4]; assert(quest_color(type,i,result)==c.has_value());
            if(c) same(*c,result);
        }
    }
}
}
int main() {
    reference::gradients(); reference::legacy();
    puts("Quest Chroma vs full STL: 4096 gradient frames, 131072 active checks, 5184 legacy lookups matched");
}
