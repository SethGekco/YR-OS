// Library Delta 6 (Phobos 0.5): warheads that sell or pack up the
// buildings they hit; delta6.h.
//
// - A warhead's BuildingSell= (no): a building its effects reach (Delta 2's
//   Detonated, through Delta 4's Effects_Reach) is sold, if it has a
//   build-up image and gamemd's CanBeSold lets it; BuildingSell.
//   IgnoreUnsellable= (no): yes, only the build-up image is asked.
// - BuildingUndeploy= (no): one with UndeploysInto= packs up instead, on
//   its own cell. BuildingSell= goes first when both apply.
// The selling mission is queued as the sell order queues it (without the
// order's click); a sold UndeploysInto= building is told no cell, so it
// sells rather than packs up (BuildingClass::Mission_Selling).
//
// Phobos 0.6, "Allowed repair and sell mode to be always toggleable instead
// of relying on the presence of Insignificant=no buildings": the sell and
// repair modes (DisplayClass::SetSellMode, SetRepairMode, from the sidebar's
// buttons and the keys) turn on only while the player's house counts a
// building (HouseClass::OwnedBuildings, which leaves Insignificant= and
// DontScore= ones out). From Delta 6 Modes_Always lets them turn on
// whatever the count; the power mode keeps gamemd's test.
// BuildingUndeploy.Leave= (the low-threat cells) is not built: the unit
// stays on the building's cell.

#include "library/delta6.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "types/warheadtypeclass.h"

#include <unordered_map>

namespace Library {
namespace Delta6 {

namespace {

struct SellKeys
{
	bool Sell = false;            // BuildingSell=
	bool IgnoreUnsellable = false; // BuildingSell.IgnoreUnsellable=
	bool Undeploy = false;        // BuildingUndeploy=
};

std::unordered_map<WarheadTypeClass const *, SellKeys> sells;

} // namespace

void Read_Sell_Warhead(WarheadTypeClass * warhead, INIClass * ini)
{
	if (!In_Series() || warhead == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = warhead->ID;
	if (sells.count(warhead) == 0 && !ini->Exists(section, "BuildingSell")
		&& !ini->Exists(section, "BuildingSell.IgnoreUnsellable") && !ini->Exists(section, "BuildingUndeploy")) {
		return;
	}
	SellKeys & keys = sells[warhead];
	keys.Sell = ini->ReadBool(section, "BuildingSell", keys.Sell);
	keys.IgnoreUnsellable = ini->ReadBool(section, "BuildingSell.IgnoreUnsellable", keys.IgnoreUnsellable);
	keys.Undeploy = ini->ReadBool(section, "BuildingUndeploy", keys.Undeploy);
	if (!keys.Sell && !keys.Undeploy) {
		sells.erase(warhead);
	}
}

bool Sells_Buildings(WarheadTypeClass const * warhead)
{
	return !sells.empty() && In_Series() && sells.count(warhead) != 0;
}

void Building_Hit(WarheadTypeClass const * warhead, TechnoClass * techno)
{
	if (!Sells_Buildings(warhead) || techno == nullptr || techno->WhatAmI() != AbstractType::Building) {
		return;
	}
	SellKeys const & keys = sells.find(warhead)->second;
	BuildingClass * const building = static_cast<BuildingClass *>(techno);
	Mission const mission = building->GetCurrentMission();
	if (mission == Mission::Selling || mission == Mission::Construction || building->QueuedMission == Mission::Selling) {
		return;
	}
	bool const sells = keys.Sell && building->HasBuildUp && (keys.IgnoreUnsellable || building->CanBeSold());
	bool const packs = !sells && keys.Undeploy && building->Type->UndeploysInto != nullptr;
	if (!sells && !packs) {
		return;
	}
	if (building->Type->UndeploysInto != nullptr) {
		// The selling mission packs up a building with a cell to go to.
		building->SetArchiveTarget(sells ? nullptr : building->GetCell());
	}
	building->QueueMission(Mission::Selling, false);
	building->NextMission();
}

bool Modes_Always()
{
	return In_Series();
}

void Reset_Sell()
{
	sells.clear();
}

} // namespace Delta6
} // namespace Library
