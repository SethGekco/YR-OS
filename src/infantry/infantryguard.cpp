// InfantryClass::Mission_Guard and Mission_AreaGuard with the deployer
// logic they share, and ApproachTarget (wave 20b, lower range), read in
// the disassembly of 0x51F620, 0x51F640, 0x521320, 0x522340 and 0x522550.
#include "infantry/infantryclass.h"

#include "cell/cellclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "library/delta2.h"
#include "library/delta3.h"
#include "library/gamma1.h"
#include "library/gamma12.h"
#include "library/library.h"
#include "locomotion/locomotionclass.h"
#include "map/mapclass.h"
#include "mission/missioncontrolclass.h"
#include "radsite/radsiteclass.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "runtime/randomizer.h"
#include "scenario/scenarioclass.h"
#include "types/weapontypeclass.h"

namespace {

// Rate x 900.0 (0x7E27F8), _ftol (0x7C5F00), plus a draw of the
// scenario's generator in [low, high] (+0x218, 0x65C7E0), drawn after the
// product is cut.
int Delay(InfantryClass const * infantry, int low, int high)
{
	int const delay = FPU::Ftol(FPU::Chop_Multiply(infantry->GetMissionControl()->Rate, 900.0)); // 0x5B3A00; +0x10
	return delay + ScenarioClass::Instance->Random.RandomRanged(low, high);
}

// The cell coordinate of a lepton coordinate: (c + ((c >> 31) & 0xFF)) >> 8,
// a division by 256 toward zero, compared as a short.
short CellOf(int coordinate)
{
	return static_cast<short>(coordinate / 256);
}

bool PlayingDeployed(Sequence playing)
{
	return playing == Sequence::Deploy || playing == Sequence::Deployed || playing == Sequence::DeployedFire
		|| playing == Sequence::DeployedIdle;
}

} // namespace

// gamemd 0x521320 InfantryClass::Guard_Deployer() (?)
int InfantryClass::Guard_Deployer()
{
	if (PlayingDeployed(SequenceAnim)) { // +0x6C4
		if (Type->UndeployDelay > -1) { // +0x6C0, +0x6C4 of the type
			PlayAnim(Sequence::Undeploy, false, false); // slot 342
			return Type->Sequence->Sequences[static_cast<int>(Sequence::Undeploy)].CountFrames; // +0xE3C, +0x460
		}
		if (!Type->DeployFire) { // +0x6AC
			return -1;
		}
		// LIBRARY Gamma12 IsDesolator= (Ares 3.0): the ground fire by the
		// key (else the [DESO] name), not ImmuneToRadiation=.
		if (!(Library::Points && Library::Gamma12::In_Series() ? Library::Gamma1::Is_Desolator(Type, IsTypeNamed("DESO"))
																: Type->ImmuneToRadiation)) { // +0xD37
			vt_entry_428(); // slot 266
			return Delay(this, 0, 2);
		}
		CellStruct cell;
		RadSiteClass * const site = MapClass::Instance.GetCellAt(*GetMapCoords(&cell))->GetRadSite(); // slot 110; 0x5657A0; 0x487C80
		// The weapon type's RadLevel (+0x158) read unchecked.
		WeaponTypeClass const * const weapon = GetWeapon(1)->WeaponType; // slot 254
		int third = 0;
		if constexpr (Fixes::Enabled) {
			// FIX InfantryDeployNoWeapon: the executable reads a missing
			// secondary weapon type's RadLevel through a null pointer (a
			// fault); this takes the level as 0.
			third = weapon != nullptr ? weapon->RadLevel / 3 : 0; // +0x158; toward zero
		} else {
			third = weapon->RadLevel / 3;
		}
		if (site == nullptr || site->GetRadLevel() < third) { // 0x65B510
			SetTarget(MapClass::Instance.GetCellAt(*GetMapCoords(&cell))); // slot 110; 0x5657A0; slot 242
			// LIBRARY Delta2 (Phobos 0.2): a cloaked one uncloaks to fire.
			if (Library::Points ? Library::Delta2::Deploy_Fire_Ready(this, Target) : GetFireError(Target, 1, true) == 0) { // +0x2B4; slot 240
				Fire(Target, 1); // slot 243
				SetTarget(nullptr);
				PlayAnim(Sequence::DeployedFire, false, false);
				return Type->Sequence->Sequences[static_cast<int>(Sequence::DeployedFire)].CountFrames; // +0x418
			}
			SetTarget(nullptr);
		}
		return Delay(this, 10, 20);
	}

	if (GetOwningHouse()->IsControlledByHuman()) { // slot 15; 0x50B730
		return -1;
	}
	if (!Type->Deployer || !Type->DeployFire || Type->UndeployDelay > -1) { // +0xEC8, +0x6AC, +0x6C4
		return -1;
	}
	if (Destination != nullptr) { // +0x5A4
		return -1;
	}
	// The difficulty is the Owner field's (+0x21C, +0x184), not slot 15's.
	if (RulesClass::Instance->AIAutoDeployFrameDelay.Items[Owner->AIDifficulty] + CurrentMissionStartTime // +0xE30; +0xC0
		>= Unsorted::CurrentFrame) {
		return -1;
	}
	if (ArchiveTarget != nullptr) { // +0x218
		CoordStruct here;
		GetCoords(&here); // slot 18
		CoordStruct there;
		ArchiveTarget->GetCoords(&there);
		if (CellOf(there.X) != CellOf(here.X) || CellOf(there.Y) != CellOf(here.Y)) {
			return -1;
		}
	}
	if (Type->ImmuneToRadiation) { // +0xD37
		return -1;
	}
	return Begin_Deploy(); // in line in the executable (its copy: 0x522550)
}

// gamemd 0x522550 InfantryClass::Begin_Deploy() (?)
int InfantryClass::Begin_Deploy()
{
	// The executable raises E_POINTER (0x7DC720) for a missing locomotor
	// (+0x674), here and before the stop.
	if constexpr (Fixes::Enabled) {
		// FIX InfantryNullLocomotor, the executable raises a COM error
		// (0x7DC720 with E_POINTER: a C++ exception nothing in the game
		// catches) for a soldier without a locomotor; this counts the
		// soldier as standing.
		if (Locomotor == nullptr) {
			PlayAnim(Sequence::Deploy, false, false);
			return Type->Sequence->Sequences[static_cast<int>(Sequence::Deploy)].CountFrames; // +0x3D0
		}
	}
	if (!Locomotor->Is_Moving()) { // ILocomotion slot 4
		PlayAnim(Sequence::Deploy, false, false); // slot 342
		return Type->Sequence->Sequences[static_cast<int>(Sequence::Deploy)].CountFrames; // +0x6C0, +0xE3C, +0x3D0
	}
	Locomotor->Stop_Moving(); // ILocomotion slot 18
	unknown_bool_6E4 = true;   // +0x6E4
	return Delay(this, 0, 2);
}

// gamemd 0x51F620 InfantryClass::Mission_Guard()
int InfantryClass::Mission_Guard()
{
	int const delay = Guard_Deployer(); // 0x521320
	if (delay == -1) {
		return FootClass::Mission_Guard(); // 0x4D5070
	}
	return delay;
}

// gamemd 0x51F640 InfantryClass::Mission_AreaGuard()
int InfantryClass::Mission_AreaGuard()
{
	int const delay = Guard_Deployer(); // 0x521320
	if (delay == -1) {
		return FootClass::Mission_AreaGuard(); // 0x4D6AA0
	}
	return delay;
}

// gamemd 0x522340 InfantryClass::ApproachTarget(bool)
AbstractClass * InfantryClass::ApproachTarget(bool unknown)
{
	if (Target == nullptr) { // +0x2B4
		return nullptr;
	}
	if (!PlayingDeployed(SequenceAnim)) { // +0x6C4
		return FootClass::ApproachTarget(false); // 0x4D5690; `unknown` is not passed on
	}
	if (GetOwningHouse()->IsControlledByHuman()) { // slot 15; 0x50B730
		return nullptr;
	}
	if (!Type->Deployer || !Type->DeployFire) { // +0x6C0; +0xEC8, +0x6AC
		return nullptr;
	}
	// LIBRARY Delta3 (Phobos 0.3): DeployFireWeapon=-1 chooses by the target.
	int const weaponIndex = Library::Points ? Library::Delta3::Infantry_Weapon(this, Target, Type->DeployFireWeapon) : Type->DeployFireWeapon; // +0x6A8
	bool const inReach = IsCloseEnough(Target, weaponIndex); // slot 234
	WeaponTypeClass const * const weapon = GetWeapon(weaponIndex)->WeaponType; // slot 254
	if (weapon == nullptr || weapon->AreaFire) { // +0x150
		return nullptr;
	}
	// The sequence is read again.
	if (PlayingDeployed(SequenceAnim)) {
		if (!inReach && !unknown) {
			PlayAnim(Sequence::Undeploy, false, false); // slot 342
		}
		return nullptr;
	}
	if (!inReach || unknown) {
		return nullptr;
	}
	// In line in the executable (its copy: 0x522550), the answer unused:
	// Deploy played by a standing soldier, else the locomotor stopped,
	// unknown_bool_6E4 set, the mission control asked and a draw made.
	(void)Begin_Deploy();
	return nullptr;
}
