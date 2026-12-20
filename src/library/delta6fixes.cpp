// Library Delta 6 (Phobos 0.5): small vanilla fixes that need a question
// of their own; delta6.h.
//
// No_Threat (TechnoClass::GetThreatValue): a NeedsEngineer= building
// owned by a MultiplayPassive= house poses no threat, whatever its
// ThreatPosed=. Modelled: asked where gamemd reads the type's
// ThreatPosed=; a garrisoned or bunker building keeps gamemd's value.

#include "library/delta6.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"

namespace Library {
namespace Delta6 {

bool No_Threat(TechnoClass const * techno)
{
	if (!In_Series() || techno == nullptr || techno->WhatAmI() != AbstractType::Building) {
		return false;
	}
	BuildingClass const * const building = static_cast<BuildingClass const *>(techno);
	return building->Type != nullptr && building->Type->NeedsEngineer && techno->Owner != nullptr
		&& techno->Owner->Type != nullptr && techno->Owner->Type->MultiplayPassive;
}

} // namespace Delta6
} // namespace Library
