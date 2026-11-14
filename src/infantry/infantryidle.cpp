// InfantryClass::EnterIdleMode and Mission_Unload (wave 16b, lower
// range), read in the disassembly of 0x51CBA0 and 0x51F6E0.
#include "infantry/infantryclass.h"

#include "house/houseclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "map/mapclass.h"
#include "mission/missioncontrolclass.h"
#include "rules/rulesclass.h"
#include "types/weapontypeclass.h"

namespace {

// The veteran ability index of GUARD_AREA (types/technotypeclass.h lists
// them in order).
constexpr int GUARD_AREA = 16;

} // namespace

// gamemd 0x51CBA0 InfantryClass::EnterIdleMode(bool, bool)
bool InfantryClass::EnterIdleMode(bool initial, bool followPath)
{
	bool const result = FootClass::EnterIdleMode(initial, followPath); // 0x4D82B0
	if (HaveMegaMission()) { // slot 299
		return result;
	}
	if (GetCurrentMission() == Mission::Wait) { // slot 97
		return result;
	}

	// The current mission is asked again for each comparison (slot 97).
	Mission mission;
	if (Target != nullptr) { // +0x2B4
		mission = Mission::Attack;
		if (GetCurrentMission() == Mission::Sabotage) {
			mission = Mission::Sabotage;
		}
		if (GetCurrentMission() == Mission::Capture) {
			mission = Mission::Capture;
		}
	} else {
		NextNavigation(); // 0x4DA030
		if (Destination != nullptr) { // +0x5A4
			mission = Mission::Move;
			if (GetCurrentMission() == Mission::Capture) {
				mission = Mission::Capture;
			}
			if (GetCurrentMission() == Mission::Sabotage) {
				mission = Mission::Sabotage;
			}
		} else {
			if (GetCurrentMission() == Mission::Guard || GetCurrentMission() == Mission::Area_Guard) {
				return false;
			}
			if (GetCurrentMission() != Mission::None) {
				if (GetMissionControl()->Zombie || GetMissionControl()->Paralyzed) { // 0x5B3A00; +0x05, +0x07
					return false;
				}
			}
			if (!Owner->IsControlledByHuman() && Team == nullptr) { // +0x21C; 0x50B730; +0x5D4
				if (Owner->IQLevel2 < RulesClass::Instance->IQGuardArea && CurrentMission != Mission::Area_Guard) { // +0x24C; +0x1440; +0xAC
					mission = Mission::Guard;
				} else if (SlaveOwner != nullptr) { // +0x2DC
					mission = Mission::Guard;
				} else if (!IsArmed() && !Type->Engineer && !Type->VehicleThief) { // slot 171; +0x6C0, +0xEC3, +0xEC6
					mission = Mission::Guard;
				} else {
					mission = Mission::Area_Guard;
				}
			} else if (CurrentMission == Mission::Area_Guard) {
				mission = Mission::Area_Guard;
			} else if ((HasAbility(GUARD_AREA) || Type->DefaultToGuardArea) && Team == nullptr) { // 0x70D0D0; +0xD39
				mission = Mission::Area_Guard;
			} else {
				mission = Mission::Guard;
			}
		}
	}

	// (The original also skips a mission of None, which no path above
	// picks.)
	if (CurrentMission != Mission::Patrol && CurrentMission != Mission::Area_Guard && mission != Mission::None) { // +0xAC
		QueueMission(mission, false); // slot 122
	}
	return result;
}

// gamemd 0x51F6E0 InfantryClass::Mission_Unload()
int InfantryClass::Mission_Unload()
{
	if (!Type->Deployer) { // +0x6C0, +0xEC8
		return FootClass::Mission_Unload(); // 0x4DA2B0
	}
	int delay = -1;
	Sequence const playing = SequenceAnim; // +0x6C4
	if (playing == Sequence::Deploy || playing == Sequence::Deployed || playing == Sequence::DeployedFire
		|| playing == Sequence::DeployedIdle) {
		if (Type->UndeployDelay <= -1) { // +0x6C4 of the type
			PlayAnim(Sequence::Undeploy, true, false); // slot 342
		}
	} else {
		PlayAnim(Sequence::Deploy, true, false);
		WeaponStruct * const weapon = GetDeployWeapon(); // slot 252
		if (IsWeaponSlotFilled(weapon) && weapon->WeaponType->AreaFire) { // 0x70E240; +0x150
			if (IsTypeNamed("DESO")) { // 0x5F3E50; the string at 0x82557C
				delay = Type->Sequence->Sequences[static_cast<int>(Sequence::Deploy)].CountFrames + 1; // +0xE3C, +0x3D0
			} else {
				CellStruct cell;
				SetTarget(MapClass::Instance.GetCellAt(*GetMapCoords(&cell))); // slot 110; 0x5657A0; slot 242
			}
		}
		if (Type->UndeployDelay > -1) {
			delay = Type->UndeployDelay;
		}
	}
	ForceMission(Mission::Guard); // slot 124
	SetDestination(nullptr, true); // slot 288
	if (delay > -1) {
		return delay;
	}
	return FootClass::Mission_Unload(); // 0x4DA2B0
}

// gamemd 0x5216C0 InfantryClass::GetImage() const
// (A jump thunk to FootClass's body, 0x4DED70.)
SHPStruct * InfantryClass::GetImage() const
{
	return FootClass::GetImage();
}
