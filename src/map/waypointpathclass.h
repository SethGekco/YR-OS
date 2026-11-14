#pragma once

#include "abstract/abstractclass.h"
#include "runtime/vectorclass.h"

// One waypoint of a planning path, 12 bytes: a position in leptons and a
// third word nothing converted reads. YRpp names the first two a CellStruct
// "Coords"; the executable compares them shifted down by 8 against cell
// coordinates, so they are leptons here (?).
struct WaypointClass
{
	int X;           // +0x00 leptons
	int Y;           // +0x04 leptons
	int Unknown_08;  // +0x08
};
static_assert(sizeof(WaypointClass) == 0xC);

// Equal when all three words are: the comparison the executable's
// DynamicVectorClass<WaypointClass>::ID(WaypointClass const &) (vtable
// 0x7F6ED4 slot 4, 0x764420) makes.
inline bool operator==(WaypointClass const & left, WaypointClass const & right)
{
	return left.X == right.X && left.Y == right.Y && left.Unknown_08 == right.Unknown_08;
}

// A path of waypoints (waypoint-mode planning): an AbstractClass (0x24
// bytes), the index the path loops back to, and the waypoints. Names from
// YRpp's WaypointPathClass.h; converted from gamemd 0x763730 / 0x763810 /
// 0x763980 / 0x763A50 / 0x763BA0. The destructor is not converted yet.
class WaypointPathClass : public AbstractClass
{
public:
	// The twelve paths (one per planning slot) the game keeps:
	// DynamicVectorClass<WaypointPathClass *> at 0xB72608 (items 0xB7260C,
	// capacity 0xB72610, count 0xB72618). YRpp names it Array.
	static DynamicVectorClass<WaypointPathClass *> Array;

	// A fresh empty path; with a slot index in 0..11 it is appended to
	// Array (when the vector takes it), otherwise it belongs to nobody.
	explicit WaypointPathClass(int index);

	// A fresh empty path appended to Array (when the vector takes it), with
	// no slot check: the default constructor (the class factory's,
	// 0x6C0590, and HouseClass::FindFreePlanningPath's).
	WaypointPathClass();

	// Vtable-only in the executable; AbstractType::Waypoint is 51.
	AbstractType WhatAmI() const override { return static_cast<AbstractType>(51); }

	// &Waypoints[index], or null when the index is out of range.
	WaypointClass * GetWaypoint(int index) const;

	// The waypoint after `waypoint` (a pointer into Waypoints: the index
	// is its distance from Items, 0 when the vector is not initialized),
	// wrapping to CurrentWaypointIndex at the end when that is set; null
	// when the index falls outside the path. YRpp declares the parameter
	// an int; the executable's vtable call is the pointer-based ID.
	WaypointClass * GetWaypointAfter(WaypointClass const * waypoint) const;

	// Whether a waypoint in the same cell as `waypoint` exists; its index is
	// left in CurrentWaypointIndex when one does.
	bool WaypointExistsAt(WaypointClass const * waypoint);

	int CurrentWaypointIndex = -1;                 // +0x24 YRpp: "seems that way"
	DynamicVectorClass<WaypointClass> Waypoints;   // +0x28
};
