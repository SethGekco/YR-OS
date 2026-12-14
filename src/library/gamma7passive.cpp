// Library Gamma 7 (Ares 0.A): [TechnoType] CanPassiveAquire.Guard=,
// CanPassiveAquire.Cloak= (new/canpassiveaquire; the spelling kept);
// gamma7.h.

#include "library/gamma7.h"

#include "house/houseclass.h"
#include "ini/iniclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"

#include <unordered_map>

namespace Library {
namespace Gamma7 {

namespace {

struct PassiveKeys
{
	bool Guard = true; // CanPassiveAquire.Guard=
	bool Cloak = true; // CanPassiveAquire.Cloak=
};

std::unordered_map<TechnoTypeClass const *, PassiveKeys> Passive;

int const CLOAK = 6; // the cloak ability (technotypeclass.h)

} // namespace

void Read_Passive_Keys(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr || type->WhatAmI() == AbstractType::BuildingType) {
		return;
	}
	char const * const section = type->ID;
	if (!ini->Exists(section, "CanPassiveAquire.Guard") && !ini->Exists(section, "CanPassiveAquire.Cloak")) {
		return;
	}
	PassiveKeys & keys = Passive[type];
	keys.Guard = ini->ReadBool(section, "CanPassiveAquire.Guard", keys.Guard);
	keys.Cloak = ini->ReadBool(section, "CanPassiveAquire.Cloak", keys.Cloak);
}

bool Holds_Fire(TechnoClass const * techno)
{
	if (!In_Series() || techno == nullptr || Passive.empty() || techno->WhatAmI() == AbstractType::Building
		|| techno->Owner == nullptr || !techno->Owner->IsControlledByHuman()
		|| techno->GetCurrentMission() != Mission::Guard) {
		return false;
	}
	auto const found = Passive.find(techno->GetTechnoType());
	if (found == Passive.end()) {
		return false;
	}
	if (!found->second.Guard) {
		return true;
	}
	// Cloakable: the type's, a crate's or a rank's cloak (not a cloak
	// generator's, not whether it is cloaked now).
	bool const cloakable = techno->GetTechnoType()->Cloakable || techno->Cloakable || techno->HasAbility(CLOAK);
	return !found->second.Cloak && cloakable;
}

void Reset_Passive()
{
	Passive.clear();
}

} // namespace Gamma7
} // namespace Library
