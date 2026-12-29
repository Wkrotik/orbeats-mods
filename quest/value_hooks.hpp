// SPDX-License-Identifier: GPL-3.0-only
#pragma once
// Source-only bridge, not an executable hook installer. Original method
// names resolve to typed stock-result providers in the importing unit.
// Callers supply value copies; the PS4 SDK owns all registration and guards.
#define MAKE_HOOK_MATCH(name, target, result, ...) static result name##_quest(__VA_ARGS__)
#define MAKE_HOOK_MATCH_NO_CATCH MAKE_HOOK_MATCH
