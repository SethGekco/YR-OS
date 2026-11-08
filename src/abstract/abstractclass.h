#pragma once

#include "runtime/structures.h"

// RTTI kinds (YRpp AbstractType); only the values the converted functions
// test are listed. The full list of 74 names the executable carries is in
// AbstractClass::GetRTTIName's table.
enum class AbstractType : int
{
	None = 0,
	Unit = 1,
	Aircraft = 2,
	Anim = 4,
	AnimType = 5,
	Building = 6,
	BuildingType = 7,
	Bullet = 8,
	BulletType = 9,
	Campaign = 10,
	Cell = 11,
	Factory = 12,
	House = 13,
	HouseType = 14,
	Infantry = 15,
	IsotileType = 18,
	Overlay = 20,
	ScriptType = 27,
	SuperWeaponType = 32,
	TaskForce = 33,
	TeamType = 35,
	Terrain = 36,
	TriggerType = 39,
	TagType = 45,
	Tiberium = 46,
	WeaponType = 49,
	Abstract = 52,  // what TargetClass records for anything that is not a cell
	AITriggerType = 59,
	CaptureManager = 66,
	Bomb = 68,
	DiskLaser = 73,
};

// Bits of AbstractClass::AbstractFlags (YRpp AbstractFlags): which of the
// big base classes an object has.
enum class AbstractFlag : unsigned char
{
	Techno = 0x1,
	Object = 0x2,
	Foot = 0x4,
};

// The root of the game object hierarchy, 0x24 bytes in the executable: the
// main vtable at +0x00, three COM interface vtables (IRTTITypeInfo at +0x04,
// then +0x08, +0x0C), then the fields the constructor at 0x410170 sets. Only
// the virtual functions the converted code calls are declared; the main
// vtable has eleven slots before WhatAmI (COM interfaces, Detach, ...) which
// are not modelled yet (MERGE: AbstractClass vtable).
class AbstractClass
{
public:
	// Tag for the constructor that sets nothing but the vtables (YRpp's
	// noinit_t); the loading code uses it.
	struct NoInit {};

	AbstractClass();
	explicit AbstractClass(NoInit);

	virtual ~AbstractClass() = default;

	// Pure in the executable as well: slot 11 of the main vtable holds the
	// pure-call stub for AbstractClass itself.
	virtual AbstractType WhatAmI() const = 0; // vtable +0x2C (slot 11)

	// The id that saving and targeting use. In the executable this is slot 4
	// (+0x10) of the IRTTITypeInfo interface vtable at +0x04, a __stdcall
	// that receives the interface pointer; here it is a plain virtual.
	virtual int Fetch_ID() const;

	// Slot 18 (+0x48): where the object is, written into `coords` and
	// returned. AbstractClass's own entry (0x4104C0) has no pseudocode
	// (vtable-only virtual, docs/PLAN.md); from its disassembly it copies the
	// CoordStruct at 0x887680, storage nothing initializes, so (0, 0, 0).
	virtual CoordStruct * GetCoords(CoordStruct * coords) const
	{
		*coords = CoordStruct{0, 0, 0};
		return coords;
	}

	// Slot 21 (+0x54): whether the object is flying. AbstractClass's entry
	// (0x410530) is `xor al, al; ret`, vtable-only as above.
	virtual bool IsInAir() const { return false; }

	// `object` when it is one of the four TechnoClass kinds (unit, aircraft,
	// building, infantry), otherwise null. Null in gives null out (?).
	static AbstractClass * AsTechno(AbstractClass * object);

	// The name of a kind ("Unit", "Cell", ...), "Unknown" for one the table
	// at 0x816EE0 does not list.
	static char const * GetRTTIName(AbstractType type);

	int UniqueID;                // +0x10  the constructor at 0x410170 sets it to -1
	unsigned char AbstractFlags; // +0x14  AbstractFlag bits
	int Unknown18;               // +0x18  YRpp: unknown_18
	int RefCount;                // +0x1C
	bool Dirty;                  // +0x20  for IPersistStream
};
