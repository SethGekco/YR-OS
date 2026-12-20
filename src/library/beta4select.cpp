// Library Beta 4 to Beta 6: NPatch Extended's selection fixes (15 spawned
// aircraft, 24 units still in their factory, 46 dying infantry and
// crashing units); beta4.h.

#include "library/beta4.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "infantry/infantryclass.h"
#include "techno/technoclass.h"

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

} // namespace Beta4
} // namespace Library
