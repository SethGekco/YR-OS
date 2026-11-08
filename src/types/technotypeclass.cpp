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
