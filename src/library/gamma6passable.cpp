// Library Gamma 6 (Ares 0.7): [BuildingType] IsPassable=, buildings
// vehicles and infantry drive and walk over (Gamma6::Is_Passable in
// gamma6.h).

#include "library/gamma6.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "ini/iniclass.h"
#include "object/objectclass.h"
#include "types/technotypeclass.h"

#include <unordered_set>

namespace Library {
namespace Gamma6 {

namespace {

std::unordered_set<TechnoTypeClass const *> Passables; // building types with IsPassable=yes

} // namespace

void Read_Passable_Keys(TechnoTypeClass const * type, INIClass * ini)
{
	if (type == nullptr || ini == nullptr || type->WhatAmI() != AbstractType::BuildingType || !In_Series()) {
		return;
	}
	if (ini->ReadBool(type->ID, "IsPassable", Passables.count(type) != 0)) {
		Passables.insert(type);
	} else {
		Passables.erase(type);
	}
}

bool Is_Passable(ObjectClass const * object)
{
	if (Passables.empty() || !In_Series() || object == nullptr || object->WhatAmI() != AbstractType::Building) {
		return false;
	}
	return Passables.count(static_cast<BuildingClass const *>(object)->Type) != 0;
}

void Reset_Passable()
{
	Passables.clear();
}

} // namespace Gamma6
} // namespace Library
