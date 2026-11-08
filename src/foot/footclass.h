#pragma once

#include "runtime/vectorclass.h"
#include "techno/technoclass.h"

class AbstractClass;

// A game object that moves: units, infantry, aircraft (YRpp FootClass.h),
// a TechnoClass (0x520 bytes) followed by the movement state, 0x6C0 bytes
// in all. Only the fields the converted functions touch are declared, with
// their original offsets. The vtable (0x7E8C94, 341 slots) adds 32 to
// TechnoClass's 309; the slots declared are those converted or frontier
// code calls. A slot whose body is not converted is pure here (docs/PLAN.md,
// wave 4a).
class FootClass : public TechnoClass
{
public:
	// Slot 48 (+0xC0). 0x41C070 is vtable-only: mov al, [ecx+0x6B6].
	bool IsStandingStill() const override { return FrozenStill; }

	// Slots 189 and 190 (+0x2F4, +0x2F8). 0x41C150 / 0x41C160 are
	// vtable-only: the field at +0x560.
	CellStruct * GetLastFlightMapCoords(CellStruct * result) const override
	{
		*result = LastFlightMapCoords;
		return result;
	}
	void SetLastFlightMapCoords(CellStruct cell) override { LastFlightMapCoords = cell; }

	// Slot 288 (+0x480). Pure: FootClass's body (0x4D94B0, 612 bytes) is not
	// converted.
	void SetDestination(AbstractClass * destination, bool unknown) override = 0;

	// Slot 310 (+0x4D8): a gunner left. 0x4DE760 is vtable-only: ret 4.
	virtual void RemoveGunner(FootClass * gunner) { (void)gunner; }

	// Slot 334 (+0x538). Pure: the pseudocode of 0x4DB1A0 drops the x87
	// arithmetic the speed is scaled with; it waits for a conversion from
	// the disassembly.
	virtual int GetCurrentSpeed() const = 0;

	// Slot 337 (+0x544). 0x4D3710 is vtable-only: SpeedPercentage clamped
	// to [0, 1] (a NaN gives 0).
	virtual void SetSpeedPercentage(double percentage);

	// Drops the destination and the word before it (?); the locomotor is
	// not told.
	void AbortMotion();

	// Empties the queue of destinations.
	void ClearNavigationList();

	// Whether another jumpjet occupies this object's cell. (The name is
	// YRpp's; the answer is true when the cell is taken, quirk kept.)
	bool Jumpjet_LocationClear() const;

	// Records `cell` as the cell this jumpjet occupies, first releasing the
	// old cell's Jumpjet slot when it points here (unless the new cell is
	// the no-cell value).
	void Jumpjet_OccupyCell(CellStruct cell);

	// Takes the first passenger out; when the type has a Gunner and no
	// passenger is left, the gunner is removed (through the vtable).
	FootClass * RemoveFirstPassenger();

	CellStruct LastFlightMapCoords{};       // +0x560  the cell the aircraft tracker last saw
	CellStruct CurrentJumpjetMapCoords{};   // +0x564  the cell this jumpjet occupies
	double SpeedPercentage = 0.0;           // +0x578
	AbstractClass * unknown_5A0 = nullptr;      // +0x5A0  YRpp: unknown_5A0
	AbstractClass * Destination = nullptr;      // +0x5A4
	AbstractClass * LastDestination = nullptr;  // +0x5A8
	DynamicVectorClass<AbstractClass *> NavQueue; // +0x5AC  the destinations to visit in turn
	bool FrozenStill = false;               // +0x6B6  frozen in place (magnetron, warping)
};

// (?) The cell value Jumpjet_OccupyCell treats as "no cell": a CellStruct
// global at 0x8B3D88 in uninitialized storage, so (0, 0) until the function
// at 0x4DD890 (not converted) writes it. Named by behavior.
extern CellStruct Jumpjet_NoCell;
