// SPDX-License-Identifier: MIT
// PS4 value bindings for MappingExtensions. See ../map-mods/LICENSE.mapping-extensions.
#include "../map-mods/quest_mapping.h"
#include "value_hooks.hpp"
namespace mapping {
constexpr bool active = true; // PS4 has already checked map ownership and activation.
constexpr bool UseOrigHooks = true;
namespace UnityEngine {
struct Vector2 { float x, y; Vector2(float x, float y) : x(x), y(y) {} };
}
namespace GlobalNamespace {
struct NoteLineLayer {
    int value__;
    NoteLineLayer(int v) : value__(v) {}
};
struct NoteCutDirection {
    enum { Up, Down, Left, Right, UpLeft, UpRight, DownLeft, DownRight };
    int value__;
    operator int() const { return value__; }
};
struct StaticBeatmapObjectSpawnMovementData {
    static constexpr float kNoteLinesDistance = .6f;
    static float LineYPosForLineLayer(NoteLineLayer) { return 0; } // only x crosses this adapter
    static float get_layerHeight() { return .6f; }
};
struct JumpOffset { float get_jumpOffsetY() const { return 0; } }; // applied once by PS4
struct BeatmapObjectSpawnMovementData {
    float _upperLinesHighestJumpPosY, _topLinesHighestJumpPosY, stock;
    JumpOffset *_jumpOffsetYProvider;
};
struct ObstacleData { int width, height; };
struct ObstacleSpawnData { struct { float x; } moveOffset; float obstacleWidth, obstacleHeight; };
}
namespace BeatmapSaveDataVersion2_6_0AndEarlier {
struct ObstacleData { int type; GlobalNamespace::NoteLineLayer get_type() { return type; } };
}
template<class T> struct RestoreData;
using namespace GlobalNamespace;
static UnityEngine::Vector2 StaticBeatmapObjectSpawnMovementData_Get2DNoteOffset(int line, int count, NoteLineLayer) {
    return {((1.f-count)*.5f+line)*StaticBeatmapObjectSpawnMovementData::kNoteLinesDistance, 0};
}
static float BeatmapObjectSpawnMovementData_HighestJumpPosYForLineLayer(BeatmapObjectSpawnMovementData *self, NoteLineLayer) { return self->stock; }
static ObstacleSpawnData BeatmapObjectSpawnMovementData_GetObstacleSpawnData(BeatmapObjectSpawnMovementData *, ObstacleData *data) {
    return {{0}, data->width * .6f, data->height * .6f};
}
float NoteCutDirectionExtensions_RotationAngle(NoteCutDirection); // discarded by if constexpr(UseOrigHooks)
#include "mapping_hooks.inc"
}
using namespace mapping;
extern "C" void quest_wall_v2(int type, int *layer, int *height) {
    BeatmapSaveDataVersion2_6_0AndEarlier::ObstacleData source{type};
    RestoreData<GlobalNamespace::ObstacleData> restored(&source);
    if (restored.height) { *layer = restored.lineLayer.value__; *height = restored.height; }
}
extern "C" float quest_line_x(int line, int count, float spacing) {
    // PS4 2.04 and Quest both use 0.6 m lanes. Stock handles ordinary lanes.
    if (!me_precise(line)) return ((1.f-count)*.5f+line)*spacing;
    return StaticBeatmapObjectSpawnMovementData_Get2DNoteOffset_quest(line, count, 0).x;
}
extern "C" float quest_layer_y(int layer, float upper, float top, float original) {
    JumpOffset offset;
    BeatmapObjectSpawnMovementData data{upper, top, original, &offset};
    return BeatmapObjectSpawnMovementData_HighestJumpPosYForLineLayer_quest(&data, layer);
}
extern "C" bool quest_cut(int dir, int32_t *kind, float *angle) {
    if (dir >= 1000 && dir <= 1360) *kind = 1;
    else if (dir >= 2000 && dir <= 2360) *kind = 8;
    else return false;
    *angle += NoteCutDirectionExtensions_RotationAngle_quest({dir});
    return true;
}
extern "C" float quest_wall_width(int width, float spacing) {
    if (!me_precise(width)) return width * spacing;
    ObstacleData data{width, 0};
    return BeatmapObjectSpawnMovementData_GetObstacleSpawnData_quest(nullptr, &data).obstacleWidth;
}
extern "C" float quest_precise_height(int height, float) {
    ObstacleData data{0, height};
    return BeatmapObjectSpawnMovementData_GetObstacleSpawnData_quest(nullptr, &data).obstacleHeight;
}
