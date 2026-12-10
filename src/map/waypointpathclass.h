#pragma once

#include "abstract/abstractclass.h"
#include "runtime/vectorclass.h"

// One waypoint of a planning path, 12 bytes: a position in leptons and a
// third word nothing converted reads. YRpp names the first two a CellStruct
// "Coords"; the executable compares them shifted down by 8 against cell
// coordinates, so they are leptons here (?).
struct WaypointClass
{
	// (?) 0x7636F0: all three words zeroed. No caller in the executable.
	// gamemd 0x7636F0 WaypointClass::WaypointClass() (?)
	WaypointClass() : X(0), Y(0), Unknown_08(0) {}
	WaypointClass(int x, int y, int unknown08) : X(x), Y(y), Unknown_08(unknown08) {}
	// (?) 0x763700: the three words copied (the language's copy). No
	// caller in the executable.
	// gamemd 0x763700 WaypointClass::WaypointClass(WaypointClass const &) (?)
	WaypointClass(WaypointClass const &) = default;
	WaypointClass & operator=(WaypointClass const &) = default;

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

// Slot 2 of both vectors of waypoints: as the template's, but the new
// storage is an array of waypoints built all zero (an array new with its
// count before the elements), the caller's buffer too, before the old
// waypoints that fit are copied in. A caller's buffer gets the count in
// its first word and the elements from four bytes in (the vector's Items
// four bytes into the buffer, the last element four bytes past its end;
// see FIX WaypointBufferCookie, which fills the buffer from its start).
template<>
bool VectorClass<WaypointClass>::SetCapacity(int capacity, WaypointClass * items);
template<>
bool DynamicVectorClass<WaypointClass>::SetCapacity(int capacity, WaypointClass * items);
// The constructor: as the template's, but the storage is built all zero
// in the same way (the caller's buffer, not owned, or a new block that
// counts as owned even when none could be had), with the same count word
// for a caller's buffer (FIX WaypointBufferCookie, as above).
template<>
VectorClass<WaypointClass>::VectorClass(int capacity, WaypointClass * items);

// A path of waypoints (waypoint-mode planning): an AbstractClass (0x24
// bytes), the index the path loops back to, and the waypoints. Names from
// YRpp's WaypointPathClass.h. The vtable (0x7F6E70) is AbstractClass's 24
// slots with entries of its own at 3, 5, 6, 8, 11, 12 and 13.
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

	// Slot 8 (+0x20), the deleting destructor with the body inline: the
	// path is announced as gone (AnnounceExpiredPointer, removed) and
	// leaves Array; the waypoints' storage is freed.
	~WaypointPathClass() override;

	// Slot 3 (+0x0C), IPersist: the class id
	// {F73125BA-1054-11D2-8172-006008055BB5} (0x7E9850); E_POINTER
	// without `id`.
	long OPENYR_SYSTEM_CALL GetClassID(ClassID * id) const override;

	// Slot 5 (+0x14): AbstractClass's part (a failure is answered as it
	// is), then the count and the waypoints, twelve bytes each, appended
	// to a fresh vector; a failed read is answered as it is. 0.
	long OPENYR_SYSTEM_CALL Load(IStream * stream) override;

	// Slot 6 (+0x18): AbstractClass's part, then the count and the
	// waypoints, twelve bytes each; the first failure is answered, else 0.
	long OPENYR_SYSTEM_CALL Save(IStream * stream, int clearDirty) override;

	// Slot 11 (+0x2C); AbstractType::Waypoint is 51.
	// gamemd 0x763E10 WaypointPathClass::WhatAmI() const
	AbstractType WhatAmI() const override { return static_cast<AbstractType>(51); }

	// Slot 12 (+0x30): the object's size, 0x40 bytes.
	// gamemd 0x763E00 WaypointPathClass::Size() const
	int Size() const override { return 0x40; }

	// Slot 13 (+0x34): AbstractClass's part, then CurrentWaypointIndex and
	// the number of waypoints.
	void ComputeCRC(CRCEngine & crc) const override;

	// Not game functions: the fields at their offsets in the saved image
	// (see AbstractClass::Pack_Image). The vector's words are written but
	// never read back: Load makes the vector anew.
	void Pack_Image(unsigned char * image) const override;
	void Unpack_Image(unsigned char const * image) override;

	// 0x7637D0, the loading constructor run over a loaded path:
	// AbstractClass's (0x4101C0) and the vtables, the vector's at +0x28;
	// every loaded word kept (the language's part, so the body is empty).
	// Load holds the same code in line and calls this; nothing else in the
	// executable calls it.
	void ConstructNoInit();

	// &Waypoints[index], or null when the index is out of range.
	WaypointClass * GetWaypoint(int index) const;

	// (?) 0x7639A0: with the path open (CurrentWaypointIndex -1),
	// `waypoint` appended at the centre of its cell (each lepton word
	// divided by 256 toward zero, taken as a short, times 256, plus 0x80;
	// the third word as it is), the vector's AddItem in line (a full
	// vector that cannot grow drops it). True either way. Only the
	// unconverted HouseClass code at 0x502160 calls it. Named by
	// behavior.
	bool Add_Waypoint(WaypointClass const & waypoint);

	// (?) 0x763AF0: `waypoint` copied over Waypoints[index] when the
	// index is within the count. No caller in the executable. Named by
	// behavior.
	void Set_Waypoint(int index, WaypointClass const & waypoint);

	// (?) 0x763B30: for an index within the count, the loop index is
	// forgotten (-1) when it is that index or the last one, and the
	// waypoint taken out (RemoveItem in line). No caller in the
	// executable. Named by behavior.
	void Remove_Waypoint(int index);

	// The waypoint after `waypoint` (a pointer into Waypoints: the index
	// is its distance from Items, 0 when the vector is not initialized),
	// wrapping to CurrentWaypointIndex at the end when that is set; null
	// when the index falls outside the path. YRpp declares the parameter
	// an int; the executable's vtable call is the pointer-based ID.
	WaypointClass * GetWaypointAfter(WaypointClass const * waypoint) const;

	// Whether a waypoint in the same cell as `waypoint` exists; its index is
	// left in CurrentWaypointIndex when one does.
	bool WaypointExistsAt(WaypointClass const * waypoint);

	// (?) The path emptied: Waypoints cleared (its slot 3) and
	// CurrentWaypointIndex back to -1. Nothing in the executable calls it
	// (no call or vtable entry reaches 0x763BE0). Named by behavior.
	void Clear();

	int CurrentWaypointIndex = -1;                 // +0x24 YRpp: "seems that way"
	DynamicVectorClass<WaypointClass> Waypoints;   // +0x28
};
