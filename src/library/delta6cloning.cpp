// Library Delta 6 (Phobos 0.5): whether a cloning vat needs power;
// delta6.h.
//
// [BuildingType] Cloning.Powered= (yes): a Cloning=yes building that is
// not online (BuildingClass::IsPowerOnline: low power, EMP, no power of
// its own) makes no copy, as Ares 2.0's vats; =no clones whatever the
// power, as gamemd's. Asked for each vat of gamemd's loop (BuildingClass::
// KickOutUnit, a barracks' soldier) and of Gamma 2's (Ares' Cloned).

#include "library/delta6.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "ini/iniclass.h"
#include "types/technotypeclass.h"

#include <unordered_map>

namespace Library {
namespace Delta6 {

namespace {

std::unordered_map<TechnoTypeClass const *, bool> powered; // Cloning.Powered=

} // namespace

void Read_Cloning_Techno(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr || !ini->Exists(type->ID, "Cloning.Powered")) {
		return;
	}
	auto const found = powered.find(type);
	powered[type] = ini->ReadBool(type->ID, "Cloning.Powered", found != powered.end() ? found->second : true);
}

bool Vat_Clones(BuildingClass const * vat)
{
	if (!In_Series() || vat == nullptr || vat->Type == nullptr) {
		return true;
	}
	auto const found = powered.find(vat->Type);
	bool const needs = found != powered.end() ? found->second : true;
	return !needs || vat->IsPowerOnline();
}

void Reset_Cloning()
{
	powered.clear();
}

} // namespace Delta6
} // namespace Library
