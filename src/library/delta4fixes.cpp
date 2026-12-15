// Library Delta 4 (Phobos 0.4): some of 0.4's fixes of the game's own
// behaviour and the campaign's MCV redeploying (docs/LIBRARIES.md
// "Delta 4"); delta4.h. Each holds from Delta_Series() 4 on.
//
// - [Basic] MCVRedeploys= (the map) and trigger action 510
//   (510,0,0,<yes/no>,0,0,0,A): in a campaign mission a construction
//   yard may pack up when yes (gamemd: never in a campaign). The action
//   sets [MultiplayerDialogSettings]'s MCVRedeploys outside a campaign.
//   Neither is kept in a saved game (the library has no save block yet).
// - [BuildingType] UndeploysInto.Sellable= (no): a building that is no
//   construction yard is sold (refund, crew) when told to sell with no
//   place given; told where to go (an undeploy order) it still packs up
//   (modelled: the page names no other way to tell the two apart).
// - EVA_StructureSold for a building with UndeploysInto that is sold
//   rather than packed up (gamemd says nothing).
// - No rally point line for a factory packing up.
// - A soldier in water plays WetAttack for SecondaryFire and
//   SecondaryProne too (gamemd: only for FireUp and FireProne).
// - Sensors do not show an ally's building on the radar (gamemd shows
//   a sensed building under fog or shroud whoever owns it).
// - A foot changing hands (mind control, abduction, capture) keeps none
//   of the old owner's orders: its attack-move, waypoint queue and
//   overriding mission go, and Attack, Move, QMove, Enter (grinding,
//   garrisoning, boarding), Capture, Sabotage or AttackMove gives way to
//   Guard at once (gamemd queues Guard, which waits while the foot is
//   not ready for a new mission; modelled on the page's list).
// - Objects outside the map's diamond (CoordinatesLegal) count for
//   neither the starting view nor the AI's base centre.
// - A slave erased by a temporal weapon leaves its master's slave
//   manager (LostSlave) as a slave killed does; gamemd leaves the node
//   pointing at the deleted soldier.
// - A unit or building whose weapon (the one its target draws, else the
//   primary) has DecloakToFire=no may cloak while it targets and reloads
//   (gamemd: no cloaking with a target in reach or the rearm timer on).
// - A parasite that missed and whose last cell is taken comes out on a
//   free cell nearby (its SpeedType and MovementZone; gamemd deletes it).

#include "library/delta4.h"

#include "building/buildingclass.h"
#include "foot/footclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "house/houseclass.h"
#include "infantry/infantryclass.h"
#include "ini/iniclass.h"
#include "map/mapclass.h"
#include "mission/missioncontrolclass.h"
#include "spawn/slavemanagerclass.h"
#include "session/sessionclass.h"
#include "trigger/tactionclass.h"
#include "types/technotypeclass.h"
#include "types/weapontypeclass.h"

#include <unordered_map>

namespace Library {
namespace Delta4 {

namespace {

int campaignRedeploy = -1; // [Basic] MCVRedeploys= or action 510; -1 unset
std::unordered_map<TechnoTypeClass const *, bool> sellable; // UndeploysInto.Sellable=

bool Selling(BuildingClass const * building)
{
	return building->GetCurrentMission() == Mission::Selling || building->QueuedMission == Mission::Selling;
}

} // namespace

bool Campaign_Redeploys()
{
	return In_Series() && SessionClass::Instance.GameMode == 0 && campaignRedeploy == 1;
}

int Undeploy_Answer(BuildingClass const * building)
{
	if (!In_Series() || building == nullptr || building->Type == nullptr || building->Type->UndeploysInto == nullptr) {
		return -1;
	}
	if (!building->Type->ConstructionYard) {
		auto const found = sellable.find(building->Type);
		if (found != sellable.end() && found->second && building->ArchiveTarget == nullptr) {
			return 0;
		}
		return -1;
	}
	if (!Campaign_Redeploys()) {
		return -1;
	}
	return building->ArchiveTarget != nullptr && building->Owner->IsControlledByHuman()
		&& building->MindControlledBy == nullptr;
}

bool Sale_Eva(BuildingClass const * building)
{
	return In_Series() && building != nullptr && building->Type->UndeploysInto != nullptr && !building->CanUndeploy();
}

bool Hide_Rally_Line(BuildingClass const * building)
{
	return In_Series() && building != nullptr && building->Type->UndeploysInto != nullptr && Selling(building);
}

int Wet_Sequence(int sequence)
{
	if (In_Series()
		&& (sequence == static_cast<int>(Sequence::SecondaryFire) || sequence == static_cast<int>(Sequence::SecondaryProne))) {
		return static_cast<int>(Sequence::WetAttack);
	}
	return sequence;
}

bool Sensors_Skip(BuildingClass const * building)
{
	HouseClass * const player = HouseClass::CurrentPlayer;
	return In_Series() && building != nullptr && player != nullptr && building->Owner != nullptr
		&& building->Owner != player && player->IsAlliedWith(building->Owner);
}

int Trigger_Action(TActionClass const * action)
{
	if (!In_Series() || action == nullptr || action->ActionKind != 510) {
		return -1;
	}
	bool const value = action->Param3 != 0;
	campaignRedeploy = value ? 1 : 0;
	if (SessionClass::Instance.GameMode != 0) {
		SessionClass::Instance.Config.MCVRedeploy = value;
	}
	return 1;
}

void Read_Map_Basic(INIClass * map)
{
	campaignRedeploy = -1;
	if (In_Series() && map != nullptr && map->Exists("Basic", "MCVRedeploys")) {
		campaignRedeploy = map->ReadBool("Basic", "MCVRedeploys", false) ? 1 : 0;
	}
}

void Read_Fix_Keys(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr || type->WhatAmI() != AbstractType::BuildingType
		|| !ini->Exists(type->ID, "UndeploysInto.Sellable")) {
		return;
	}
	sellable[type] = ini->ReadBool(type->ID, "UndeploysInto.Sellable", false);
}

void Drop_Orders(FootClass * foot)
{
	if (!In_Series() || foot == nullptr) {
		return;
	}
	foot->ClearMegaMissionData();
	foot->NavQueue.Clear();
	foot->SuspendedMission = Mission::None;
	switch (foot->CurrentMission) {
	case Mission::Attack:
	case Mission::Move:
	case Mission::QMove:
	case Mission::Enter:
	case Mission::Capture:
	case Mission::Sabotage:
	case Mission::AttackMove:
		foot->ForceMission(Mission::Guard);
		break;
	default:
		break;
	}
}

bool Off_Map(ObjectClass const * object)
{
	if (!In_Series() || object == nullptr) {
		return false;
	}
	CellStruct const cell{static_cast<short>(object->Location.X / 256), static_cast<short>(object->Location.Y / 256)};
	return !MapClass::Instance.CoordinatesLegal(cell);
}

void Erased_Slave(TechnoClass * techno)
{
	if (!In_Series() || techno == nullptr || techno->WhatAmI() != AbstractType::Infantry) {
		return;
	}
	TechnoClass * const master = techno->SlaveOwner;
	if (master != nullptr && master->SlaveManager != nullptr) {
		master->SlaveManager->LostSlave(static_cast<InfantryClass *>(techno));
	}
}

bool Parasite_Lands_Nearby(FootClass * parasite)
{
	if (!In_Series() || parasite == nullptr) {
		return false;
	}
	TechnoTypeClass const * const type = parasite->GetTechnoType();
	CellStruct const noPreference{0, 0};
	CellStruct found{0, 0};
	MapClass::Instance.NearByLocation(found, parasite->LastMapCoords, type->SpeedType, -1,
		static_cast<MovementZone>(type->MovementZone), false, 1, 1, false, false, false, true, noPreference, false, false);
	if (found.X == 0 && found.Y == 0) {
		return false;
	}
	CoordStruct where;
	MapClass::Instance.GetCellAt(found)->GetCoords(&where);
	return parasite->Unlimbo(where, static_cast<DirType>(0));
}

bool Cloaked_Fire(TechnoClass const * techno)
{
	if (!In_Series() || techno == nullptr) {
		return false;
	}
	int const index = techno->Target != nullptr ? techno->SelectWeapon(techno->Target) : 0;
	WeaponStruct const * const weapon = const_cast<TechnoClass *>(techno)->GetWeapon(index);
	return weapon != nullptr && weapon->WeaponType != nullptr && !weapon->WeaponType->DecloakToFire;
}

void Reset_Fixes()
{
	campaignRedeploy = -1;
	sellable.clear();
}

} // namespace Delta4
} // namespace Library
