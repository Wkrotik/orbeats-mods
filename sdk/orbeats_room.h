// Songs with other players, in multiplayer. Everybody hears the song at the same time there, and the others have sabers, notes and lights of their own.
//   room_ready()       once in start(), after bs_runtime_ready(). Without it the answers below are always no.
//   in_room()          whether the song that has just started is one of a room. It searches the scene, so ask once per song.
//   of_other(thing)    whether a component belongs to another player of the room.
// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "orbeats_helpers.h"

static struct { BsMethod *find, *above; void *players, *other; } orb_room;

static bool room_ready(void) {
    BsClass *players = bs_class("MultiplayerPlayersManager"), *other = bs_class("MultiplayerConnectedPlayerFacade");
    orb_room.find = bs_method("UnityEngine.Object", "FindObjectOfType", 1), orb_room.above = bs_method("UnityEngine.Component", "GetComponentInParent", 2);
    orb_room.players = players ? il2cpp_class_get_type(players) : NULL, orb_room.other = other ? il2cpp_class_get_type(other) : NULL;
    return orb_room.find && orb_room.above && orb_room.players && orb_room.other;
}
static inline bool in_room(void) { return orb_room.find && orb_room.players && bs_alive(ORB_CODE(orb_room.find, void *, void *)(il2cpp_type_get_object(orb_room.players), orb_room.find)); }
static inline bool of_other(void *thing) { return orb_room.above && orb_room.other && bs_alive(thing) && bs_alive(ORB_CODE(orb_room.above, void *, void *, void *, bool)(thing, il2cpp_type_get_object(orb_room.other), true, orb_room.above)); }
