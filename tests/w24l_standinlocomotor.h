#pragma once

// A locomotor stand-in for test feet. In the game every unit, soldier and
// aircraft has a locomotor (the type's, made in the constructor), and the
// executable raises a COM error (0x7DC720 with E_POINTER) wherever it asks
// a missing one (FootClass::GetDestination, InWhichLayer, Mission_Move,
// SetDestination, StopMoving, Unlimbo, AircraftClass::InWhichLayer,
// IsInAir, IsOnFloor and more; the guards are FIXes under Fixes::Enabled).
// Test feet get no locomotor unless a COM class is registered, so rigs that
// run those paths lend them this one: it answers what the earlier guards
// answered for a missing locomotor, so the expected values stay as they
// were.
//   Head_To_Coord   the zero coordinate (0x8B3DA8): GetDestination answers
//                   the foot's own position
//   In_Which_Layer  Ground
//   Is_Moving (and the slots built on it)  false (the base's answer)
//   Is_To_Have_Shadow  false (no locomotor shadow)
//   Destination     the zero coordinate (going nowhere)
//   GetClassID      the zero id (no jumpjet, no hover)
// Its reference count starts high so the releases of the code under test
// never delete it.

#include "fakes.h"

#include "game/initialvalues.h"
#include "platform/com.h"

struct StandInLocomotor : FakeLocomotion
{
	StandInLocomotor() { RefCount = 1 << 20; }
	CoordStruct OPENYR_SYSTEM_CALL Head_To_Coord() override
	{
		return CoordStruct{InitialValues::g_8b3da8, InitialValues::g_8b3dac, InitialValues::g_8b3db0};
	}
	CoordStruct OPENYR_SYSTEM_CALL Destination() override
	{
		return CoordStruct{InitialValues::g_a8f200, InitialValues::g_a8f204, InitialValues::g_a8f208};
	}
	Layer OPENYR_SYSTEM_CALL In_Which_Layer() override { return Layer::Ground; }
	bool OPENYR_SYSTEM_CALL Is_To_Have_Shadow() override { return false; }
	long OPENYR_SYSTEM_CALL GetClassID(ClassID * id) const override
	{
		*id = ClassID{};
		return 0;
	}
};

// A COM creator for the real constructors (UnitClass, InfantryClass,
// AircraftClass make their type's locomotor by class id): registered with
// Platform_RegisterComClass under the type's id, it makes a stand-in (never
// deleted, its count being high).
inline long MakeStandInLocomotor(ClassID const & interfaceId, void ** out)
{
	return (new StandInLocomotor)->QueryInterface(interfaceId, out);
}

// Lends one stand-in to each foot given while it is in scope, and takes it
// back (the holder nulled when it still holds the stand-in) at the end.
// Declare it after the feet so it ends first.
struct LentLocomotor
{
	template<class... Feet>
	explicit LentLocomotor(Feet &... feet)
	{
		(Lend(feet), ...);
	}
	~LentLocomotor()
	{
		for (int i = 0; i < Count; ++i) {
			if (Lent[i]->Locomotor == &Legs) {
				Lent[i]->Locomotor = nullptr;
			}
		}
	}
	LentLocomotor(LentLocomotor const &) = delete;
	LentLocomotor & operator=(LentLocomotor const &) = delete;

	void Lend(FootClass & foot)
	{
		if (foot.Locomotor == nullptr && Count < 16) {
			foot.Locomotor = &Legs;
			Lent[Count++] = &foot;
		}
	}

	StandInLocomotor Legs;
	FootClass * Lent[16] = {};
	int Count = 0;
};
