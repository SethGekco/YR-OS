// InfantryClass::Mission_Guard and Mission_AreaGuard with the deployer
// logic they share, and ApproachTarget (wave 20b, lower range), read in
// the disassembly of 0x51F620, 0x51F640, 0x521320 and 0x522340.
#include "infantry/infantryclass.h"

#include "cell/cellclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "locomotion/locomotionclass.h"
#include "map/mapclass.h"
#include "mission/missioncontrolclass.h"
#include "radsite/radsiteclass.h"
#include "rules/rulesclass.h"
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
		if (!Type->ImmuneToRadiation) { // +0xD37
			vt_entry_428(); // slot 266
			return Delay(this, 0, 2);
		}
		CellStruct cell;
		RadSiteClass * const site = MapClass::Instance.GetCellAt(*GetMapCoords(&cell))->GetRadSite(); // slot 110; 0x5657A0; 0x487C80
		// Deliberate change: the executable reads a missing weapon type's
		// RadLevel (+0x158) through a null pointer; here the level is 0.
		WeaponTypeClass const * const weapon = GetWeapon(1)->WeaponType; // slot 254
		int const third = weapon != nullptr ? weapon->RadLevel / 3 : 0; // +0x158; toward zero
		if (site == nullptr || site->GetRadLevel() < third) { // 0x65B510
			SetTarget(MapClass::Instance.GetCellAt(*GetMapCoords(&cell))); // slot 110; 0x5657A0; slot 242
			if (GetFireError(Target, 1, true) == 0) { // +0x2B4; slot 240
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
	// Deliberate change: the executable raises E_POINTER (0x7DC720) for a
	// missing locomotor (+0x674); here the soldier counts as standing.
	if (Locomotor == nullptr || !Locomotor->Is_Moving()) { // ILocomotion slot 4
		PlayAnim(Sequence::Deploy, false, false);
		return Type->Sequence->Sequences[static_cast<int>(Sequence::Deploy)].CountFrames; // +0x3D0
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
	int const weaponIndex = Type->DeployFireWeapon; // +0x6A8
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
	// Deliberate change: the executable raises E_POINTER (0x7DC720) for a
	// missing locomotor (+0x674); here the soldier counts as standing.
	if (Locomotor == nullptr || !Locomotor->Is_Moving()) { // ILocomotion slot 4
		PlayAnim(Sequence::Deploy, false, false);
		return nullptr;
	}
	Locomotor->Stop_Moving(); // ILocomotion slot 18
	unknown_bool_6E4 = true;   // +0x6E4
	// The mission control is asked (0x5B3A00) and a draw made (0x65C7E0),
	// neither used.
	(void)GetMissionControl();
	(void)ScenarioClass::Instance->Random.RandomRanged(0, 2);
	return nullptr;
}
