#include "library/gamma6.h"

#include "building/buildingclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "library/library.h"
#include "session/sessionclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"

#include <unordered_map>

// Not game functions: library Gamma 6, Ares 0.6's tech structures that
// return to neutral (new/techstructures; gamma6.h).

namespace Library {
namespace Gamma6 {

namespace {

bool ReturnStructures = false;                                  // [General] ReturnStructures=
std::unordered_map<ObjectTypeClass const *, bool> Returnable;   // [BuildingType] Returnable=
std::unordered_map<TechnoClass const *, HouseClass *> FirstOwner; // the MultiplayPassive house it left first

} // namespace

void Read_Return_Keys(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr || type->WhatAmI() != AbstractType::BuildingType) {
		return;
	}
	ObjectTypeClass const * const object = type;
	if (ini == CCINIClass::INI_Rules) {
		Returnable.erase(object);
	}
	if (!ini->Exists(type->ID, "Returnable")) {
		return;
	}
	auto const found = Returnable.find(object);
	bool const before = found != Returnable.end() ? found->second : ReturnStructures;
	Returnable[object] = ini->ReadBool(type->ID, "Returnable", before);
}

void Read_Return_General(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	if (ini == CCINIClass::INI_Rules) {
		ReturnStructures = false;
	}
	ReturnStructures = ini->ReadBool("General", "ReturnStructures", ReturnStructures);
}

void Note_Owner(TechnoClass const * building, HouseClass const * from)
{
	if (!In_Series() || building == nullptr || from == nullptr || from->Type == nullptr
		|| !from->Type->MultiplayPassive) { // +0x34; +0x1A6
		return;
	}
	if (FirstOwner.find(building) == FirstOwner.end()) {
		FirstOwner[building] = const_cast<HouseClass *>(from);
	}
}

bool Return_Building(TechnoClass * techno, HouseClass const * defeated)
{
	if (!In_Series() || techno == nullptr || techno->WhatAmI() != AbstractType::Building
		|| SessionClass::Instance.GameMode == 0 || FirstOwner.empty()) {
		return false;
	}
	auto const found = FirstOwner.find(techno);
	if (found == FirstOwner.end() || found->second == nullptr || found->second == defeated
		|| found->second == techno->Owner) {
		return false;
	}
	ObjectTypeClass const * const type = techno->GetTechnoType();
	auto const given = Returnable.find(type);
	bool const returnable = given != Returnable.end() ? given->second : ReturnStructures;
	if (!returnable) {
		return false;
	}
	// Its occupants are the defeated house's and die with it.
	BuildingClass * const building = static_cast<BuildingClass *>(techno);
	if (building->GetOccupantCount() > 0) {
		building->KillOccupants(nullptr);
	}
	techno->SetOwningHouse(found->second, false);
	return true;
}

void Forget_Techno(TechnoClass const * techno)
{
	if (!FirstOwner.empty()) {
		FirstOwner.erase(techno);
	}
}

void Reset_Return()
{
	ReturnStructures = false;
	Returnable.clear();
	FirstOwner.clear();
}

} // namespace Gamma6
} // namespace Library
