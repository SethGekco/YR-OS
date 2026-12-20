// Library Gamma 7 (Ares 0.A): [TechnoType] InitialPayload.Types=,
// InitialPayload.Nums= (new/initialpayload); gamma7.h.

#include "library/gamma7.h"

#include "aircraft/aircraftclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "foot/footclass.h"
#include "house/houseclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/iniclass.h"
#include "library/gamma12a.h"
#include "library/delta6.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdlib>
#include <string>
#include <unordered_map>
#include <unordered_set>

namespace Library {
namespace Gamma7 {

namespace {

struct PayloadKeys
{
	std::vector<std::string> Types; // InitialPayload.Types=
	std::vector<int> Nums;          // InitialPayload.Nums=
};

std::unordered_map<TechnoTypeClass const *, PayloadKeys> Payloads;
std::unordered_set<int> Filled; // the UniqueIDs already given theirs

// A list's entries, blanks trimmed.
std::vector<std::string> Entries(char const * value)
{
	std::vector<std::string> entries;
	std::string entry;
	for (char const * at = value;; ++at) {
		if (*at == ',' || *at == '\0') {
			std::size_t start = entry.find_first_not_of(" \t");
			std::size_t const end = entry.find_last_not_of(" \t");
			if (start != std::string::npos) {
				entries.push_back(entry.substr(start, end - start + 1));
			}
			entry.clear();
			if (*at == '\0') {
				break;
			}
		} else {
			entry += *at;
		}
	}
	return entries;
}

// An infantry or vehicle type by name (no building or aircraft type).
TechnoTypeClass * Payload_Type(std::string const & name)
{
	int const infantry = InfantryTypeClass::FindIndex(name.c_str());
	if (infantry != -1) {
		return InfantryTypeClass::Array.Items[infantry];
	}
	int const unit = UnitTypeClass::FindIndex(name.c_str());
	if (unit != -1) {
		return UnitTypeClass::Array.Items[unit];
	}
	return nullptr;
}

} // namespace

void Read_Payload_Keys(TechnoTypeClass const * type, INIClass * ini)
{
	// Gamma 12A (Antares) and Delta 6 (Phobos 0.5): infantry transports too.
	if (!In_Series() || type == nullptr || ini == nullptr
		|| (type->WhatAmI() == AbstractType::InfantryType && !Gamma12A::Payload_Infantry() && !Delta6::In_Series())) {
		return;
	}
	char const * const section = type->ID;
	char value[0x800];
	if (ini->Exists(section, "InitialPayload.Types")) {
		ini->ReadString(section, "InitialPayload.Types", "", value, sizeof(value));
		Payloads[type].Types = Entries(value);
	}
	if (ini->Exists(section, "InitialPayload.Nums")) {
		ini->ReadString(section, "InitialPayload.Nums", "", value, sizeof(value));
		std::vector<int> nums;
		for (std::string const & entry : Entries(value)) {
			nums.push_back(std::atoi(entry.c_str()));
		}
		Payloads[type].Nums = nums;
	}
}

std::vector<TechnoTypeClass *> Payload_Plan(TechnoClass const * techno)
{
	std::vector<TechnoTypeClass *> plan;
	if (!In_Series() || techno == nullptr || Payloads.empty()) {
		return plan;
	}
	TechnoTypeClass const * const type = techno->GetTechnoType();
	auto const found = Payloads.find(type);
	if (found == Payloads.end() || found->second.Types.empty()) {
		return plan;
	}
	// The room: occupants up to MaxNumberOccupants, else passengers up to
	// Passengers; buildings take infantry only, and only occupiable or
	// absorbing ones.
	bool infantryOnly = false;
	int room = 0;
	AbstractType const kind = techno->WhatAmI();
	if (kind == AbstractType::Building) {
		BuildingClass const * const building = static_cast<BuildingClass const *>(techno);
		infantryOnly = true;
		if (building->Type->CanBeOccupied) {
			room = building->Type->MaxNumberOccupants - building->Occupants.Count;
		} else if (building->Type->InfantryAbsorb) {
			room = type->Passengers - techno->Passengers.NumPassengers;
		}
	} else if (kind == AbstractType::Unit || kind == AbstractType::Aircraft
			   || (kind == AbstractType::Infantry && (Gamma12A::Payload_Infantry() || Delta6::In_Series()))) {
		room = type->Passengers - techno->Passengers.NumPassengers;
	}
	PayloadKeys const & keys = found->second;
	for (std::size_t i = 0; i < keys.Types.size() && room > 0; ++i) {
		TechnoTypeClass * const entry = Payload_Type(keys.Types[i]);
		// No type with a payload of its own (it could go on forever).
		if (entry == nullptr || (infantryOnly && entry->WhatAmI() != AbstractType::InfantryType)
			|| Payloads.count(entry) != 0) {
			continue;
		}
		int count = 1;
		if (!keys.Nums.empty()) {
			count = i < keys.Nums.size() ? keys.Nums[i] : keys.Nums.back();
		}
		for (int n = 0; n < count && room > 0; ++n, --room) {
			plan.push_back(entry);
		}
	}
	return plan;
}

void Fill_Payload(TechnoClass * techno)
{
	if (!In_Series() || techno == nullptr || Payloads.count(techno->GetTechnoType()) == 0
		|| !Filled.insert(techno->UniqueID).second) {
		return;
	}
	std::vector<TechnoTypeClass *> const plan = Payload_Plan(techno);
	if (plan.empty()) {
		return;
	}
	bool const isBuilding = techno->WhatAmI() == AbstractType::Building;
	BuildingClass * const building = isBuilding ? static_cast<BuildingClass *>(techno) : nullptr;
	bool occupied = false;
	for (TechnoTypeClass * entry : plan) {
		ObjectClass * const made = entry->CreateObject(techno->Owner);
		if (made == nullptr) {
			continue;
		}
		FootClass * const foot = static_cast<FootClass *>(made);
		if (building != nullptr) {
			InfantryClass * const soldier = static_cast<InfantryClass *>(foot);
			if (building->Type->CanBeOccupied) {
				building->Occupants.AddItem(soldier);
				occupied = true;
				continue;
			}
			// As an infantry walks into a Bio Reactor (no sound).
			soldier->Absorbed = true;
			if (building->IsAbsorbAllowed() && soldier->CountedAsOwnedSpecial) {
				--soldier->Owner->OwnedInfantry;
				soldier->CountedAsOwnedSpecial = false;
			}
			if (building->Type->ExtraPowerBonus > 0) {
				building->Owner->RecheckPower = true;
			}
			building->Passengers.AddPassenger(soldier);
			continue;
		}
		// As a passenger boards (no sound); a Gunner= transport takes its
		// first one as its gunner.
		techno->Passengers.AddPassenger(foot);
		foot->Transporter = techno;
		// Gamma 12A (Antares): it may fire from an OpenTopped= carrier.
		Gamma12A::Payload_Boarded(techno, foot);
		if (techno->WhatAmI() == AbstractType::Aircraft) {
			static_cast<AircraftClass *>(techno)->HasPassengers = true;
		} else if (techno->GetTechnoType()->Gunner && techno->Passengers.NumPassengers == 1) {
			static_cast<FootClass *>(techno)->ReceiveGunner(foot);
		}
	}
	if (occupied) {
		building->UpdateThreatInCell(building->GetCell());
		building->Mark(MarkType::Change);
	}
}

void Reset_Payload()
{
	Payloads.clear();
	Filled.clear();
}

} // namespace Gamma7
} // namespace Library
