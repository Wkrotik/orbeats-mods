// Where the player is in a map that moves the player away from where the game starts it (Noodle Extensions' AssignPlayerToTrack).
// The mods for maps make the object "NoodlePlayerTrackRoot" in such a map, as Noodle Extensions does on PC, and move it with the player. Camera2 finds it by
// this name too. What a mod puts around the player in a song belongs under it; in every other map there is none, and nothing changes.
//   player_ready()    once in start(). Without it the functions below do nothing.
//   player_song()     when a song begins: look for it again.
//   player_root()     the Transform, or NULL.
//   player_carry(tr)  each frame: hangs a Transform of yours that stands free in the world under it, once there is one.
// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "orbeats_helpers.h"

static struct { BsMethod *find, *transform, *parent, *hang; void *root; uint32_t handle; uint64_t asked; int left; } orb_player;

static bool player_ready(void) {
    orb_player.find = bs_method("UnityEngine.GameObject", "Find", 1), orb_player.transform = bs_method("UnityEngine.GameObject", "get_transform", 0);
    orb_player.parent = bs_method("UnityEngine.Transform", "get_parent", 0), orb_player.hang = bs_method("UnityEngine.Transform", "SetParent", 2);
    return orb_player.find && orb_player.transform && orb_player.parent && orb_player.hang;
}
static void player_song(void) {
    if (orb_player.handle) il2cpp_gchandle_free(orb_player.handle);
    orb_player.root = NULL, orb_player.handle = 0, orb_player.asked = 0, orb_player.left = 20;
}
static void *player_root(void) {
    if (orb_player.root) return bs_alive(orb_player.root) ? orb_player.root : NULL;
    const uint64_t now = sceKernelGetProcessTime();
    if (orb_player.left <= 0 || (orb_player.asked && now - orb_player.asked < 500000)) return NULL;  // It is there from the start of the song or never.
    orb_player.asked = now, orb_player.left--;
    if (!orb_player.hang) return NULL;
    void *go = ORB_CODE(orb_player.find, void *, void *)(il2cpp_string_new("NoodlePlayerTrackRoot"), orb_player.find);
    void *tr = bs_alive(go) ? ORB_CODE(orb_player.transform, void *, void *)(go, orb_player.transform) : NULL;
    if (tr) orb_player.root = tr, orb_player.handle = il2cpp_gchandle_new(tr, false);
    return tr;
}
static inline void player_carry(void *tr) {
    void *root = bs_alive(tr) ? player_root() : NULL;
    if (root && ORB_CODE(orb_player.parent, void *, void *)(tr, orb_player.parent) != root) ORB_CODE(orb_player.hang, void, void *, void *, bool)(tr, root, false, orb_player.hang);
}
