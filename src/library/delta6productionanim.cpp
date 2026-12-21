// Library Delta 6 (Phobos 0.5): "ProductionAnim is now available for
// Factory=InfantryType as well as non-ConstructionYard=true
// Factory=BuildingType buildings"; delta6.h.
//
// gamemd plays a building's ProductionAnim= (the damaged one at yellow
// health or below) for a construction yard when a building it made is put
// down (BuildingClass::ReceiveCommand's RequestEndProduction), a war
// factory when its door opens and a refinery as it takes a load. From
// Delta 6 any Factory=BuildingType building plays it on that placement as
// a construction yard does (Builds_Production_Anim), and a
// Factory=InfantryType one as each soldier it trained walks out
// (BuildingClass::KickOutUnit; Infantry_Production_Anim), its IdleAnim=
// stopped for it as gamemd stops it for the others.
//
// Modelled: the barracks' animation is asked for once the soldier is out
// on the map, for each one (a running one goes on from its frame, as
// PlayAnim hands it on), and the cloning vats' copies play none.

#include "library/delta6.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "rules/rulesclass.h"

namespace Library {
namespace Delta6 {

bool Builds_Production_Anim(BuildingClass const * building)
{
	return In_Series() && building != nullptr && building->Type->Factory == AbstractType::BuildingType;
}

void Infantry_Production_Anim(BuildingClass * building)
{
	if (!In_Series() || building == nullptr || building->Type->Factory != AbstractType::InfantryType) {
		return;
	}
	bool const damaged = !(building->GetHealthPercentage() > RulesClass::Instance->ConditionYellow);
	BuildingTypeClass::BuildingAnimData const & data =
		building->Type->BuildingAnim[static_cast<int>(BuildingAnimSlot::Production)];
	char const * const name = damaged ? data.Damaged : data.Anim;
	if (name[0] == '\0') {
		return;
	}
	building->DestroyNthAnim(BuildingAnimSlot::Idle);
	building->PlayAnim(name, BuildingAnimSlot::Production, damaged, false, 0);
}

} // namespace Delta6
} // namespace Library
