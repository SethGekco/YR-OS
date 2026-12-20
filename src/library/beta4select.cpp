// Library Beta 4 to Beta 6: NPatch Extended's selection fixes (15 spawned
// aircraft, 24 units still in their factory, 46 dying infantry and
// crashing units, 78 type select on buildings); beta4.h.

#include "library/beta4.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "infantry/infantryclass.h"
#include "techno/technoclass.h"

#include <cstring>

namespace Library {
namespace Beta4 {

bool Unselectable(TechnoClass const * techno)
{
	if (!Line() || techno == nullptr) {
		return false;
	}
	AbstractType const kind = techno->WhatAmI();
	// Fix 15: a spawned aircraft (it would fly off and crash).
	if (Fix(15) && kind == AbstractType::Aircraft && techno->SpawnOwner != nullptr) {
		return true;
	}
	// Fix 46 (and #171's crashing helicopters): dying or crashing.
	if (Fix(46)) {
		if (techno->IsCrashing) {
			return true;
		}
		if (kind == AbstractType::Infantry && static_cast<InfantryClass const *>(techno)->IsDying()) {
			return true;
		}
	}
	// Fix 24: a unit still in the factory that made it (in its radio
	// contact on one of its cells).
	if (Fix(24) && kind == AbstractType::Unit && !techno->InLimbo) {
		CellClass const * const cell = techno->GetCell();
		BuildingClass const * const building = cell != nullptr ? static_cast<BuildingClass const *>(cell->GetBuilding())
															   : nullptr;
		if (building != nullptr && building->Type != nullptr && building->Type->Factory != AbstractType::None
			&& building->ContainsLink(techno)) {
			return true;
		}
	}
	return false;
}

namespace {

// Fix 78's group of a building type: 1 a war factory of any side (not a
// shipyard), 2 a barracks or a cloning vat, 3 a shipyard; 0 none (only
// its own type).
int Factory_Group(BuildingTypeClass const * type)
{
	if (type == nullptr) {
		return 0;
	}
	if (type->Cloning) {
		return 2;
	}
	if (type->Factory == AbstractType::UnitType) {
		return type->Naval ? 3 : 1;
	}
	return type->Factory == AbstractType::InfantryType ? 2 : 0;
}

BuildingTypeClass const * Named_Building_Type(char const * name)
{
	for (int i = 0; i < BuildingTypeClass::Array.Count; ++i) {
		BuildingTypeClass const * const type = BuildingTypeClass::Array.Items[i];
		if (type != nullptr && std::strcmp(type->ID, name) == 0) {
			return type;
		}
	}
	return nullptr;
}

} // namespace

bool Type_Selects_Building(TechnoClass const * techno, char const * name)
{
	if (!Fix(78) || techno == nullptr || name == nullptr || techno->WhatAmI() != AbstractType::Building) {
		return false;
	}
	BuildingClass const * const building = static_cast<BuildingClass const *>(techno);
	if (building->Type == nullptr || !building->TechnoClass::CanBeSelectedNow()) {
		return false;
	}
	if (std::strcmp(building->Type->ID, name) == 0) {
		return true;
	}
	int const group = Factory_Group(building->Type);
	return group != 0 && Factory_Group(Named_Building_Type(name)) == group;
}

} // namespace Beta4
} // namespace Library
