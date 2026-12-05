#pragma once

#include "runtime/crc.h"

namespace Game {

// (?) The whole game's checksum (0x67C6E0, no caller in the executable;
// wave 26, w26c15): a CRCEngine from zero fed by the scenario
// (ScenarioClass::Compute_CRC), then by every object of 48 class vectors
// through its ComputeCRC (slot 13), each vector's Items and Count read
// anew each round, in this order: house types, houses, unit types, units,
// infantry types, infantry, building types, buildings, aircraft types,
// aircraft, AI trigger types, animations, animation types, task forces,
// team types, teams, script types, scripts, tag types, tags, trigger types,
// triggers, trigger actions, trigger events, factories, voxel animation
// types, voxel animations, warheads, weapons, particle types, particles,
// particle systems, particle system types, bullet types, bullets,
// waypoint paths, smudge types, overlay types, light sources, building
// lights, tubes, sides, tiberiums, EM pulses, superweapon types,
// superweapons, terrain types, terrain objects; last the player's house
// index (none without a player), the frame and the number of selected
// objects. Returned by value (a __fastcall with the engine's place in
// ECX). Named by behavior.
CRCEngine Compute_Game_CRC();

} // namespace Game
