// AircraftClass::Mission_Attack (wave 18, lower range).

#include "aircraft/aircraftclass.h"

#include "aircrafttype/aircrafttypeclass.h"
#include "cell/cellclass.h"
#include "game/initialvalues.h"
#include "house/houseclass.h"
#include "library/delta2.h"
#include "library/delta4.h"
#include "library/delta6.h"
#include "library/gamma2.h"
#include "library/gamma6.h"
#include "library/library.h"
#include "locomotion/locomotionclass.h"
#include "map/mapclass.h"
#include "mission/missioncontrolclass.h"
#include "rules/rulesclass.h"
#include "runtime/comerror.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "scenario/scenarioclass.h"
#include "types/weapontypeclass.h"

namespace {

// The FireError answers the steps tell apart (YRpp's names).
constexpr int FireOk = 0;
constexpr int FireFacing = 2;
constexpr int FireRearm = 3;
constexpr int FireRange = 8;
constexpr int FireCloaked = 9;

// The 16-bit direction of an angle in radians: less a quarter turn
// (0x7E2820), times -32768 / pi (0x7E2818), truncated (0x7C5F00), the
// low word kept.
unsigned short DirectionOf(double radians)
{
	double const quarterTurn = 0x1.921fb54442d18p+0;     // 0x7E2820
	double const unitsPerRadian = -0x1.45f07af68ecefp+13; // 0x7E2818
	return static_cast<unsigned short>(FPU::Ftol(FPU::Chop_Multiply(FPU::Chop_Subtract(radians, quarterTurn),
		unitsPerRadian)));
}

// What stands in the target's cell (its slot 18 coordinates as a point,
// 0x565730) is scattered away from where the aircraft is (0x481670 with
// true, false, false).
void ScatterAtTarget(AircraftClass * self)
{
	bool gone = false;
	if constexpr (Library::Points) {
		// LIBRARY Gamma2 (Ares 0.2): a target the shot destroyed (a
		// railgun's) scatters nothing.
		gone = Library::Gamma2::Target_Gone(self);
		// LIBRARY Gamma6 PreventScatter= (Ares 0.7): the warhead of the
		// weapon at the target.
		gone = gone || Library::Gamma6::Holds_Scatter(self);
		// LIBRARY Delta6 AircraftFiringForceScatter=, FiringForceScatter=
		// (Phobos 0.5).
		gone = gone || !Library::Delta6::Firing_Scatters(self);
	}
	if (gone) {
		return;
	}
	CoordStruct const here = self->Location; // +0x9C
	CoordStruct buffer;
	CoordStruct const * const there = self->Target->GetCoords(&buffer); // +0x2B4; slot 18
	MapClass::Instance.GetTargetCell(Point2D{there->X, there->Y})->ScatterContent(here, true, false, false);
}

// The first weapon's frames between salvos (+0xB0), read unchecked.
int FirstWeaponRof(AircraftClass * self)
{
	return self->GetWeapon(0)->WeaponType->ROF; // slot 254
}

// The second facing (and, for `both`, the first) turned toward the target
// (0x5F3DB0, 0x4C9220), each direction asked for anew.
void FaceTarget(AircraftClass * self, bool both)
{
	DirStruct direction;
	if (both) {
		self->PrimaryFacing.SetDesired(*self->GetTargetDirection(&direction, self->Target)); // +0x388
	}
	self->SecondaryFacing.SetDesired(*self->GetTargetDirection(&direction, self->Target)); // +0x3A0
}

// The step after an attack run that cannot fire now: the Rules'
// CurleyShuffle (+0x17E1) makes it 1 (turn and come again), else 4.
int ShuffleStep([[maybe_unused]] AircraftClass const * self)
{
	if constexpr (Library::Points) {
		// LIBRARY Delta6 [Aircraft] CurleyShuffle= (Phobos 0.5).
		return Library::Delta6::Curley_Shuffle(self, RulesClass::Instance->CurleyShuffle) ? 1 : 4;
	}
	return RulesClass::Instance->CurleyShuffle ? 1 : 4; // neg, sbb, and -3, add 4
}

} // namespace

// gamemd 0x417FE0 AircraftClass::Mission_Attack()
int AircraftClass::Mission_Attack()
{
	// The steps (+0xBC, the table at 0x418D58). Several answer at once;
	// the others fall to the mission control's delay at the end.
	switch (static_cast<unsigned>(MissionStatus)) {
	case 0:
		IsLocked = false; // +0x6D2
		MissionStatus = Target != nullptr ? 1 : 10; // +0x2B4
		return 1;
	case 1:
		IsLocked = false;
		if (ShouldLoseAmmo) { // +0x6C8
			ShouldLoseAmmo = false;
			--Ammo; // +0x2FC, no floor here
		}
		if (Target == nullptr || Ammo == 0) {
			MissionStatus = 10;
			break;
		}
		SetDestination(FindFireLocation(Target), true); // 0x4197C0; slot 288
		MissionStatus = Destination != nullptr ? 3 : 10; // +0x5A4
		break;
	case 3: {
		if (ShouldLoseAmmo) {
			ShouldLoseAmmo = false;
			--Ammo;
		}
		IsLocked = false;
		if (Target == nullptr || Ammo == 0) {
			MissionStatus = 10;
			return 1;
		}
		if (Is_Strafe() != 0) { // IFlyControl slot 6, through +0x6C0
			WeaponTypeClass const * const weapon = GetWeapon(0)->WeaponType; // slot 254
			if (DistanceFrom(Target) < weapon->Range) { // 0x5F6440; +0xB4
				MissionStatus = 4;
				return 1;
			}
			SetDestination(Target, true);
		} else {
			if (Is_Fighter() != 0) { // slot 7
				MissionStatus = 4;
				return 1;
			}
			// A missing locomotor (+0x674) raises E_POINTER (0x7DC720).
			bool moving = false;
			if constexpr (Fixes::Enabled) {
				// FIX AircraftAttackNoLocomotor: the executable raises
				// E_POINTER (0x7DC720, the game ends) for a missing
				// locomotor; this counts it as not moving.
				moving = Locomotor != nullptr && Locomotor->Is_Moving_Now();
			} else {
				if (Locomotor == nullptr) {
					ComSupport::Issue_Error(ComSupport::PointerError);
				}
				moving = Locomotor->Is_Moving_Now(); // ILocomotion slot 32
			}
			if (!moving) {
				MissionStatus = 4;
				return 1;
			}
		}
		if (Destination == nullptr) {
			MissionStatus = 1;
			return 1;
		}
		int const distance = DistanceFrom(Destination);
		if (distance < 0x200) {
			FaceTarget(this, false);
			if (distance >= 0x10) {
				return 1;
			}
			MissionStatus = 4;
			SetDestination(nullptr, true);
			return 1;
		}
		// Far off: the second facing turned from the first weapon's FLH
		// (slot 44, weapon 0, no offset) toward the destination (slot
		// 18): atan2 of (FLH Y - destination Y, destination X - FLH X),
		// the differences exact (fild, fisub). (The original's test of
		// the two points being level in X and Y stores a 0 that the
		// direction then overwrites.)
		CoordStruct destinationBuffer;
		CoordStruct const * const destination = Destination->GetCoords(&destinationBuffer);
		CoordStruct flhBuffer;
		CoordStruct const * const flh = GetFLH(&flhBuffer, 0, CoordStruct{0, 0, 0});
		double const y = static_cast<double>(flh->Y) - static_cast<double>(destination->Y);
		double const x = static_cast<double>(destination->X) - static_cast<double>(flh->X);
		DirStruct direction{};
		direction.Raw = DirectionOf(Math::atan2(y, x)); // 0x4CAE30
		SecondaryFacing.SetDesired(direction);
		return 1;
	}
	case 4: {
		if (Target == nullptr || Ammo == 0) {
			MissionStatus = 10;
			return 1;
		}
		if (Is_Strafe() == 0) {
			FaceTarget(this, true);
		}
		int const error = GetFireError(Target, SelectWeapon(Target), true); // slot 240; slot 185
		switch (error) { // the byte map at 0x418D98
		case FireOk: {
			ShouldLoseAmmo = true;
			for (int shot = 0; shot < GetWeapon(SelectWeapon(Target))->WeaponType->Burst; ++shot) { // +0x9C
				Fire(Target, SelectWeapon(Target)); // slot 243
			}
			ScatterAtTarget(this);
			if (Is_Strafe() != 0) {
				// LIBRARY Delta2 Strafing.Shots= (Phobos 0.2).
				MissionStatus = Library::Points ? Library::Delta2::Strafe_Next_Step(this, 6) : 6;
				IsLocked = true;
				if constexpr (Library::Points) {
					// LIBRARY Delta4 Strafing.* (Phobos 0.4): the run counted
					// past 5 shots (2: one shot, over after its end delay),
					// ammunition per shot.
					int const verdict = Library::Delta4::Strafe_First_Shot(this);
					if (verdict == 2) {
						MissionStatus = 3;
						return Library::Delta4::Strafe_End_Delay(this);
					}
					if (verdict == 1) {
						MissionStatus = 6;
					}
				}
				return FirstWeaponRof(this);
			}
			if (Is_Fighter() != 0) {
				IsLocked = true;
				MissionStatus = Ammo > 0 ? 1 : 10; // setg, dec, and 9, inc
				return FirstWeaponRof(this);
			}
			MissionStatus = 5;
			return 1;
		}
		case FireFacing:
			if (Ammo == 0) {
				MissionStatus = 10;
				return 1;
			}
			if (IsCloseEnoughToAttack(Target) && Is_Strafe() == 0) { // slot 235
				MissionStatus = Is_Fighter() != 0 ? 4 : ShuffleStep(this);
			} else {
				MissionStatus = 1;
			}
			return Is_Strafe() != 0 ? 45 : 1;
		case FireRearm:
			return 1;
		case FireCloaked:
			Uncloak(false); // slot 279
			return 1;
		default:
			// AMMO, ROTATING, ILLEGAL, CANT, MOVING, RANGE and anything
			// else.
			if (Ammo == 0) {
				MissionStatus = 10;
				return 1;
			}
			if (Is_Strafe() != 0) {
				return 1;
			}
			MissionStatus = 5;
			return 1;
		}
	}
	case 5: {
		if (Target == nullptr) {
			MissionStatus = 10;
			return 1;
		}
		FaceTarget(this, true);
		int const error = GetFireError(Target, SelectWeapon(Target), true);
		switch (error) { // the byte map at 0x418DB8
		case FireOk:
			Fire(Target, SelectWeapon(Target));
			if constexpr (Library::Points) {
				// LIBRARY Delta2 (Phobos 0.2): Burst= for this shot too.
				Library::Delta2::Extra_Burst(this);
			}
			ScatterAtTarget(this);
			if (Ammo == 0) {
				MissionStatus = 10;
				break;
			}
			MissionStatus = ShuffleStep(this);
			break;
		case FireFacing:
			if (Ammo == 0) {
				MissionStatus = 10;
				break;
			}
			if (IsCloseEnoughToAttack(Target) && Is_Strafe() == 0) {
				MissionStatus = ShuffleStep(this);
			} else {
				MissionStatus = 1;
			}
			if (Is_Strafe() != 0) {
				return 45;
			}
			break;
		case FireRearm:
			break;
		case FireCloaked:
			Uncloak(false);
			break;
		default:
			if (Ammo == 0) {
				MissionStatus = 10;
				break;
			}
			MissionStatus = IsCloseEnoughToAttack(Target) ? ShuffleStep(this) : 1;
			break;
		}
		break;
	}
	case 6:
	case 7:
	case 8:
	case 9: {
		// The strafing run's shots: one each step (6, 7, 8 hand on to the
		// next; 9 ends the run at 3).
		if (Target == nullptr) {
			MissionStatus = 10;
			return 1;
		}
		int const step = MissionStatus;
		int const error = GetFireError(Target, SelectWeapon(Target), true);
		// The byte maps at 0x418DD0, 0x418DE8, 0x418E00 (6 to 8) and
		// 0x418E14 (9): OK, FACING, RANGE and CLOAKED fire; RANGE first
		// heads for the target again, but for 9.
		bool const fires = error == FireOk || error == FireFacing || error == FireRange || error == FireCloaked;
		if (!fires) {
			if (Ammo == 0) {
				MissionStatus = 10;
				IsLocked = false;
			}
			return 1;
		}
		if (step != 9 && error == FireRange) {
			SetDestination(Target, true);
		}
		if constexpr (Library::Points) {
			// LIBRARY Delta2 Strafing.SimulateBurst= (Phobos 0.2).
			Library::Delta2::Strafe_Burst(this, step);
		}
		Fire(Target, SelectWeapon(Target));
		if constexpr (Library::Points) {
			// LIBRARY Delta2 (Phobos 0.2): Burst= for each pass.
			Library::Delta2::Extra_Burst(this);
		}
		ScatterAtTarget(this);
		if constexpr (Library::Points) {
			// LIBRARY Delta4 Strafing.* (Phobos 0.4): step 6 again until the
			// run's last shot, then its end delay; ammunition per shot.
			int const verdict = Library::Delta4::Strafe_Shot(this);
			if (verdict == 1) {
				SetDestination(Target, true);
				MissionStatus = 6;
				return FirstWeaponRof(this);
			}
			if (verdict == 2) {
				MissionStatus = 3;
				return Library::Delta4::Strafe_End_Delay(this);
			}
		}
		if (step != 9) {
			SetDestination(Target, true);
			MissionStatus = step + 1;
			return FirstWeaponRof(this);
		}
		MissionStatus = 3;
		// The first weapon's Range (+0xB4) and 0x400 over the type's Speed
		// (+0x6C4, +0x678), truncated toward zero (idiv). A Speed of 0 is
		// a divide fault.
		int const speed = Type->Speed;
		if constexpr (Fixes::Enabled) {
			// FIX AircraftAttackNoSpeed: the executable divides by a Speed
			// of 0 (an integer divide fault); this answers 1 then.
			if (speed == 0) {
				return 1;
			}
		}
		return (GetWeapon(0)->WeaponType->Range + 0x400) / speed;
	}
	case 10: {
		IsLocked = false;
		if (ShouldLoseAmmo) {
			ShouldLoseAmmo = false;
			if (Ammo > 0) {
				--Ammo;
			}
		}
		if (Ammo == 0) {
			if (Spawned || Owner->IsControlledByHuman()) { // +0x3D4; +0x21C, 0x50B730
				SetTarget(nullptr); // slot 242
			}
		} else if (Target != nullptr) {
			MissionStatus = 1;
			return 1;
		}
		// Out of ammunition or without a target: off to a cell on the
		// house's edge (0x50DA80; 0x4AA440 with the zero cell at 0x889E68
		// twice, speed type 4, checked, zone 0).
		IsLocked = false;
		CellStruct const none{InitialValues::g_889e68, InitialValues::g_889e6a}; // 0x889E68
		CellStruct buffer;
		CellStruct const cell = *MapClass::Instance.PickCellOnEdge(&buffer, Owner->GetEdge(), none, none, 4, true,
			static_cast<MovementZone>(0));
		SetDestination(MapClass::Instance.GetCellAt(cell), true); // 0x5657A0
		IsReturningFromAttackRun = false; // +0x6D5
		if (Airstrike != nullptr && Ammo > 0) { // +0x294
			QueueMission(Mission::Retreat, false); // slot 122
		} else {
			EnterIdleMode(false, true); // slot 289
		}
		IsReturningFromAttackRun = true;
		return 1;
	}
	default:
		// 2 and unknown steps.
		break;
	}
	int const delay = FPU::Ftol(FPU::Chop_Multiply(GetMissionControl()->Rate, 900.0)); // 0x5B3A00; +0x10; 0x7E27F8
	return delay + ScenarioClass::Instance->Random.RandomRanged(0, 2); // +0x218; 0x65C7E0
}
