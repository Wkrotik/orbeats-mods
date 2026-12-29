// SPDX-License-Identifier: MIT
// Quest MappingExtensions value boundary. See LICENSE.mapping-extensions.
#pragma once
#include <stdbool.h>
#include <stdint.h>
static inline bool me_precise(int v) { return v >= 1000 || v <= -1000; }
static inline bool me_layer_special(int v) { return v > 2 || v < 0; }
#ifdef __cplusplus
extern "C" {
#endif
void quest_wall_v2(int type, int *layer, int *height);
float quest_line_x(int line, int count, float spacing);
float quest_layer_y(int layer, float upper, float top, float original);
bool quest_cut(int dir, int32_t *kind, float *angle);
float quest_wall_width(int width, float spacing);
float quest_precise_height(int height, float spacing);
#ifdef __cplusplus
}
#endif
