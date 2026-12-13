#include "library/gamma2.h"

#include "library/gamma2cursor.h"
#include "library/library.h"
#include "mission/missioncontrolclass.h"
#include "platform/com.h"
#include "saveload/classids.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"

// Not game functions: library Gamma 2, Ares 0.2 to 0.2p2; gamma2.h.

namespace Library {
namespace Gamma2 {

namespace {

// The interval of gamemd's own animated superweapon cursors (the nuke's,
// 53, and the lightning storm's, 50).
int const CursorInterval = 4;

DisplayClass::MouseCursor Animated[3];
bool AnimatedMade = false;

} // namespace

bool In_Series()
{
	return Gamma_Series() >= 2;
}

DisplayClass::MouseCursor const * Cursor_Data(int cursor)
{
	if (!In_Series()) {
		return nullptr;
	}
	int const cursors[3] = {47, 57, 58}; // paradrop, Iron Curtain, Chronosphere
	if (!AnimatedMade) {
		for (int i = 0; i < 3; ++i) {
			Animated[i] = DisplayClass::Cursors[cursors[i]];
			Animated[i].Interval = CursorInterval;
		}
		AnimatedMade = true;
	}
	for (int i = 0; i < 3; ++i) {
		if (cursor == cursors[i]) {
			return &Animated[i];
		}
	}
	return nullptr;
}

bool Jumpjet_Sinks(TechnoTypeClass const * type)
{
	if (!In_Series() || type == nullptr || type->SpeedType != 3) {
		return false;
	}
	return type->JumpJet || Platform_SameId(type->Locomotor, ClassIds::JumpjetLocomotion);
}

int Elite_Attack_Voice(int elite, int rookie)
{
	return In_Series() && elite == -1 ? rookie : elite;
}

void Free_Building(TechnoClass * unit)
{
	if (In_Series() && unit != nullptr && unit->WhatAmI() == AbstractType::Building) {
		unit->QueueMission(Mission::Guard, false);
	}
}

void Reset()
{
}

} // namespace Gamma2
} // namespace Library
