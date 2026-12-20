// BuildingClass: the attack, repair and missile missions (wave 19a,
// foundation). Mission_Attack is converted from the disassembly: Ghidra
// did not follow its fire-error jump table (0x44B728), so the pseudocode
// lacks the cases.

#include "building/buildingclass.h"

#include "buildingtype/buildingtypeclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "library/beta4.h"
#include "library/delta6.h"
#include "library/gamma2.h"
#include "library/library.h"
#include "mission/missioncontrolclass.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "scenario/scenarioclass.h"
#include "types/technotypeclass.h"

#include <cstdlib>

namespace {

// YRpp FireError, as GetFireError (slot 240) answers it.
enum : int {
	FireOK = 0,
	FireAmmo = 1,
	FireFacing = 2,
	FireRearm = 3,
	FireRotating = 4,
	FireIllegal = 5,
	FireCant = 6,
	FireMoving = 7,
	FireRange = 8,
	FireCloaked = 9,
	FireBusy = 10,
};

// The magnitude of a 16-bit facing difference (movswl, cltd, xor, sub).
int Magnitude(unsigned short difference)
{
	return std::abs(static_cast<int>(static_cast<short>(difference)));
}

// `target` when it is an aircraft (WhatAmI, slot 11, kind 2), else null.
ObjectClass * AsAircraft(AbstractClass * target)
{
	return target != nullptr && target->WhatAmI() == AbstractType::Aircraft ? static_cast<ObjectClass *>(target) : nullptr;
}

// The distance from `from` to `to` in leptons as the prism search works it
// out: dx and dy as doubles, dz through a float (exact for map
// coordinates), the squares summed dx, dz, dy (chopped; exact here), the
// game's root (0x4CAC40) truncated (_ftol).
int PrismDistance(CoordStruct const & from, CoordStruct const & to)
{
	double const dx = static_cast<double>(from.X - to.X);
	double const dy = static_cast<double>(to.Y - from.Y);
	double const dz = static_cast<double>(static_cast<float>(from.Z - to.Z));
	double const sum = FPU::Chop_Add(FPU::Chop_Add(FPU::Chop_Multiply(dx, dx), FPU::Chop_Multiply(dz, dz)),
		FPU::Chop_Multiply(dy, dy));
	return FPU::Ftol(Math::sqrt(sum)); // 0x7C5F00
}

} // namespace

// gamemd 0x44ACF0 BuildingClass::Mission_Attack()
int BuildingClass::Mission_Attack()
{
	BuildingTypeClass const * const type = Type; // +0x520

	if (type->SAM) { // +0x16B8
		switch (MissionStatus) { // +0xBC
		case 0: {
			// A powered drain waits for full power (fcomp with C0: below
			// 1.0, or unordered).
			if (type->Powered && type->Drain > 0 // +0x1573, +0xEE4
				&& !(Owner->GetPowerPercentage() >= 1.0)) { // +0x21C; 0x4FCE30
				return 1;
			}
			ObjectClass * const aircraft = AsAircraft(Target); // +0x2B4
			if (Target == nullptr || aircraft == nullptr || aircraft->GetZ() == 0) { // slot 116
				SetTarget(nullptr); // slot 242
				MissionStatus = 0;
				QueueMission(Mission::Guard, false); // slot 122
				NextMission();                        // slot 123
				return 1;
			}
			if (PrimaryFacing.IsRotating()) { // +0x388; 0x4C9480
				return 1;
			}
			DirStruct buffer{};
			DirStruct const * const toward = FireAngleTo(&buffer, Target); // slot 314
			DirStruct const current = PrimaryFacing.Current(); // 0x4C93D0
			if (Magnitude(static_cast<unsigned short>(current.Raw - toward->Raw)) <= 0x2000) {
				MissionStatus = 1;
				return 1;
			}
			DirStruct again{};
			PrimaryFacing.SetDesired(*FireAngleTo(&again, Target)); // 0x4C9220
			return 1;
		}
		case 1: {
			ObjectClass * const aircraft = AsAircraft(Target);
			if (Target == nullptr || aircraft == nullptr || aircraft->GetZ() == 0) {
				SetTarget(nullptr);
				MissionStatus = 0;
				return 1;
			}
			int const error = GetFireError(Target, 0, true); // slot 240
			if (error == FireIllegal || error == FireCant || error == FireRange) {
				SetTarget(nullptr);
				MissionStatus = 0;
				return 1;
			}
			if (error == FireFacing) {
				MissionStatus = 0;
				return 1;
			}
			if (error != FireOK) {
				return 1;
			}
			Fire(Target, 0); // slot 243
			Fire(Target, 1);
			MissionStatus = 0;
			return 1;
		}
		default: {
			// AARate minutes as frames (x 900, _ftol) plus 0 to 2.
			int const frames = FPU::Ftol(FPU::Chop_Multiply(GetMissionControl()->AARate, 900.0)); // 0x5B3A00; +0x18; 0x7E27F8
			return frames + ScenarioClass::Instance->Random.RandomRanged(0, 2); // 0xA8B230, +0x218; 0x65C7E0
		}
		}
	}

	if (Target == nullptr) {
		SetTarget(nullptr);
		SupportingPrisms = 0; // +0x664
		if (IsNotWarpingIn()) { // slot 268
			TryNextPlanningTokenNode(); // 0x705D60 -> 0x6385C0
		}
		if (GetCurrentMission() == Mission::Wait) { // slot 97
			return 1;
		}
		QueueMission(Mission::Guard, false);
		NextMission();
		return 1;
	}

	int const weaponIndex = SelectWeapon(Target); // slot 185
	IsReadyToCommence = true; // +0x6DD
	int error = GetFireError(Target, weaponIndex, true);
	if (error == FireFacing && HasTurret() && Type->TurretAnimIsVoxel) { // slot 255; +0x16C5
		// A voxel turret snaps onto the target when the turn left is no
		// more than the type's ROT allows: its low byte as the high byte
		// of a signed short (ROT 0: always).
		DirStruct buffer{};
		DirStruct const toward = *FireAngleTo(&buffer, Target);
		int const rot = Type->ROT; // +0x71C
		bool snap = true;
		if (rot != 0) {
			DirStruct const current = PrimaryFacing.Current();
			int const limit = Magnitude(static_cast<unsigned short>((rot & 0xFF) << 8));
			snap = !(limit < Magnitude(static_cast<unsigned short>(current.Raw - toward.Raw)));
		}
		if (snap) {
			PrimaryFacing.SetCurrent(toward); // 0x4C9300
			error = GetFireError(Target, weaponIndex, true);
		}
	}

	// Turn toward the target, if one is left, and clear the accumulated
	// time (0x44B14E).
	auto turn = [this]() {
		if (Target != nullptr) {
			DirStruct buffer{};
			PrimaryFacing.SetDesired(*FireAngleTo(&buffer, Target));
		}
		MissionAccumulateTime = 0; // +0xC4
		return 1;
	};

	switch (error) { // the table at 0x44B728
	case FireOK:
		break;
	case FireAmmo:
	case FireIllegal:
	case FireCant:
	case FireRange:
		SetTarget(nullptr);
		SupportingPrisms = 0;
		if (IsNotWarpingIn()) {
			TryNextPlanningTokenNode();
		}
		if (GetCurrentMission() == Mission::Wait) {
			return 1;
		}
		if (Type->IsGattling) { // +0xCD5
			GattlingRateDown(MissionAccumulateTime); // 0x70E000
			MissionAccumulateTime = 0;
		}
		QueueMission(Mission::Guard, false);
		NextMission();
		return turn();
	case FireFacing:
	case FireRearm:
		if (Target != nullptr) {
			DirStruct buffer{};
			PrimaryFacing.SetDesired(*FireAngleTo(&buffer, Target));
		}
		if (Type->IsGattling) {
			GattlingRateUp(MissionAccumulateTime); // 0x70DE70
			MissionAccumulateTime = 0;
		} else if (error == FireRearm) {
			++TurretAnimFrame; // +0x148
		}
		return 2;
	case FireBusy:
		if (Type->IsGattling) {
			GattlingRateDown(MissionAccumulateTime);
			MissionAccumulateTime = 0;
		}
		return 1;
	case FireCloaked:
		Uncloak(false); // slot 279
		if (Type->IsGattling) {
			GattlingRateDown(MissionAccumulateTime);
			MissionAccumulateTime = 0;
		}
		return turn();
	default: // ROTATING, MOVING and anything above BUSY
		return turn();
	}

	// FireOK.
	bool prism = false; // Gamma 2's prism towers
	if constexpr (Library::Points) {
		// LIBRARY Gamma2 Prism forwarding (Ares 0.2): the networks;
		// Overpowerable=.
		prism = !(UpgradeLevel != 0 && Upgrades[0] != nullptr) && Library::Gamma2::Prism_Attack(this, weaponIndex);
	}
	if (prism) {
	} else if (UpgradeLevel != 0 && Upgrades[0] != nullptr) { // +0x702, +0x5EC
		if (Upgrades[0]->FiresRepeatedly()) { // 0x712130
			Fire(Target, 0);
			Fire(Target, 1);
		}
	} else if (Library::Points ? Library::Beta4::Is_Prism(Type) : Type == RulesClass::Instance->PrismType) { // 0x8871E0, +0x498
		// LIBRARY Beta6 PrismType= per building (NPSE 2.0), here and below.
		CoordStruct here{};
		GetRenderCoords(&here); // slot 43
		BuildingClass * supporter = nullptr;
		int nearest = 0x7FFFFFFF;
		if (SupportingPrisms < (Library::Points ? Library::Beta4::Prism_Max(this) : RulesClass::Instance->PrismSupportMax)) { // +0x664; +0x4A0
			int const count = Owner->Buildings.Count; // +0x68
			for (int i = 0; i < count; ++i) {
				BuildingClass * const candidate = Owner->Buildings.Items[i];
				if (candidate == nullptr || !candidate->IsAlive // +0x90
					|| (Library::Points ? !Library::Beta4::Prism_Supports(candidate, this)
										: candidate->Type != RulesClass::Instance->PrismType)
					|| candidate->RearmTimer.GetTimeLeft() != 0 // +0x2EC, inlined
					|| candidate->DelayBeforeFiring != 0 // +0x714
					|| candidate->IsBeingDrained() // 0x70FEC0
					|| candidate->GetCurrentMission() == Mission::Attack
					|| candidate == this
					// LIBRARY Beta4 (NPatch Extended's fix 18): not one
					// being built or sold.
					|| (Library::Points && Library::Beta4::Prism_Cannot_Support(candidate))) {
					continue;
				}
				CoordStruct there{};
				candidate->GetRenderCoords(&there);
				int const distance = PrismDistance(here, there);
				if (distance > GetWeaponRange(1)) { // slot 90
					continue;
				}
				if (supporter == nullptr || distance < nearest) {
					supporter = candidate;
					nearest = distance;
				}
			}
		}
		if (supporter != nullptr) {
			// The supporter charges toward this tower's firing point
			// (StartDelayedFire, 0x4504F0, inlined on the supporter).
			++SupportingPrisms;
			CoordStruct flh{};
			GetFLH(&flh, 0, CoordStruct{0, 0, 0}); // slot 44
			supporter->StartDelayedFire(2, flh);
		} else {
			// The tower charges itself; X carries the weapon (0). The
			// executable stores two leftover stack words as Y and Z, which
			// stage 1 never reads (UpdateDelayedFire); they are 0 here.
			StartDelayedFire(1, CoordStruct{0, 0, 0}); // inlined
		}
	} else if (Type->IsAnimDelayedFire // +0x16A7
		// LIBRARY Delta6 IsAnimDelayedBurst=no (Phobos 0.5): a burst's
		// later shots without the charge.
		&& !(Library::Points && Library::Delta6::Burst_Uncharged(this))) {
		// X carries the weapon; the leftover stack words of Y and Z are 0
		// here, as above.
		StartDelayedFire(1, CoordStruct{weaponIndex, 0, 0}); // inlined
	} else {
		Fire(Target, weaponIndex);
	}

	if (Type->IsGattling) {
		GattlingRateUp(MissionAccumulateTime);
		MissionAccumulateTime = 0;
		return 1;
	}
	++TurretAnimFrame; // +0x148
	return 1;
}
