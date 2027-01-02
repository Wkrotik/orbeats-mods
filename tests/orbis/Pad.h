// What the mods use of the controller, on this computer. A test defines the functions.
#pragma once
#include <stdint.h>
enum {
    ORBIS_PAD_BUTTON_L3 = 0x0002, ORBIS_PAD_BUTTON_R3 = 0x0004, ORBIS_PAD_BUTTON_OPTIONS = 0x0008, ORBIS_PAD_BUTTON_UP = 0x0010, ORBIS_PAD_BUTTON_RIGHT = 0x0020, ORBIS_PAD_BUTTON_DOWN = 0x0040, ORBIS_PAD_BUTTON_LEFT = 0x0080,
    ORBIS_PAD_BUTTON_L1 = 0x0400, ORBIS_PAD_BUTTON_R1 = 0x0800, ORBIS_PAD_BUTTON_TRIANGLE = 0x1000, ORBIS_PAD_BUTTON_CIRCLE = 0x2000, ORBIS_PAD_BUTTON_CROSS = 0x4000
};
typedef struct { uint32_t buttons; struct { uint8_t x, y; } leftStick, rightStick; struct { uint8_t l2, r2; } analogButtons; uint8_t connected; } OrbisPadData;
typedef struct { uint8_t lgMotor, smMotor; } OrbisPadVibeParam;
int32_t scePadGetHandle(int32_t user, uint32_t type, uint32_t index);
int32_t scePadReadState(int32_t handle, OrbisPadData *out);
int32_t scePadSetVibration(int32_t handle, const OrbisPadVibeParam *v);
