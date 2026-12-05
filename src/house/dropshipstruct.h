#pragma once

#include "runtime/timer.h"

class TechnoTypeClass;

// One of the three drop ships of the (unused) dropship loadout screen
// (YRpp HouseClass.h, struct DropshipStruct), 0x2C bytes.
struct DropshipStruct
{
	// The timer is started on the current frame for the longest possible
	// time; the count and cost are zero. The types are left as they were.
	DropshipStruct();

	// Does nothing (a lone ret in the executable).
	~DropshipStruct();

	// (?) The loader's step for a drop ship (HouseClass::Load runs it on
	// each of the three): the first Count types are handed to the swizzle
	// manager. Named by behavior.
	void Swizzle_Types();

	// (?) 0x4B6AB0: type `index` taken off the drop ship: false (nothing
	// done) unless 0 <= index < Count. The scenario's allowance gives the
	// pick back: the first entry of ScenarioClass::Instance's
	// AllowableUnits that is the type and whose maximum
	// (AllowableUnitMaximums) is not -1 (unlimited) has its
	// DropshipUnitCounts lowered by one (the list's count read again each
	// step; an empty list skips the search). Then TotalCost loses the
	// type's cost (GetCost, slot 43), the later types move down one and
	// the slot freed at the end is cleared; true. Quirk kept: only Count
	// bounds the index and the moves, so with a Count above five they run
	// past Types into TotalCost and on (FIX DropshipRemoveBound: false for
	// an index of 5 or more, the moves stopped at the fifth slot). Named
	// by behavior.
	bool Remove_Type(int index);

	// (?) 0x4B6B80: unknown_C cleared, every type taken off (Remove_Type(0)
	// as many times as Count was), then Count and TotalCost set to 0.
	// Named by behavior.
	void Clear();

	// (?) 0x4B69E0: `type` put on the drop ship: false with five aboard
	// (Count above 4). The scenario's allowance is searched as
	// Allowance_Index does (the list's count read once): the first entry of
	// AllowableUnits that is the type with a maximum other than -1; false
	// when its DropshipUnitCounts has reached that maximum. Then the type
	// goes into the next slot, Count grows, TotalCost gains its cost
	// (GetCost, slot 43) and the entry found (if any) counts one more;
	// true. Nothing calls it. Named by behavior.
	bool Add_Type(TechnoTypeClass * type);

	// (?) 0x4B6BE0: type `index`, unchecked. Nothing calls it. Named by
	// behavior.
	TechnoTypeClass * Get_Type(int index) const;

	// (?) 0x4B6BF0: the index of `type` in the scenario's AllowableUnits,
	// the first entry that is the type with a maximum
	// (AllowableUnitMaximums) other than -1; -1 when there is none or the
	// list is empty. A __thiscall on the type in the executable. Nothing
	// calls it. Named by behavior.
	static int Allowance_Index(TechnoTypeClass const * type);

	CDTimerClass Timer;          // +0x00
	unsigned char unknown_C = 0; // +0x0C  YRpp: unknown_C
	int Count = 0;               // +0x10
	TechnoTypeClass * Types[5];  // +0x14  not written by the constructor
	int TotalCost = 0;           // +0x28
};
