// Not game functions: library Gamma 2 (Ares 0.2), reverse engineering:
// [BuildingType] ReverseEngineersVictims=, SpyEffect.UndoReverseEngineer=;
// [InfantryOrVehicle] CanBeReversed= (docs/LIBRARIES.md, "Gamma 2"; see
// gamma2.h).
#include "library/gamma2.h"

#include "audio/voxclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "house/houseclass.h"
#include "ini/iniclass.h"
#include "library/gamma11.h"
#include "library/gamma12.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"

#include <algorithm>
#include <unordered_map>
#include <vector>

namespace Library {
namespace Gamma2 {

namespace {

struct ReverserKeys
{
	bool Reverses = false; // ReverseEngineersVictims=
	bool Undo = false;     // SpyEffect.UndoReverseEngineer=
};

struct Reversed
{
	TechnoTypeClass const * Type;
	int Building; // the reversing building's UniqueID
};

std::unordered_map<BuildingTypeClass const *, ReverserKeys> Reversers;
std::unordered_map<TechnoTypeClass const *, bool> Reversible; // CanBeReversed=, when given
std::unordered_map<HouseClass const *, std::vector<Reversed>> Known;

ReverserKeys const * Keys_Of(BuildingTypeClass const * type)
{
	auto const found = Reversers.find(type);
	return found != Reversers.end() ? &found->second : nullptr;
}

void Say(char const * name)
{
	VoxClass::Play(name, -1, -1);
}

// The house learns the victim's type (its ReversedAs=) when it could not
// build it, `building` the UniqueID it is undone by (-1: none); the type
// put in, or null when nothing was learned.
TechnoTypeClass * Teach(HouseClass * house, TechnoClass * victim, int building)
{
	TechnoTypeClass * type = victim->GetTechnoType();
	if (type == nullptr) {
		return nullptr;
	}
	AbstractType const kind = type->WhatAmI();
	if (kind != AbstractType::InfantryType && kind != AbstractType::UnitType) {
		return nullptr;
	}
	auto const reversible = Reversible.find(type);
	if (reversible != Reversible.end() && !reversible->second) {
		return nullptr;
	}
	TechnoTypeClass * const original = type;
	// Gamma 11 (Ares 2.0): ReversedAs=.
	type = Gamma11::Reversed_As(type);
	// Only what the house could not build.
	if (Reverse_Engineered(house, type) || house->CanBuild(type, false, false) != CanBuildResult::Unbuildable) {
		return nullptr;
	}
	Known[house].push_back(Reversed{type, building});
	house->RecheckTechTree = true;
	if (house->IsControlledByCurrentPlayer()) {
		Say(kind == AbstractType::InfantryType ? "EVA_ReverseEngineeredInfantry" : "EVA_ReverseEngineeredVehicle");
		Say("EVA_NewTechnologyAcquired");
	}
	return original;
}

} // namespace

void Read_Reverse_Keys(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = type->ID;
	AbstractType const kind = type->WhatAmI();
	if (kind == AbstractType::BuildingType) {
		if (ini->Exists(section, "ReverseEngineersVictims") || ini->Exists(section, "SpyEffect.UndoReverseEngineer")) {
			ReverserKeys & keys = Reversers[static_cast<BuildingTypeClass const *>(type)];
			keys.Reverses = ini->ReadBool(section, "ReverseEngineersVictims", keys.Reverses);
			keys.Undo = ini->ReadBool(section, "SpyEffect.UndoReverseEngineer", keys.Undo);
		}
		return;
	}
	if ((kind == AbstractType::InfantryType || kind == AbstractType::UnitType) && ini->Exists(section, "CanBeReversed")) {
		auto const found = Reversible.find(type);
		Reversible[type] = ini->ReadBool(section, "CanBeReversed", found == Reversible.end() || found->second);
	}
}

bool Reverse_Engineered(HouseClass const * house, TechnoTypeClass const * type)
{
	if (!In_Series() || Known.empty() || house == nullptr || type == nullptr) {
		return false;
	}
	auto const found = Known.find(house);
	if (found == Known.end()) {
		return false;
	}
	for (Reversed const & entry : found->second) {
		if (entry.Type == type) {
			return true;
		}
	}
	return false;
}

void Reverse_Engineer(BuildingClass * building, TechnoClass * victim)
{
	if (!In_Series() || Reversers.empty() || building == nullptr || victim == nullptr || building->Type == nullptr
		|| building->Owner == nullptr || !building->Type->Grinding) {
		return;
	}
	ReverserKeys const * const keys = Keys_Of(building->Type);
	if (keys == nullptr || !keys->Reverses) {
		return;
	}
	TechnoTypeClass const * const original = Teach(building->Owner, victim, building->UniqueID);
	if (original == nullptr) {
		return;
	}
	// Gamma 12 (Ares 3.0): trigger events 80 (the type put in) and 79.
	Gamma12::Raise_Reversed(building, original);
}

bool Reverse_Engineer_By(HouseClass * house, TechnoClass * victim)
{
	return In_Series() && house != nullptr && victim != nullptr && Teach(house, victim, -1) != nullptr;
}

void Undo_Reverse_Engineer(BuildingClass * building, HouseClass * spyHouse, bool evented)
{
	if (!In_Series() || Known.empty() || building == nullptr || building->Type == nullptr || building->Owner == nullptr
		|| building->Owner == spyHouse) {
		return;
	}
	ReverserKeys const * const keys = Keys_Of(building->Type);
	if (keys == nullptr || !keys->Undo) {
		return;
	}
	auto const found = Known.find(building->Owner);
	if (found == Known.end()) {
		return;
	}
	std::vector<Reversed> & list = found->second;
	int const id = building->UniqueID;
	auto const end = std::remove_if(list.begin(), list.end(), [id](Reversed const & entry) { return entry.Building == id; });
	if (end == list.end()) {
		return;
	}
	list.erase(end, list.end());
	building->Owner->RecheckTechTree = true;
	if (building->Owner->IsControlledByCurrentPlayer() && evented) {
		Say("EVA_TechnologyStolen");
	}
}

void Reset_Reverse()
{
	Reversers.clear();
	Reversible.clear();
	Known.clear();
}

} // namespace Gamma2
} // namespace Library
