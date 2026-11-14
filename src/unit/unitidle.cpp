#include "unit/unitclass.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "house/houseclass.h"
#include "map/mapclass.h"
#include "mission/missioncontrolclass.h"
#include "rules/rulesclass.h"
#include "types/technotypeclass.h"
#include "unittype/unittypeclass.h"

// gamemd 0x738970 UnitClass::EnterIdleMode(bool, bool)
bool UnitClass::EnterIdleMode(bool initial, bool unused)
{
	bool const result = FootClass::EnterIdleMode(initial, unused); // 0x4D82B0
	if (HaveMegaMission()) { // slot 299
		return result;
	}
	if (GetCurrentMission() == Mission::Wait) { // slot 97
		return result;
	}
	if (LocomotorTarget != nullptr) { // +0x2AC
		ReleaseLocomotor(true); // 0x70FEE0
	}
	if (GetCurrentMission() == Mission::Move && Destination == nullptr) { // +0x5A4
		CellStruct cell;
		GetMapCoords(&cell); // slot 110
		if (Location.X == cell.X * 256 + 0x80 && Location.Y == cell.Y * 256 + 0x80 && Location.Z == 0) { // +0x9C
			SendToFirstLink(RadioCommand::NotifyUnlink); // slot 157
		}
	}
	NextNavigation(); // 0x4DA030

	Mission mission = Mission::Guard;
	if (Destination != nullptr) {
		mission = Mission::Move;
	} else if (Type->Harvester || Type->Weeder) { // +0x6C4; +0xE0E, +0xE0F
		if (HasAnyLink()) { // 0x65AE30
			return result;
		}
		mission = Mission::Harvest;
		if (GetCurrentMission() == Mission::Harvest || QueuedMission == Mission::Harvest) { // +0xB4
			return result;
		}
		if (!initial && Owner->IsControlledByHuman()) { // +0x21C; 0x50B730
			// Not on its own ore: Tiberium for a Harvester, Weeds for a
			// Weeder.
			LandType const ore = Type->Harvester ? LandType::Tiberium : LandType::Weeds;
			if (MapClass::Instance.GetTargetCell(Point2D{Location.X, Location.Y})->Land != ore) { // 0x565730; +0xEC
				mission = Mission::Guard;
			}
		}
		SetTarget(nullptr);              // slot 242
		SetDestination(nullptr, true);   // slot 288
	} else if (!IsArmed()) { // slot 171
		if (Spawned && Type->Passengers > 0 && Passengers.FirstPassenger != nullptr && Team == nullptr) { // +0x3D4; +0x5E0; +0x118; +0x5D4
			mission = Mission::Unload;
		} else {
			if (IsDeploying) { // +0x68C
				return result;
			}
			if (CurrentMission == Mission::Unload && Type->DeploysInto != nullptr) { // +0xAC; +0x404
				return result;
			}
			if (CurrentMission == Mission::Area_Guard) {
				return result;
			}
			mission = Mission::Guard;
			SetTarget(nullptr);
			SetDestination(nullptr, true);
		}
	} else {
		if (GetCurrentMission() == Mission::Guard || GetCurrentMission() == Mission::Area_Guard) {
			return result;
		}
		if (GetCurrentMission() != Mission::None) {
			if (GetMissionControl()->Paralyzed || GetMissionControl()->Zombie) { // 0x5B3A00; +0x07, +0x05
				return result;
			}
		}
		// Area_Guard for a clever enough owner (IQLevel2 against Rules'
		// IQGuardArea), or one with ability 0x10 or a DefaultToGuardArea
		// type; not for a team member, a slave or a slaver, nor in a
		// bunker.
		bool const clever = Owner->IQLevel2 >= RulesClass::Instance->IQGuardArea // +0x24C; 0x8871E0 +0x1440
			|| HasAbility(0x10) || Type->DefaultToGuardArea; // 0x70D0D0; +0xD39
		if (clever && Team == nullptr && SlaveOwner == nullptr && SlaveManager == nullptr // +0x2DC, +0x2D8
			&& BunkerLinkedItem == nullptr) { // +0x2E4
			mission = Mission::Area_Guard;
		}
	}

	TechnoClass * const link = GetNthLink(0); // 0x65AD30
	if (CurrentMission == Mission::Enter && link != nullptr && link->WhatAmI() == AbstractType::Building // slot 11
		&& static_cast<BuildingClass *>(link)->Type->Bunker) { // +0x520; +0x16AB
		if (GetCell()->GetBuilding() != link) { // slot 111; 0x47C520
			return result;
		}
	}
	if (CurrentMission != Mission::Patrol && CurrentMission != Mission::Area_Guard && CurrentMission != Mission::Unload
		&& CurrentMission != Mission::Eaten) {
		QueueMission(mission, false); // slot 122
	}
	return result;
}
