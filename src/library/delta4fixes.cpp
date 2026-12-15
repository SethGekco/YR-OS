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

#include "library/delta4.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "house/houseclass.h"
#include "infantry/infantryclass.h"
#include "ini/iniclass.h"
#include "session/sessionclass.h"
#include "trigger/tactionclass.h"
#include "types/technotypeclass.h"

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

void Reset_Fixes()
{
	campaignRedeploy = -1;
	sellable.clear();
}

} // namespace Delta4
} // namespace Library
