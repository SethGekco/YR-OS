#pragma once

// The reinforcements a trigger sends (SpawnTeam, SpawnTeamAtWP): a team
// type's task force is made and put on the map. Free functions in the
// executable (__fastcalls, the team type in ECX); the names are chosen by
// behavior.

#include "core/basicstructures.h"
#include "mission/missioncontrolclass.h"

class AbstractClass;
class AirstrikeClass;
class FootClass;
class HouseClass;
class TeamTypeClass;

namespace Reinforcements {

// (?) The team of `type` arrives at waypoint `waypoint` (-1: the type's
// own Waypoint). False without a type or task force entries. A script
// type is made for a type without one (an empty one is given a Guard
// action, of 50 at most). The objects are made (CreateGroup); without
// any, false. Without Droppod, at a waypoint that is not the zero cell and
// with only infantry, a living building on the waypoint's cell or one of
// its eight neighbours (the last found) with a free cell around it takes
// them in: each is let out of it (KickOutUnit, a link told NotifyUnlink),
// or for a building that answered Unit or Aircraft taken aboard and
// unloaded; the answer is whether any was. Otherwise with Droppod a
// PDPLANE flies them in from the edge (UseTransportOrigin: the type's
// TransportWaypoint), else they are put on the map (Place). True then,
// with the waypoint noted as the last radar event when the type's house
// is allied with the player.
bool Send(TeamTypeClass * type, int waypoint);

// (?) Makes the objects of `type`'s task force for a new team of the
// type's house (forced active, not under strength), chained through
// NextObject: each of the type's VeteranLevel (0: SetRookie(true), so
// -0.25; 2 veteran; 3 elite; else untouched), full of its Storage for a
// Full type, a member of the team. For
// a Full type the ones that carry passengers (aircraft when the team has
// a carrying aircraft type, else vehicles; when the task force has naval
// types only naval ones) are transports: the first transport carries all
// the others; with a script action 8 (unload) and an aircraft as that
// transport, its Spawned flag is set. Answers the transports, else the
// others; null (the team deleted) when nothing was made.
FootClass * CreateGroup(TeamTypeClass * type);

// (?) Puts `objects` (chained) on the map near `cell`: dropped by pods
// (Droppod), come up through tunnels (every one has the Tunnel
// locomotor), or simply placed facing in from the house's StartingEdge.
// For any of the first two, or a `usable` cell (inside the usable area),
// the start is the nearest free place to `cell` (NearByLocation). One
// that cannot be put on its cell is tried on a neighbour; once none is
// left, the rest are deleted. Whether any was put on the map.
bool Place(TeamTypeClass * type, FootClass * objects, CellStruct const & cell, bool usable);

// (?) The team of `type` chronoshifts in at waypoint `waypoint` (-1: the
// type's own Waypoint): made as for Send (false without a type, task force
// entries or objects). Each object is put down (Unlimbo, facing north) on
// the free place nearest the waypoint's cell (infantry spread around it by
// the bits of its Ammo, on a free spot of its cell); a Teleport locomotor
// takes over from its own (riding on it), and it warps in there
// (ChronoDestCoords, WarpingOut, ChronoLockRemaining from the rules'
// ChronoReinfDelay); one that cannot be put down is deleted. Then each that
// came in is taken off its cells and given its next mission. True, with
// the waypoint noted as the last radar event when the type's house is
// allied with the player.
bool ChronoIn(TeamTypeClass * type, int waypoint);

// (?) `count` aircraft of AircraftTypeClass::Array[aircraftType] fly in
// for `house` (a __fastcall: the house in ECX, the type index in EDX,
// seven more on the stack). The edge cell is picked once (the house's
// StartingEdge, else GetEdge; PickCellOnEdge for a Winged object), then
// each aircraft is made (CreateObject, under ScenarioInit), joins
// `airstrike` (its Airstrike; a foot is put at the head of the flight,
// FirstObject, through NextTeamMember) and is Spawned; it is given
// `mission` (QueueMission, not started), `destination` (SetDestination)
// and `target` (SetTarget) when there are, and comes onto the map at the
// centre of the free place nearest the edge cell for a Winged object
// (NearByLocation), facing north. An aircraft with `passengerCount`
// passengers of InfantryTypeClass::Array[passengerType] (not -1) takes
// them aboard (made, taken off the map, PassengersClass::AddPassenger) and
// is marked HasPassengers. Then its next mission starts (NextMission).
// Answers the number made: when one is not made, those before; when one
// cannot come onto the map, it is deleted and the answer is one less than
// those before (quirk kept). Called by AirstrikeClass::Launch (0x41D860).
// Named by behavior after the reinforcement code around it.
int Create_Air_Reinforcement(HouseClass * house, int aircraftType, int count, Mission mission,
	AbstractClass * target, AbstractClass * destination, int passengerType, int passengerCount,
	AirstrikeClass * airstrike);

// (?) `count` aircraft of AircraftTypeClass::Array[aircraftType] fly in
// for `house` with paratroopers (a __fastcall like
// Create_Air_Reinforcement, without the airstrike): each is made
// (CreateObject, under ScenarioInit) and marked Spawned, a cell on the
// house's edge picked for it (StartingEdge, else GetEdge; PickCellOnEdge
// for a Winged object), and it is given `mission` (queued), `destination`
// and `target` when there are, then put down at that cell's centre facing
// north (under ScenarioInit). An aircraft takes `passengerCount` of
// InfantryTypeClass::Array[passengerType] (not -1) aboard as there, then
// starts its mission. Answers the number made: when one is not made,
// those before; when one cannot be put down, it is deleted and the
// answer is one less than those before (quirk kept). Called by
// SuperClass::Launch (0x6CC390) for the paradrops. Named by behavior.
int Create_Paradrop(HouseClass * house, int aircraftType, int count, Mission mission, AbstractClass * target,
	AbstractClass * destination, int passengerType, int passengerCount);

// (?) Two bodies that only answer false (xor al, al), no caller reaching
// either: the first takes nothing, the second three stack words (ret
// 0xC), which it never reads. Named by behavior.
bool Always_False();
bool Always_False(int unused1, int unused2, int unused3);

} // namespace Reinforcements
