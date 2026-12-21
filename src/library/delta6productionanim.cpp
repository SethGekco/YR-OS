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
//
// "Allowed (Pre)ProductionAnim animations to use Powered &
// PoweredLight/Effect/Special keys": gamemd reads the four power flags of
// every building animation but these two (BuildingTypeClass's art); from
// Delta 6 artmd.ini ProductionAnimPowered=, ProductionAnimPoweredLight=,
// ProductionAnimPoweredEffect=, ProductionAnimPoweredSpecial= and the
// PreProductionAnim ones are read as the others are (only when the
// animation is named, as ReadAnim does), so gamemd's power-down and
// power-up (BuildingClass::PowerDownAnims and its pair, PlayAnim) treat
// them as they treat ActiveAnim.

#include "library/delta6.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "ini/iniclass.h"
#include "rules/rulesclass.h"

#include <cstdio>

namespace Library {
namespace Delta6 {

void Read_Production_Art(BuildingTypeClass * type, INIClass * art, char const * image)
{
	if (!In_Series() || type == nullptr || art == nullptr || image == nullptr) {
		return;
	}
	struct Slot
	{
		char const * Name;
		BuildingAnimSlot Index;
	};
	static Slot const slots[] = {{"ProductionAnim", BuildingAnimSlot::Production},
		{"PreProductionAnim", BuildingAnimSlot::PreProduction}};
	for (Slot const & slot : slots) {
		BuildingTypeClass::BuildingAnimData & anim = type->BuildingAnim[static_cast<int>(slot.Index)];
		if (anim.Anim[0] == '\0' && anim.Damaged[0] == '\0' && anim.Garrisoned[0] == '\0') {
			continue;
		}
		char key[0x40];
		std::snprintf(key, sizeof key, "%sPowered", slot.Name);
		anim.Powered = art->ReadBool(image, key, anim.Powered);
		std::snprintf(key, sizeof key, "%sPoweredLight", slot.Name);
		anim.PoweredLight = art->ReadBool(image, key, anim.PoweredLight);
		std::snprintf(key, sizeof key, "%sPoweredEffect", slot.Name);
		anim.PoweredEffect = art->ReadBool(image, key, anim.PoweredEffect);
		std::snprintf(key, sizeof key, "%sPoweredSpecial", slot.Name);
		anim.PoweredSpecial = art->ReadBool(image, key, anim.PoweredSpecial);
	}
}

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
