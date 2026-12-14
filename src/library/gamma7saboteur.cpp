// Library Gamma 7 (Ares 0.A): [InfantryType] Saboteur=, [BuildingType]
// ImmuneToSaboteurs= (new/saboteur); gamma7.h.

#include "library/gamma7.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/iniclass.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"

#include <unordered_map>
#include <unordered_set>

namespace Library {
namespace Gamma7 {

namespace {

std::unordered_set<TechnoTypeClass const *> Saboteurs;                // Saboteur=yes
std::unordered_map<BuildingTypeClass const *, bool> ImmuneToSaboteurs; // as given

bool Is_Saboteur(InfantryClass const * soldier)
{
	return soldier != nullptr && soldier->Type != nullptr && soldier->Type->Infiltrate
		&& Saboteurs.count(soldier->Type) != 0;
}

// ImmuneToSaboteurs=: by default yes for CanC4=no, and for an occupiable
// building nobody can build (TechLevel=-1).
bool Immune(BuildingTypeClass const * type)
{
	auto const found = ImmuneToSaboteurs.find(type);
	if (found != ImmuneToSaboteurs.end()) {
		return found->second;
	}
	return !type->CanC4 || (type->TechLevel == -1 && type->CanBeOccupied);
}

} // namespace

void Read_Saboteur_Keys(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	AbstractType const kind = type->WhatAmI();
	if (kind == AbstractType::InfantryType && ini->Exists(type->ID, "Saboteur")) {
		if (ini->ReadBool(type->ID, "Saboteur", false)) {
			Saboteurs.insert(type);
		} else {
			Saboteurs.erase(type);
		}
	}
	if (kind == AbstractType::BuildingType && ini->Exists(type->ID, "ImmuneToSaboteurs")) {
		ImmuneToSaboteurs[static_cast<BuildingTypeClass const *>(type)] = ini->ReadBool(type->ID, "ImmuneToSaboteurs", false);
	}
}

bool May_Sabotage(InfantryClass const * soldier, BuildingClass const * building)
{
	return In_Series() && Is_Saboteur(soldier) && building != nullptr && building->Type != nullptr
		&& soldier->Owner != nullptr && !soldier->Owner->IsAlliedWith(building) && !Immune(building->Type);
}

bool Infiltrator_Target(InfantryClass const * soldier, BuildingClass const * building)
{
	if (In_Series() && Is_Saboteur(soldier)) {
		return May_Sabotage(soldier, building);
	}
	return !soldier->Type->Agent && building != nullptr && building->Type->Capturable;
}

bool Sabotage(InfantryClass * soldier, BuildingClass * building)
{
	if (!May_Sabotage(soldier, building)) {
		return false;
	}
	// As a C4 charge is set (a running fuse is kept), then the saboteur is
	// gone.
	if (!building->C4Applied && building->GetCurrentMission() != Mission::Selling && !building->IsIronCurtained()) {
		double const delay = RulesClass::Instance->C4Delay;
		building->C4Applied = true;
		building->Flash(FPU::Ftol(FPU::Chop_Multiply(FPU::Chop_Multiply(delay, 900.0), 0.5)));
		building->C4AppliedBy = soldier;
		building->C4Timer.StartTime = Unsorted::CurrentFrame;
		building->C4Timer.TimeLeft = FPU::Ftol(FPU::Chop_Multiply(delay, 900.0));
	}
	return true;
}

void Reset_Saboteurs()
{
	Saboteurs.clear();
	ImmuneToSaboteurs.clear();
}

} // namespace Gamma7
} // namespace Library
