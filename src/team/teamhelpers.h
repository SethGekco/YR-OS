#pragma once

// Not game functions: the member tests and steps the TeamClass functions
// repeat inline (CoordinateAttack, CoordinateMove, Regroup and the script
// handlers), each written once here.

#include "foot/footclass.h"
#include "locomotion/locomotionclass.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "team/teamclass.h"

namespace TeamHelpers
{

// The distance from `from` to `to` the way the inlined code takes it: the
// three differences squared and summed on the x87 (exact for any map
// distance), Math::sqrt (0x4CAC40), then _ftol.
inline int Inline_Distance(CoordStruct const & from, CoordStruct const & to)
{
	double const x = static_cast<double>(to.X - from.X);
	double const y = static_cast<double>(to.Y - from.Y);
	double const z = static_cast<double>(to.Z - from.Z);
	return FPU::Ftol(Math::sqrt(x * x + z * z + y * y));
}

// The test the team functions repeat before using a member: alive, with
// health, on the map unless a scenario is being set up, and either
// initiated or an aircraft.
inline bool Is_Active_Member(FootClass const * member)
{
	return TeamClass::IsUsable(member) && (member->IsInitiated || member->WhatAmI() == AbstractType::Aircraft);
}

// A member that is no initiated member yet: sent back to `spawn` when it is
// farther than the stray distance and has no destination, else initiated.
// Shared by CoordinateAttack, CoordinateMove, Regroup and the loading and
// unloading handlers (inlined in each). The answer: whether it was too far.
inline bool Gather_Straggler(TeamClass const * team, FootClass * member)
{
	int const stray = team->GetStrayDistance();
	if (member->DistanceFrom3D(team->SpawnCell) > stray) { // 0x5F6360
		if (member->Destination == nullptr) { // +0x5A4
			member->QueueMission(Mission::Move, false); // slot 122
			member->SetTarget(nullptr); // slot 242
			member->SetDestination(team->SpawnCell, true); // slot 288
		}
		return true;
	}
	member->IsInitiated = true;
	return false;
}

inline bool Is_Straggler(FootClass const * member)
{
	return TeamClass::IsUsable(member) && !member->IsInitiated;
}

// FootClass::Locomotor->Is_Moving (ILocomotion slot 4). The original raises
// a COM error (0x7DC720 with E_POINTER) for a foot without a locomotor;
// here such a foot is not moving.
inline bool Locomotor_Is_Moving(FootClass const * foot)
{
	return foot->Locomotor != nullptr && foot->Locomotor->Is_Moving(); // +0x674
}

} // namespace TeamHelpers
