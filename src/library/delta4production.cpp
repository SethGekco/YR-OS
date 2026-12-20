// Library Delta 4 (Phobos 0.4): factory bonuses and build area
// (docs/LIBRARIES.md "Delta 4"); delta4.h.
//
// [BuildingType] FactoryPlant.AllowTypes=, FactoryPlant.DisallowTypes=
// (lists of TechnoTypes): which types a FactoryPlant=yes building's cost
// bonuses reach (Gamma 8's FactoryPlant.Multiplier= still applies after);
// Delta 6 (Phobos 0.5): FactoryPlant.MaxCount= (-1), no more plants of the
// type than that count toward a bonus, the house's first ones in its
// FactoryPlants list (modelled); below 0 no limit.
// ExcludeFromMultipleFactoryBonus= (no): a factory that does not count
// toward [General] MultipleFactory= (modelled: the house's factories of
// the kind less its excluded ones on the map). Adjacent.Allowed=,
// Adjacent.Disallowed= (lists of BuildingTypes): the buildings this one
// may be placed off; NoBuildAreaOnBuildup= (no): yes is no build area
// next to it while it shows its buildup. Delta 6 (Phobos 0.5):
// Adjacent.Disallowed.Prohibit= (no): yes, a building of an
// Adjacent.Disallowed= type within reach forbids the place even when
// another building gives the area; within
// Adjacent.Disallowed.ProhibitDistance= cells (0) when above 0, else
// Adjacent=. Only the buildings that could give the area are asked: the
// house's own, and an ally's under BuildOffAlly (modelled; the page does
// not say whose). The player's placement check
// (DisplayClass::PassesProximityCheck); the computer's own base planning
// is not asked (modelled).
//
// [TechnoType] ForbidParallelAIQueues= (no): yes, and the computer's
// factory (BuildingClass's factory update) does not start that type while
// another of its owner's factories with the same Factory= and Naval= is
// producing, as Delta 3's ForbidParallelAIQueues.* do for a whole kind
// (Ares' AllowParallelAIQueues=no stops them all before this is asked).

#include "library/delta4.h"
#include "library/delta6.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "ini/iniclass.h"
#include "map/mapclass.h"
#include "library/library.h"
#include "mission/missioncontrolclass.h"
#include "platform/stricmp.h"
#include "runtime/fpu.h"
#include "types/technotypeclass.h"

#include <cstring>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace Library {
namespace Delta4 {

namespace {

struct BuildingKeys
{
	std::vector<std::string> PlantAllow;    // FactoryPlant.AllowTypes=
	std::vector<std::string> PlantDisallow; // FactoryPlant.DisallowTypes=
	int PlantMax = -1;                      // FactoryPlant.MaxCount= (Delta 6)
	bool Excluded = false;                  // ExcludeFromMultipleFactoryBonus=
	std::vector<std::string> AdjacentAllow;    // Adjacent.Allowed=
	std::vector<std::string> AdjacentDisallow; // Adjacent.Disallowed=
	bool NoAreaOnBuildup = false;              // NoBuildAreaOnBuildup=
	bool Prohibit = false;                     // Adjacent.Disallowed.Prohibit= (Delta 6)
	int ProhibitDistance = 0;                  // Adjacent.Disallowed.ProhibitDistance= (Delta 6)
};

std::unordered_map<TechnoTypeClass const *, BuildingKeys> buildings;
bool plantLists = false; // a plant with a list
bool exclusions = false; // an excluded factory

BuildingKeys const * Keys_Of(TechnoTypeClass const * type)
{
	if (buildings.empty() || type == nullptr) {
		return nullptr;
	}
	auto const found = buildings.find(type);
	return found != buildings.end() ? &found->second : nullptr;
}

void Read_List(INIClass * ini, char const * section, char const * key, std::vector<std::string> * names)
{
	if (!ini->Exists(section, key)) {
		return;
	}
	char value[0x800];
	ini->ReadString(section, key, "", value, sizeof(value));
	names->clear();
	for (char * piece = std::strtok(value, ","); piece != nullptr; piece = std::strtok(nullptr, ",")) {
		while (*piece == ' ' || *piece == '\t') {
			++piece;
		}
		char * end = piece + std::strlen(piece);
		while (end > piece && (end[-1] == ' ' || end[-1] == '\t')) {
			*--end = '\0';
		}
		if (*piece != '\0' && Platform_Stricmp(piece, "none") != 0) {
			names->push_back(piece);
		}
	}
}

bool Listed(std::vector<std::string> const & names, TechnoTypeClass const * type)
{
	for (std::string const & name : names) {
		if (Platform_Stricmp(name.c_str(), type->ID) == 0) {
			return true;
		}
	}
	return false;
}

// Allowed by a list pair: on the allow list when there is one, and not on
// the deny list.
bool Allowed(std::vector<std::string> const & allow, std::vector<std::string> const & deny, TechnoTypeClass const * type)
{
	if (!allow.empty() && !Listed(allow, type)) {
		return false;
	}
	return !Listed(deny, type);
}

// A plant's bonus for `type`'s kind (HouseClass::GetFactoryPlantCostMultiplier's
// choice).
float Plant_Bonus_Of(BuildingTypeClass const * plant, TechnoTypeClass const * type)
{
	switch (type->WhatAmI()) {
	case AbstractType::AircraftType:
		return plant->AircraftCostBonus;
	case AbstractType::InfantryType:
		return plant->InfantryCostBonus;
	case AbstractType::UnitType:
		return plant->UnitsCostBonus;
	case AbstractType::BuildingType:
		return static_cast<BuildingTypeClass const *>(type)->BuildCat == 5 ? plant->DefensesCostBonus
																			: plant->BuildingsCostBonus;
	default:
		return 1.0f;
	}
}

// The factory counter a kind falls in (HouseClass's FactoryCounter).
int Factory_Kind(int kind)
{
	switch (kind) {
	case 1:
	case 0x28:
		return 1;
	case 2:
	case 3:
		return 2;
	case 6:
	case 7:
		return 6;
	case 0xF:
	case 0x10:
		return 0xF;
	default:
		return 0;
	}
}

} // namespace

double Plant_Cost(HouseClass const * house, TechnoTypeClass const * type)
{
	if (!In_Series() || !plantLists) {
		return house->GetFactoryPlantCostMultiplier(type);
	}
	if (type->WhatAmI() != AbstractType::AircraftType && type->WhatAmI() != AbstractType::InfantryType
		&& type->WhatAmI() != AbstractType::UnitType && type->WhatAmI() != AbstractType::BuildingType) {
		return 1.0;
	}
	// The products stored as floats, as CalculateCostMultipliers does.
	float multiplier = 1.0f;
	std::unordered_map<TechnoTypeClass const *, int> counted; // FactoryPlant.MaxCount= (Delta 6)
	for (int index = 0; index < house->FactoryPlants.Count; ++index) {
		BuildingClass const * const plant = house->FactoryPlants.Items[index];
		if (plant == nullptr || plant->Type == nullptr) {
			continue;
		}
		BuildingKeys const * const keys = Keys_Of(plant->Type);
		if (keys != nullptr && !Allowed(keys->PlantAllow, keys->PlantDisallow, type)) {
			continue;
		}
		if (keys != nullptr && keys->PlantMax >= 0 && counted[plant->Type]++ >= keys->PlantMax) {
			continue;
		}
		multiplier = FPU::Chop_To_Float(FPU::Chop_Multiply(Plant_Bonus_Of(plant->Type, type), multiplier));
	}
	return static_cast<double>(multiplier);
}

int Factory_Count(HouseClass const * house, int kind, bool naval)
{
	int const stock = house->GetFactoryCount(static_cast<AbstractType>(kind), naval);
	if (!In_Series() || !exclusions) {
		return stock;
	}
	int const want = Factory_Kind(kind);
	int excluded = 0;
	for (int index = 0; index < house->Buildings.Count; ++index) {
		BuildingClass const * const building = house->Buildings.Items[index];
		if (building == nullptr || building->InLimbo || building->Type == nullptr) {
			continue;
		}
		BuildingKeys const * const keys = Keys_Of(building->Type);
		if (keys == nullptr || !keys->Excluded || Factory_Kind(static_cast<int>(building->Type->Factory)) != want) {
			continue;
		}
		if (want == 1 && building->Type->Naval != naval) {
			continue;
		}
		++excluded;
	}
	return stock > excluded ? stock - excluded : 0;
}

bool Gives_Build_Area(BuildingTypeClass const * placing, ObjectClass const * neighbour)
{
	if (!In_Series() || buildings.empty() || placing == nullptr || neighbour == nullptr
		|| neighbour->WhatAmI() != AbstractType::Building) {
		return true;
	}
	BuildingClass const * const building = static_cast<BuildingClass const *>(neighbour);
	BuildingKeys const * const theirs = Keys_Of(building->Type);
	if (theirs != nullptr && theirs->NoAreaOnBuildup && building->GetCurrentMission() == Mission::Construction) {
		return false;
	}
	BuildingKeys const * const mine = Keys_Of(placing);
	return mine == nullptr || Allowed(mine->AdjacentAllow, mine->AdjacentDisallow, building->Type);
}

bool Prohibits_Placement(BuildingTypeClass const * placing, int houseIndex, CellStruct const * center)
{
	if (Delta_Series() < 6 || buildings.empty() || placing == nullptr || center == nullptr || houseIndex < 0
		|| houseIndex >= HouseClass::ArrayCount) {
		return false;
	}
	BuildingKeys const * const mine = Keys_Of(placing);
	if (mine == nullptr || !mine->Prohibit || mine->AdjacentDisallow.empty()) {
		return false;
	}
	HouseClass * const house = HouseClass::ArrayItems[houseIndex];
	// The proximity check's geometry, with the prohibiting distance.
	int const reach = (mine->ProhibitDistance > 0 ? mine->ProhibitDistance : placing->Adjacent) + 1;
	int const width = placing->GetFoundationWidth();
	int const height = placing->GetFoundationHeight(false);
	for (int x = center->X - reach; x < center->X + width + reach; ++x) {
		for (int y = center->Y - reach; y < center->Y + height + reach; ++y) {
			CellStruct const cell{static_cast<short>(x), static_cast<short>(y)};
			if (cell.X >= center->X && cell.X < center->X + width && cell.Y >= center->Y && cell.Y < center->Y + height) {
				continue;
			}
			ObjectClass const * const neighbour = MapClass::Instance.GetCellAt(cell)->GetBuilding();
			if (neighbour == nullptr) {
				continue;
			}
			HouseClass const * const owner = neighbour->GetOwningHouse();
			bool const counts = owner == house || (Unsorted::BuildOffAlly && owner != nullptr && owner->IsAlliedWith(house));
			ObjectTypeClass const * const kind = neighbour->GetType();
			if (counts && kind != nullptr && Listed(mine->AdjacentDisallow, static_cast<TechnoTypeClass const *>(kind))) {
				return true;
			}
		}
	}
	return false;
}

void Read_Building_Keys(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr || type->WhatAmI() != AbstractType::BuildingType) {
		return;
	}
	char const * const section = type->ID;
	static char const * const names[] = {"FactoryPlant.AllowTypes", "FactoryPlant.DisallowTypes",
		"ExcludeFromMultipleFactoryBonus", "Adjacent.Allowed", "Adjacent.Disallowed", "NoBuildAreaOnBuildup"};
	bool any = buildings.count(type) != 0 || Delta6::Given(ini, section, "FactoryPlant.MaxCount")
		|| Delta6::Given(ini, section, "Adjacent.Disallowed.Prohibit")
		|| Delta6::Given(ini, section, "Adjacent.Disallowed.ProhibitDistance");
	for (char const * name : names) {
		any = any || ini->Exists(section, name);
	}
	if (!any) {
		return;
	}
	BuildingKeys & keys = buildings[type];
	Read_List(ini, section, "FactoryPlant.AllowTypes", &keys.PlantAllow);
	Read_List(ini, section, "FactoryPlant.DisallowTypes", &keys.PlantDisallow);
	if (Delta_Series() >= 6) {
		// LIBRARY Delta6 (Phobos 0.5).
		keys.PlantMax = ini->ReadInteger(section, "FactoryPlant.MaxCount", keys.PlantMax);
		keys.Prohibit = ini->ReadBool(section, "Adjacent.Disallowed.Prohibit", keys.Prohibit);
		keys.ProhibitDistance = ini->ReadInteger(section, "Adjacent.Disallowed.ProhibitDistance", keys.ProhibitDistance);
	}
	keys.Excluded = ini->ReadBool(section, "ExcludeFromMultipleFactoryBonus", keys.Excluded);
	Read_List(ini, section, "Adjacent.Allowed", &keys.AdjacentAllow);
	Read_List(ini, section, "Adjacent.Disallowed", &keys.AdjacentDisallow);
	keys.NoAreaOnBuildup = ini->ReadBool(section, "NoBuildAreaOnBuildup", keys.NoAreaOnBuildup);
	plantLists = false;
	exclusions = false;
	for (auto const & entry : buildings) {
		plantLists = plantLists || !entry.second.PlantAllow.empty() || !entry.second.PlantDisallow.empty()
			|| entry.second.PlantMax >= 0;
		exclusions = exclusions || entry.second.Excluded;
	}
}

namespace {

std::unordered_set<TechnoTypeClass const *> forbidParallel; // ForbidParallelAIQueues=yes

} // namespace

void Read_Parallel_Keys(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr || !ini->Exists(type->ID, "ForbidParallelAIQueues")) {
		return;
	}
	if (ini->ReadBool(type->ID, "ForbidParallelAIQueues", false)) {
		forbidParallel.insert(type);
	} else {
		forbidParallel.erase(type);
	}
}

bool Parallel_Type_Forbidden(BuildingClass const * factory, TechnoTypeClass const * type)
{
	if (!In_Series() || forbidParallel.empty() || factory == nullptr || type == nullptr || factory->Owner == nullptr
		|| factory->Type == nullptr || forbidParallel.count(type) == 0) {
		return false;
	}
	HouseClass const * const house = factory->Owner;
	for (int i = 0; i < house->Buildings.Count; ++i) {
		BuildingClass const * const other = house->Buildings.Items[i];
		if (other == nullptr || other == factory || other->Factory == nullptr || other->Type == nullptr) {
			continue;
		}
		if (other->Type->Factory == factory->Type->Factory && other->Type->Naval == factory->Type->Naval) {
			return true;
		}
	}
	return false;
}

void Reset_Production()
{
	forbidParallel.clear();
	buildings.clear();
	plantLists = false;
	exclusions = false;
}

} // namespace Delta4
} // namespace Library
