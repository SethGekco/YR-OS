#include "carryover/carryoverclass.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

#include <new>

// gamemd 0x473750 CarryoverClass::CarryoverClass(TechnoClass *) (?)
CarryoverClass::CarryoverClass(TechnoClass * techno)
{
	// LinkClass's fields (+0x04, +0x08) null, then the member defaults:
	// kind None, cell (0, 0), health 0, country -1.
	if (techno == nullptr) {
		return;
	}
	Kind = techno->WhatAmI(); // slot 11
	switch (Kind) {
	case AbstractType::Unit:
	case AbstractType::Building:
	case AbstractType::Infantry:
		TypeIndex = techno->GetTechnoType()->GetArrayIndex(); // slot 33, then the type's slot 16
		break;
	default:
		break;
	}
	Country = techno->Owner->Type->ArrayIndex; // +0x21C, +0x34, +0xB8
	Strength = techno->Health;                 // +0x6C
	CellStruct cell;
	Cell = *techno->GetMapCoords(&cell);       // slot 110
}

// gamemd 0x473920 CarryoverClass::~CarryoverClass() (deleting)
CarryoverClass::~CarryoverClass()
{
	// Nothing of its own: LinkClass::~LinkClass (0x5565A0) unlinks.
}

// (The ledger has no function at 0x4737F0; the marker names the address.)
// gamemd 0x4737F0 CarryoverClass::Create() const (?)
bool CarryoverClass::Create() const
{
	HouseClass * const house = HouseClass::FindByCountryIndex(Country); // 0x502D30
	TechnoClass * techno = nullptr;
	// The executable's allocations (0x7C8E17) are checked for null: a
	// failed one makes nothing and answers false.
	switch (Kind) {
	case AbstractType::Infantry:
		techno = new (std::nothrow) InfantryClass(InfantryTypeClass::Array.Items[TypeIndex], house); // 0x6F0 bytes; 0x517A50
		break;
	case AbstractType::Building:
		techno = new (std::nothrow) BuildingClass(BuildingTypeClass::Array.Items[TypeIndex], house); // 0x720 bytes; 0x43B740
		break;
	case AbstractType::Unit:
		techno = new (std::nothrow) UnitClass(UnitTypeClass::Array.Items[TypeIndex], house); // 0x8E8 bytes; 0x7353C0
		break;
	default:
		return false;
	}
	if (techno == nullptr) {
		return false;
	}
	techno->Health = Strength; // +0x6C
	bool const wasInit = Unsorted::ScenarioInit != 0; // 0xA8E7AC
	if (Kind == AbstractType::Infantry) {
		Unsorted::ScenarioInit = 0;
	}
	CoordStruct const coords{Cell.X * 256 + 128, Cell.Y * 256 + 128, 0};
	techno->Unlimbo(coords, static_cast<DirType>(0)); // slot 54
	if (Kind == AbstractType::Infantry) {
		Unsorted::ScenarioInit = wasInit ? 1 : 0;
	}
	return false;
}
