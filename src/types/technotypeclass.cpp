#include "types/technotypeclass.h"

// gamemd 0x717880 TechnoTypeClass::HasMultipleTurrets() const
bool TechnoTypeClass::HasMultipleTurrets() const
{
	return TurretCount > 0;
}

// gamemd 0x7177C0 TechnoTypeClass::GetWeapon(int index)
WeaponStruct * TechnoTypeClass::GetWeapon(int index)
{
	// Unchecked index, as in the original.
	return &Weapon[index];
}

// gamemd 0x7177E0 TechnoTypeClass::GetEliteWeapon(int index)
WeaponStruct * TechnoTypeClass::GetEliteWeapon(int index)
{
	// Unchecked index, as in the original.
	return &EliteWeapon[index];
}

#include "aircrafttype/aircrafttypeclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "unittype/unittypeclass.h"

// gamemd 0x48DCD0 TechnoTypeClass::GetByTypeAndIndex(AbstractType, int)
TechnoTypeClass * TechnoTypeClass::GetByTypeAndIndex(AbstractType type, int index)
{
	// The arrays' Items are indexed without a bounds check, as in the
	// original (the four DynamicVectorClass globals at 0xA83CE0, 0xA8B218,
	// 0xA83C68 and 0xA8E348).
	switch (type) {
	case AbstractType::Unit:
	case AbstractType::UnitType:
		return UnitTypeClass::Array.Items[index];
	case AbstractType::Aircraft:
	case AbstractType::AircraftType:
		return AircraftTypeClass::Array.Items[index];
	case AbstractType::Building:
	case AbstractType::BuildingType:
		return BuildingTypeClass::Array.Items[index];
	case AbstractType::Infantry:
	case AbstractType::InfantryType:
		return InfantryTypeClass::Array.Items[index];
	default:
		return nullptr;
	}
}
