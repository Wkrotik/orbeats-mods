// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#ifdef __cplusplus
extern "C" {
#endif
enum { QUEST_GRADIENTS = 32 };
typedef void (*quest_apply)(int slot, const float *rgba);
void quest_grad_reset(void);
void quest_grad_cancel(int slot);
int quest_grad_active(int slot);
void quest_grad_add(int slot, const float *from, const float *to, float start, float now, float beats, float bpm, int easing, float *result);
void quest_grad_update(float now, quest_apply apply);
#ifdef __cplusplus
}
#endif
