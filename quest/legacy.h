// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#ifdef __cplusplus
extern "C" {
#endif
// One slot per PS4 basic event type. Pass the latest marker per type at or
// before the current beat. Do not pass game addresses or IL2CPP objects.
enum { QUEST_TYPES = 64, QUEST_RGB = 2000000000 };
struct quest_marker { int value; float beat; };
void quest_activate(const struct quest_marker markers[QUEST_TYPES]);
int quest_color(int type, float beat, float rgba[4]);
#ifdef __cplusplus
}
#endif
