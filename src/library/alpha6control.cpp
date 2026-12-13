#include "library/alpha6.h"

#include "aircraft/aircraftclass.h"
#include "aircrafttype/aircrafttypeclass.h"
#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "capture/capturemanagerclass.h"
#include "game/initialvalues.h"
#include "house/houseclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/iniclass.h"
#include "library/library.h"
#include "rules/rulesclass.h"
#include "runtime/gamenew.h"
#include "runtime/vectorclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "types/warheadtypeclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

#include <cstring>

// Not game functions: library Alpha 6's permanent mind control and new
// upgrade system (alpha6.h).

namespace Library {
namespace Alpha6 {

namespace {

bool In_Series()
{
	return Alpha_Series() >= 6;
}

// A warhead's IsPermaControlled=, by its ID.
struct WarheadKeys
{
	char ID[0x18 + 1] = "";
	bool PermaControlled = false;
};

DynamicVectorClass<WarheadKeys *> Warheads;

WarheadKeys * Warhead_Keys_Of(char const * id)
{
	for (int index = 0; index < Warheads.Count; ++index) {
		if (std::strcmp(Warheads.Items[index]->ID, id) == 0) {
			return Warheads.Items[index];
		}
	}
	return nullptr;
}

// Set by Arm_Perma for the capture that follows (one only).
bool Armed = false;

// A techno type's UseNewUpgradeSystem= and NextStage=, by its ID.
struct UpgradeKeys
{
	char ID[0x18 + 1] = "";
	bool Use = false;
	char Next[0x18 + 1] = "";
};

DynamicVectorClass<UpgradeKeys *> Upgrades;

UpgradeKeys * Upgrade_Keys_Of(char const * id)
{
	for (int index = 0; index < Upgrades.Count; ++index) {
		if (std::strcmp(Upgrades.Items[index]->ID, id) == 0) {
			return Upgrades.Items[index];
		}
	}
	return nullptr;
}

// The type named `name` of the same kind as `type`, or none.
TechnoTypeClass * Same_Kind(TechnoTypeClass const * type, char const * name)
{
	switch (type->WhatAmI()) {
	case AbstractType::UnitType: {
		int const index = UnitTypeClass::FindIndex(name);
		return index >= 0 ? UnitTypeClass::Array.Items[index] : nullptr;
	}
	case AbstractType::InfantryType: {
		int const index = InfantryTypeClass::FindIndex(name);
		return index >= 0 ? InfantryTypeClass::Array.Items[index] : nullptr;
	}
	case AbstractType::AircraftType: {
		int const index = AircraftTypeClass::FindIndex(name);
		return index >= 0 ? AircraftTypeClass::Array.Items[index] : nullptr;
	}
	case AbstractType::BuildingType: {
		int const index = BuildingTypeClass::FindIndex(name);
		return index >= 0 ? BuildingTypeClass::Array.Items[index] : nullptr;
	}
	default:
		return nullptr;
	}
}

// Points `techno` at `next` (a type of its own kind).
void Set_Type(TechnoClass * techno, TechnoTypeClass * next)
{
	switch (techno->WhatAmI()) {
	case AbstractType::Unit:
		static_cast<UnitClass *>(techno)->Type = static_cast<UnitTypeClass *>(next);
		break;
	case AbstractType::Infantry:
		static_cast<InfantryClass *>(techno)->Type = static_cast<InfantryTypeClass *>(next);
		break;
	case AbstractType::Aircraft:
		static_cast<AircraftClass *>(techno)->Type = static_cast<AircraftTypeClass *>(next);
		break;
	case AbstractType::Building:
		static_cast<BuildingClass *>(techno)->Type = static_cast<BuildingTypeClass *>(next);
		break;
	default:
		break;
	}
}

} // namespace

void Read_Warhead_Type(WarheadTypeClass const * warhead, INIClass * ini)
{
	char value[0x20];
	if (ini->ReadString(warhead->ID, "IsPermaControlled", "", value, sizeof(value)) == 0) {
		return;
	}
	WarheadKeys * keys = Warhead_Keys_Of(warhead->ID);
	if (keys == nullptr) {
		keys = new WarheadKeys;
		std::strncpy(keys->ID, warhead->ID, sizeof(keys->ID) - 1);
		Warheads.AddItem(keys);
	}
	keys->PermaControlled = ini->ReadBool(warhead->ID, "IsPermaControlled", keys->PermaControlled);
}

void Arm_Perma(WarheadTypeClass const * warhead)
{
	WarheadKeys const * const keys = In_Series() && warhead != nullptr && warhead->MindControl
		? Warhead_Keys_Of(warhead->ID)
		: nullptr;
	Armed = keys != nullptr && keys->PermaControlled;
}

bool Perma_Armed()
{
	return Armed;
}

bool Perma_Capture(CaptureManagerClass * manager, AbstractClass * target)
{
	Armed = false;
	if (target == nullptr) {
		return false;
	}
	TechnoClass * const techno = (target->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) != 0
		? static_cast<TechnoClass *>(target)
		: nullptr;
	if (!manager->CanCapture(techno)) {
		return false;
	}
	return Perma_Take(manager, techno);
}

bool Perma_Take(CaptureManagerClass * manager, TechnoClass * techno)
{
	if (!techno->SetOwningHouse(manager->Owner->GetOwningHouse(), true)) {
		return false;
	}
	// As the Psychic Dominator's catch: no node, no controller.
	techno->MindControlledByAUnit = true;
	Mission const mission = techno->CurrentMission;
	bool const deploying = techno->WhatAmI() == AbstractType::Unit
		&& static_cast<UnitClass *>(techno)->Type->IsSimpleDeployer && mission == Mission::Unload;
	if (!deploying && mission != Mission::Selling && mission != Mission::Construction) {
		techno->Guard();
	}
	manager->DecideUnitFate(techno);
	// The ring as CaptureUnit places it, of PermaControlledAnimationType.
	AnimTypeClass * const ringType = RulesClass::Instance->PermaControlledAnimationType;
	if (ringType == nullptr) {
		return true;
	}
	BuildingClass * building = nullptr;
	CoordStruct where{};
	techno->GetCoords(&where);
	if (techno->WhatAmI() == AbstractType::Building) {
		building = static_cast<BuildingClass *>(techno);
		where.Z += building->Type->Height * InitialValues::g_89e178;
	} else {
		where.Z += techno->GetTechnoType()->MindControlRingOffset;
	}
	AnimClass * const ring = GameNew<AnimClass>(ringType, where, 0, 1, 0x600u, 0, false);
	techno->MindControlRingAnim = ring;
	if (ring != nullptr) {
		ring->SetOwnerObject(techno);
		if (building != nullptr) {
			ring->ZAdjust = -1024;
		}
	}
	return true;
}

void Read_Upgrade_Type(TechnoTypeClass const * type, INIClass * ini)
{
	char value[0x20];
	bool const use = ini->ReadString(type->ID, "UseNewUpgradeSystem", "", value, sizeof(value)) != 0;
	char next[0x18 + 1] = "";
	bool const named = ini->ReadString(type->ID, "NextStage", "", next, sizeof(next)) != 0;
	UpgradeKeys * keys = Upgrade_Keys_Of(type->ID);
	if (keys == nullptr) {
		if (!use && !named) {
			return;
		}
		keys = new UpgradeKeys;
		std::strncpy(keys->ID, type->ID, sizeof(keys->ID) - 1);
		Upgrades.AddItem(keys);
	}
	keys->Use = ini->ReadBool(type->ID, "UseNewUpgradeSystem", keys->Use);
	if (named) {
		std::strncpy(keys->Next, next, sizeof(keys->Next) - 1);
	}
}

void Promoted(TechnoClass * techno, int was, int now)
{
	// The remaining level: rookie 2, veteran 1, elite 0; -1 before the
	// first frame counted it.
	if (!In_Series() || was == -1 || now == -1 || now >= was) {
		return;
	}
	TechnoTypeClass * const type = techno->GetTechnoType();
	UpgradeKeys const * const keys = type != nullptr ? Upgrade_Keys_Of(type->ID) : nullptr;
	if (keys == nullptr || !keys->Use || keys->Next[0] == '\0') {
		return;
	}
	TechnoTypeClass * const next = Same_Kind(type, keys->Next);
	if (next == nullptr || next == type) {
		return;
	}
	// The owner's counts move from the one type to the other as an owner
	// change moves them between houses.
	HouseClass * const owner = techno->Owner;
	if (!techno->InLimbo) {
		owner->RegisterLoss(techno, false);
	}
	owner->RemoveTracking(techno);
	Set_Type(techno, next);
	owner->AddTracking(techno);
	if (!techno->InLimbo) {
		owner->RegisterGain(techno, false);
	}
	owner->RecheckTechTree = true;
	if (techno->Health > next->Strength) {
		techno->Health = next->Strength;
	}
}

void Reset_Control()
{
	for (int index = 0; index < Warheads.Count; ++index) {
		delete Warheads.Items[index];
	}
	Warheads.Clear();
	Armed = false;
	for (int index = 0; index < Upgrades.Count; ++index) {
		delete Upgrades.Items[index];
	}
	Upgrades.Clear();
}

} // namespace Alpha6
} // namespace Library
