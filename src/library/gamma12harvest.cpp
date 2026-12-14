// Library Gamma 12 (Ares 3.0): the harvesters' and Slave Miners' scan
// keys (Harvester.LongScan=, .ShortScan=, .TooFarDistance=,
// .ScanCorrection=, .KickDelay=; new/harvesters) and selling units at
// docks (UnitSell=, Unsellable=, [General] UnitsUnsellable=;
// new/sellunits, bugfixes/type1/sellingunitondockstructures); gamma12.h.

#include "library/gamma12.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "foot/footclass.h"
#include "game/globals.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "library/library.h"
#include "locomotion/locomotionclass.h"
#include "map/mapclass.h"
#include "rules/rulesclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"

#include <climits>
#include <unordered_map>

namespace Library {
namespace Gamma12 {

namespace {

int const Unset = INT_MIN;

struct HarvestKeys
{
	int LongScan = Unset;       // Harvester.LongScan= (cells)
	int ShortScan = Unset;      // Harvester.ShortScan= (cells)
	int TooFar = Unset;         // Harvester.TooFarDistance= (cells)
	int Correction = Unset;     // Harvester.ScanCorrection= (cells)
	int KickDelay = Unset;      // Harvester.KickDelay= (frames, -1 never)
	int UnitSell = -1;          // [BuildingType] UnitSell= (-1: UnitRepair=)
	int Unsellable = -1;        // [TechnoType] Unsellable= on a unit (-1: UnitsUnsellable=)
};
std::unordered_map<TechnoTypeClass const *, HarvestKeys> Harvests;
bool UnitsUnsellable = false; // [General] UnitsUnsellable=

HarvestKeys const * Keys_Of(TechnoClass const * techno)
{
	if (Harvests.empty() || techno == nullptr) {
		return nullptr;
	}
	TechnoTypeClass const * const type = techno->GetTechnoType();
	auto const found = Harvests.find(type);
	return found != Harvests.end() ? &found->second : nullptr;
}

int Or(int key, int known)
{
	return key != Unset ? key : known;
}

} // namespace

void Read_Harvest_Keys(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = type->ID;
	// UnitSell= a building's, Unsellable= a vehicle's or aircraft's (a
	// building's Unsellable= is gamemd's own).
	bool const building = type->WhatAmI() == AbstractType::BuildingType;
	static char const * const names[] = {"Harvester.LongScan", "Harvester.ShortScan", "Harvester.TooFarDistance",
		"Harvester.ScanCorrection", "Harvester.KickDelay"};
	bool any = ini->Exists(section, building ? "UnitSell" : "Unsellable");
	for (char const * name : names) {
		any = any || ini->Exists(section, name);
	}
	if (!any) {
		return;
	}
	HarvestKeys & keys = Harvests[type];
	keys.LongScan = ini->ReadInteger(section, "Harvester.LongScan", keys.LongScan);
	keys.ShortScan = ini->ReadInteger(section, "Harvester.ShortScan", keys.ShortScan);
	keys.TooFar = ini->ReadInteger(section, "Harvester.TooFarDistance", keys.TooFar);
	keys.Correction = ini->ReadInteger(section, "Harvester.ScanCorrection", keys.Correction);
	keys.KickDelay = ini->ReadInteger(section, "Harvester.KickDelay", keys.KickDelay);
	if (building && ini->Exists(section, "UnitSell")) {
		keys.UnitSell = ini->ReadBool(section, "UnitSell", false) ? 1 : 0;
	}
	if (!building && ini->Exists(section, "Unsellable")) {
		keys.Unsellable = ini->ReadBool(section, "Unsellable", false) ? 1 : 0;
	}
}

void Read_Harvest_General(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	if (ini == CCINIClass::INI_Rules) {
		UnitsUnsellable = false;
	}
	UnitsUnsellable = ini->ReadBool("General", "UnitsUnsellable", UnitsUnsellable);
}

int Long_Scan(TechnoClass const * techno, int cells)
{
	if (!In_Series()) {
		return cells;
	}
	HarvestKeys const * const keys = Keys_Of(techno);
	return keys != nullptr ? Or(keys->LongScan, cells) : cells;
}

int Short_Scan(TechnoClass const * techno, int cells)
{
	if (!In_Series()) {
		return cells;
	}
	HarvestKeys const * const keys = Keys_Of(techno);
	return keys != nullptr ? Or(keys->ShortScan, cells) : cells;
}

int Too_Far(TechnoClass const * techno, int cells)
{
	if (!In_Series() || techno == nullptr || techno->WhatAmI() != AbstractType::Unit) {
		return cells;
	}
	HarvestKeys const * const keys = Keys_Of(techno);
	return keys != nullptr ? Or(keys->TooFar, cells) : cells;
}

int Scan_Correction(TechnoClass const * owner, int cells)
{
	if (!In_Series() || owner == nullptr || owner->WhatAmI() != AbstractType::Building) {
		return cells;
	}
	HarvestKeys const * const keys = Keys_Of(owner);
	return keys != nullptr ? Or(keys->Correction, cells) : cells;
}

bool Kick_Due(TechnoClass const * owner, int since)
{
	int delay = RulesClass::Instance->SlaveMinerKickFrameDelay;
	if (In_Series() && owner != nullptr && owner->WhatAmI() == AbstractType::Unit) {
		HarvestKeys const * const keys = Keys_Of(owner);
		if (keys != nullptr && keys->KickDelay != Unset) {
			if (keys->KickDelay < 0) {
				return false; // -1: never of itself
			}
			delay = keys->KickDelay;
		}
	}
	return delay + since < Unsorted::CurrentFrame;
}

int Docked_Sellable(FootClass const * foot)
{
	if (!In_Series() || foot == nullptr) {
		return -1;
	}
	AbstractType const kind = foot->WhatAmI();
	if (kind != AbstractType::Unit && kind != AbstractType::Aircraft) {
		return 0;
	}
	TechnoClass * const link = const_cast<FootClass *>(foot)->GetNthLink(0);
	if (link == nullptr || link->WhatAmI() != AbstractType::Building) {
		return 0;
	}
	BuildingClass const * const dock = static_cast<BuildingClass const *>(link);
	HarvestKeys const * const dockKeys = Keys_Of(dock);
	bool const sells = dockKeys != nullptr && dockKeys->UnitSell != -1 ? dockKeys->UnitSell == 1 : dock->Type->UnitRepair;
	if (!sells) {
		return 0;
	}
	HarvestKeys const * const keys = Keys_Of(foot);
	bool const unsellable = keys != nullptr && keys->Unsellable != -1 ? keys->Unsellable == 1 : UnitsUnsellable;
	if (unsellable) {
		return 0;
	}
	// Docked: standing still on one of the dock's cells.
	if (foot->Locomotor != nullptr && foot->Locomotor->Is_Moving()) {
		return 0;
	}
	CoordStruct here = foot->Location;
	CellClass const * const cell = MapClass::Instance.GetTargetCell(Point2D{here.X, here.Y});
	return cell != nullptr && cell->GetBuilding() == dock ? 1 : 0;
}

void Reset_Harvests()
{
	Harvests.clear();
	UnitsUnsellable = false;
}

} // namespace Gamma12
} // namespace Library
